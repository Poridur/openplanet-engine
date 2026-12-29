/* OpenPlanet Engine - 64-bit safe C4Script values (object and string handles)
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * C4Script values are plain 32-bit ints, exactly as in the original engine
 * (arithmetic and overflow behaviour stay identical, which matters for
 * network lockstep). The original stored C4Object* and const char* directly
 * in these ints; that truncates on 64-bit targets. Instead:
 *
 *   object  ->  C4EnumPointer1 + C4Object::Number   (1000000001 .. 1000999999)
 *               This is exactly the representation the original wrote into
 *               savegames for enumerated variables, so Local/Global values of
 *               original savegames load unchanged. Objects with a Number of
 *               one million or more use INT_MIN + Number (runtime only).
 *   string  ->  C4ScriptStrHandle0 + index into a pointer table.
 *               The range lies above every valid C4ID (max 0x5A5A5A5A).
 *   NULL    ->  0, ANY_CONTAINER/NO_CONTAINER -> 123/124 (as original)
 *
 * Engine script functions keep their typed C signatures (C4Object*,
 * const char*, int, C4ID ...); the dispatch table C4ScriptFnMap uses
 * C4SCRIPT_FN(fn) which generates a thunk with a fixed int signature that
 * converts the parameters (the original called them through int(*)(...),
 * which is undefined and breaks on arm64 where variadic arguments are passed
 * on the stack). */
#pragma once

#include <stdint.h>
#include <type_traits>
#include <utility>

class C4Object;
class C4Thread;

const int C4ScriptStrHandle0   = 1600000000,
          C4ScriptStrHandleMax = 2147483647;

int C4ValueFromObj(const C4Object *pObj);
C4Object *C4ValueToObj(int iValue);
C4Object *C4ValueToContainer(int iValue); /* also ANY_CONTAINER/NO_CONTAINER */
bool C4ValueIsObj(int iValue);
int C4ValueFromStr(const char *szString);
const char *C4ValueToStr(int iValue);
bool C4ValueIsStr(int iValue);
/* object is being deleted (called from ~C4Object) */
void C4ValueForgetObj(C4Object *pObj);
/* game cleared: forget all handles */
void C4ValueClear();

/* --- typed parameter/return conversion for the script function thunks --- */
template<typename T, typename = void> struct C4ValueConv;
template<typename T> struct C4ValueConv<T, typename std::enable_if<std::is_integral<T>::value>::type>
	{
	static T From(int v) { return (T) v; }
	static int To(T v) { return (int) v; }
	};
template<> struct C4ValueConv<C4Object *>
	{
	static C4Object *From(int v) { return C4ValueToObj(v); }
	static int To(C4Object *p) { return C4ValueFromObj(p); }
	};
template<> struct C4ValueConv<const char *>
	{
	static const char *From(int v) { return C4ValueToStr(v); }
	static int To(const char *s) { return C4ValueFromStr(s); }
	};

/* container parameter of FindObject/ObjectCount: the only place where the values of
   AnyContainer()/NoContainer() are valid; any other function gets NULL for them */
struct C4ScriptContainer
	{
	C4Object *pObj;
	operator C4Object *() const { return pObj; }
	};
template<> struct C4ValueConv<C4ScriptContainer>
	{
	static C4ScriptContainer From(int v) { C4ScriptContainer c = { C4ValueToContainer(v) }; return c; }
	};

typedef int (*C4ScriptFnThunk)(C4Thread *, int, int, int, int, int, int, int, int, int, int);

template<auto F> struct C4ScriptFnWrap;
/* engine function taking the calling thread; C4Thread passes 10 values,
   further declared parameters (ObjectCall etc.) receive 0 */
template<typename R, typename... A, R (*F)(C4Thread *, A...)>
struct C4ScriptFnWrap<F>
	{
	static const size_t N = sizeof...(A) > 10 ? sizeof...(A) : 10;
	template<size_t... I>
	static int Invoke(C4Thread *t, const int *p, std::index_sequence<I...>)
		{
		if constexpr (std::is_void<R>::value) { F(t, C4ValueConv<A>::From(p[I])...); return 0; }
		else return C4ValueConv<R>::To(F(t, C4ValueConv<A>::From(p[I])...));
		}
	static int Thunk(C4Thread *t, int p0, int p1, int p2, int p3, int p4, int p5, int p6, int p7, int p8, int p9)
		{
		const int p[N] = { p0, p1, p2, p3, p4, p5, p6, p7, p8, p9 };
		return Invoke(t, p, std::index_sequence_for<A...>{});
		}
	};
/* constant functions without parameters (C4D_All, OCF_..., AnyContainer) */
template<typename R, R (*F)()>
struct C4ScriptFnWrap<F>
	{
	static int Thunk(C4Thread *, int, int, int, int, int, int, int, int, int, int)
		{ return C4ValueConv<R>::To(F()); }
	};

#define C4SCRIPT_FN(fn) (&C4ScriptFnWrap<&fn>::Thunk)
