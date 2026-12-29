/* Copyright (C) 1998-2000  Matthes Bender  RedWolf Design */

/* Some wrappers for easier access to the Windows registry */

/* port: the registry is mapped to an INI file (port/src/PlatformRegistry.cpp):
   key path -> INI section, value name -> INI key. */

#include <Platform.h>
#include <stdio.h>

#include <Standard.h>
#include <StdRegistry.h>

static const char *SectionName(HKEY hKey, const char *szSubKey, char *szBuf, int iSize)
	{
	if (hKey==HKEY_LOCAL_MACHINE) { SCopy("HKLM\\",szBuf,iSize); SAppend(szSubKey,szBuf); return szBuf; }
	return szSubKey;
	}

BOOL DeleteRegistryValue(const char *szSubKey, const char *szValueName)
	{
	return DeleteRegistryValue(HKEY_CURRENT_USER,szSubKey,szValueName);
	}

BOOL DeleteRegistryValue(HKEY hKey, const char *szSubKey, const char *szValueName)
	{
	char szSec[1100];
	return PortIniDeleteValue(SectionName(hKey,szSubKey,szSec,sizeof szSec),szValueName);
	}

BOOL SetRegistryDWord(const char *szSubKey, const char *szValueName, DWORD dwValue)
	{
	return SetRegistryDWord(HKEY_CURRENT_USER,szSubKey,szValueName,dwValue);
	}

BOOL GetRegistryDWord(const char *szSubKey, const char *szValueName, DWORD *lpdwValue)
	{
	return GetRegistryDWord(HKEY_CURRENT_USER,szSubKey,szValueName,lpdwValue);
	}

BOOL GetRegistryDWord(HKEY hKey, const char *szSubKey, const char *szValueName, DWORD *lpdwValue)
  {
	char szSec[1100],szVal[64],*pEnd;
	if (!szValueName || !lpdwValue) return FALSE;
	if (!PortIniGetString(SectionName(hKey,szSubKey,szSec,sizeof szSec),szValueName,szVal,sizeof szVal)) return FALSE;
	// Must be a number (the registry distinguishes types)
	long long v = strtoll(szVal,&pEnd,10);
	if (pEnd==szVal || *pEnd) return FALSE;
	*lpdwValue = (DWORD) v;
	return TRUE;
  }

BOOL SetRegistryDWord(HKEY hKey, const char *szSubKey, const char *szValueName, DWORD dwValue)
  {
	char szSec[1100],szVal[32];
	if (!szValueName) return FALSE;
	sprintf(szVal,"%u",(unsigned int)dwValue);
	return PortIniSetString(SectionName(hKey,szSubKey,szSec,sizeof szSec),szValueName,szVal);
  }

BOOL GetRegistryString(const char *szSubKey, 
                       const char *szValueName, 
                       char *sValue, DWORD dwValSize)
  {
	if (!szValueName) return FALSE;
	return PortIniGetString(szSubKey,szValueName,sValue,dwValSize);
  }

BOOL SetRegistryString(const char *szSubKey, 
                       const char *szValueName, 
                       const char *szValue)
  {
	if (!szValueName) return FALSE;
	return PortIniSetString(szSubKey,szValueName,szValue);
  }

// Windows file associations: no equivalent, ignored.

BOOL SetRegClassesRoot(const char *szSubKey,
                       const char *szValueName,
                       const char *szStringValue)
  {
  return TRUE;
  }

BOOL SetRegClassesRootString(const char *szSubKey, 
														 const char *szValueName, 
														 const char *szValue)
  {
  return TRUE;
  }

BOOL SetRegShell(const char *szClassName, 
                 const char *szShellName,
                 const char *szShellCaption,
                 const char *szCommand)
  {
  return TRUE;
  }

BOOL SetRegFileClass(const char *szClassRoot,
                     const char *szExtension,
                     const char *szClassName,
                     const char *szIconPath, int iIconNum,
										 const char *szContentType)
  { 
  return TRUE;
  }


//------------------------------ Window Position ------------------------------------------

// port: window positions belong to the Win32 editor windows; the SDL3 window
// manages its own state. Not stored (Restore reports "nothing stored").

BOOL StoreWindowPosition(HWND hwnd, 
												 const char *szWindowName, 
												 const char *szSubKey,
												 BOOL fStoreSize)
	{
	return FALSE;
	}

BOOL RestoreWindowPosition(HWND hwnd, 
													 const char *szWindowName, 
													 const char *szSubKey)
	{
	return FALSE;
	}
