/* OpenPlanet Engine - 64-bit safe C4Script values (object and string handles)
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 * See port/include/C4ScriptValue.h for the value layout. */

#include <C4Include.h>

#include <unordered_map>
#include <vector>

namespace
	{
	const int ObjNumCompatMax = C4EnumPointer2 - C4EnumPointer1; // 1000000

	/* Number -> object. Filled on conversion, entries removed in ~C4Object.
	   Objects not seen yet (e.g. just loaded from a savegame) are looked up
	   in Game.Objects on demand. */
	std::unordered_map<int, C4Object *> ObjByNumber;

	std::vector<const char *> StrTable;
	std::unordered_map<const char *, int> StrIndex;

	int NumberFromValue(int iValue)
		{
		if (iValue > C4EnumPointer1 && iValue < C4EnumPointer2) return iValue - C4EnumPointer1;
		if (iValue < 0 && iValue - INT_MIN >= ObjNumCompatMax) return iValue - INT_MIN;
		return 0;
		}
	}

int C4ValueFromObj(const C4Object *pObj)
	{
	if (!pObj) return 0;
	// FindObject container sentinels keep their original values 123/124
	if (pObj == ANY_CONTAINER || pObj == NO_CONTAINER) return (int) (intptr_t) pObj;
	int iNumber = pObj->Number;
	if (iNumber <= 0) return 0; // not enumerated (should not happen, see C4Game::NewObject)
	ObjByNumber[iNumber] = const_cast<C4Object *>(pObj);
	if (iNumber < ObjNumCompatMax) return C4EnumPointer1 + iNumber;
	return INT_MIN + iNumber;
	}

C4Object *C4ValueToContainer(int iValue)
	{
	if (iValue == (int) (intptr_t) ANY_CONTAINER) return ANY_CONTAINER;
	if (iValue == (int) (intptr_t) NO_CONTAINER) return NO_CONTAINER;
	return C4ValueToObj(iValue);
	}

C4Object *C4ValueToObj(int iValue)
	{
	int iNumber = NumberFromValue(iValue);
	if (!iNumber) return NULL;
	auto it = ObjByNumber.find(iNumber);
	if (it != ObjByNumber.end()) return it->second;
	C4Object *pObj = Game.Objects.ObjectPointer(iNumber);
	if (pObj) ObjByNumber[iNumber] = pObj;
	return pObj;
	}

bool C4ValueIsObj(int iValue)
	{
	return NumberFromValue(iValue) != 0;
	}

void C4ValueForgetObj(C4Object *pObj)
	{
	auto it = ObjByNumber.find(pObj->Number);
	if (it != ObjByNumber.end() && it->second == pObj) ObjByNumber.erase(it);
	}

int C4ValueFromStr(const char *szString)
	{
	if (!szString) return 0;
	auto it = StrIndex.find(szString);
	if (it != StrIndex.end()) return C4ScriptStrHandle0 + it->second;
	if (StrTable.size() >= (size_t) (C4ScriptStrHandleMax - C4ScriptStrHandle0)) return 0;
	int iIndex = (int) StrTable.size();
	StrTable.push_back(szString);
	StrIndex[szString] = iIndex;
	return C4ScriptStrHandle0 + iIndex;
	}

const char *C4ValueToStr(int iValue)
	{
	if (iValue < C4ScriptStrHandle0) return NULL;
	size_t iIndex = (size_t) (iValue - C4ScriptStrHandle0);
	if (iIndex >= StrTable.size()) return NULL;
	return StrTable[iIndex];
	}

bool C4ValueIsStr(int iValue)
	{
	return C4ValueToStr(iValue) != NULL;
	}

void C4ValueClear()
	{
	ObjByNumber.clear();
	StrTable.clear();
	StrIndex.clear();
	}
