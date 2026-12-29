/* OpenPlanet Engine - bounded string helpers. Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * The original writes strings into fixed buffers without limits (names from player files,
 * scenarios, scripts and the network). If the target is an array the compiler knows its size:
 * the helpers of Standard.h and sprintf then cut the text at the end of the buffer instead of
 * writing past it. Targets given as pointers behave as in the original (functions with suffix P,
 * Standard.cpp). Included by Standard.h only. */
#pragma once
#include <stdio.h>
#include <cstdio>
#include <string>
#include <type_traits>

template <class T> struct PortArraySize { static const int N = 0; }; // 0: not an array
template <int Size> struct PortArraySize<char[Size]> { static const int N = Size; };
template <class T> constexpr int PortBufSize() { return PortArraySize<typename std::remove_reference<T>::type>::N; }

// Upper limit of characters for a target of iBuf bytes, iMaxL<0: no limit given
inline int PortLimit(int iBuf, int iMaxL) { return (!iBuf || (iMaxL>=0 && iMaxL<iBuf)) ? iMaxL : iBuf-1; }
// Is there room for iLen more characters?
inline bool PortRoom(int iBuf, const char *szBuf, int iLen) { return !iBuf || (SLen(szBuf)+iLen<iBuf); }

template <class T> void SCopy(const char *szSource, T &&sTarget, int iMaxL=-1)
	{ SCopyP(szSource,sTarget,PortLimit(PortBufSize<T>(),iMaxL)); }

template <class T> void SCopyUntil(const char *szSource, T &&sTarget, char cUntil, int iMaxL=-1)
	{ SCopyUntilP(szSource,sTarget,cUntil,PortLimit(PortBufSize<T>(),iMaxL)); }

template <class T> void SCopyIdentifier(const char *szSource, T &&sTarget, int iMaxL=0) // 0: no limit
	{ int iMax=PortLimit(PortBufSize<T>(),iMaxL>0 ? iMaxL : -1); SCopyIdentifierP(szSource,sTarget,iMax>0 ? iMax : 0); }

template <class T> bool SCopyPrecedingIdentifier(const char *pBegin, const char *pIdentifier, T &&sTarget, int iSize)
	{ int iMax=PortLimit(PortBufSize<T>(),iSize>0 ? iSize : -1); return SCopyPrecedingIdentifierP(pBegin,pIdentifier,sTarget,iMax>0 ? iMax : 0); }

template <class T> bool SCopySegment(const char *szString, int iSegment, T &&sTarget, char cSeparator=';', int iMaxL=-1)
	{ return SCopySegmentP(szString,iSegment,sTarget,cSeparator,PortLimit(PortBufSize<T>(),iMaxL)); }

template <class T> bool SCopyNamedSegment(const char *szString, const char *szName, T &&sTarget, char cSeparator=';', char cNameSeparator='=', int iMaxL=-1)
	{ return SCopyNamedSegmentP(szString,szName,sTarget,cSeparator,cNameSeparator,PortLimit(PortBufSize<T>(),iMaxL)); }

template <class T> bool SCopyEnclosed(const char *szSource, char cOpen, char cClose, T &&sTarget, int iSize)
	{ return SCopyEnclosedP(szSource,cOpen,cClose,sTarget,PortLimit(PortBufSize<T>(),iSize)); }

template <class T> bool SGetModule(const char *szList, int iIndex, T &&sTarget, int iSize=-1)
	{ return SGetModuleP(szList,iIndex,sTarget,PortLimit(PortBufSize<T>(),iSize)); }

template <class T> void SAppend(const char *szSource, T &&szTarget)
	{
	const int iBuf=PortBufSize<T>();
	if (iBuf) { int iLen=SLen(szTarget); if (iLen<iBuf) SCopyP(szSource,((char*)szTarget)+iLen,iBuf-1-iLen); }
	else SAppendP(szSource,szTarget);
	}

template <class T> void SAppendChar(char cChar, T &&szStr)
	{ if (PortRoom(PortBufSize<T>(),szStr,1)) SAppendCharP(cChar,szStr); }

template <class T> void SInsert(T &&szString, const char *szInsert, int iPosition=0)
	{ if (PortRoom(PortBufSize<T>(),szString,SLen(szInsert))) SInsertP(szString,szInsert,iPosition); }

template <class T> void SNewSegment(T &&szStr, const char *szSepa=";")
	{ if (PortRoom(PortBufSize<T>(),szStr,SLen(szSepa))) SNewSegmentP(szStr,szSepa); }

template <class T> bool SAddModule(T &&szList, const char *szModule)
	{ return PortRoom(PortBufSize<T>(),szList,1+SLen(szModule)) && SAddModuleP(szList,szModule); }

template <class T> bool SAddModules(T &&szList, const char *szModules)
	{ return PortRoom(PortBufSize<T>(),szList,1+SLen(szModules)) && SAddModulesP(szList,szModules); }

// sprintf into an array: snprintf with its size. The buffer expression is evaluated once.
// Returns the length that is really in the buffer.
inline int PortPrinted(int iResult, int iBuf) { return (iBuf && iResult>=iBuf) ? iBuf-1 : iResult; }
#undef sprintf
#define sprintf(buf,...) \
	( PortBufSize<decltype((buf))>() \
		? PortPrinted( snprintf((buf), PortBufSize<decltype((buf))>() ? PortBufSize<decltype((buf))>() : 1, __VA_ARGS__), PortBufSize<decltype((buf))>() ) \
		: (sprintf)((buf), __VA_ARGS__) )

// Append formatted text to a string in an array
#define PortAppendf(buf,...) \
	do { static_assert(PortBufSize<decltype((buf))>()>0,"array needed"); \
	const int iPortLen=SLen(buf); snprintf((buf)+iPortLen, PortBufSize<decltype((buf))>()-iPortLen, __VA_ARGS__); } while (0)

// Append to a string in a buffer from new char[], which is replaced by a larger one if needed
// (output of the Decompile functions). iRoom: characters to spare after the string.
void PortAppendAlloc(char **ppBuf, const char *szText, int iRoom=0);
