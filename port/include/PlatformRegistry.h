/* OpenPlanet Engine - registry replacement (INI file)
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * The Windows registry used by the original is mapped to one INI file in the
 * user configuration directory (PortGetConfigDir(), file "openplanet.ini").
 * A registry key path becomes an INI section ("Software\RedWolf Design\Clonk 4\General"),
 * a value name becomes a key. Section and key names compare case-insensitively
 * like the registry. DWORDs are stored as decimal numbers. */
#pragma once
#include <Platform.h>

/* predefined root keys (opaque, only passed through to the INI backend) */
#define HKEY_CLASSES_ROOT   ((HKEY)(intptr_t)1)
#define HKEY_CURRENT_USER   ((HKEY)(intptr_t)2)
#define HKEY_LOCAL_MACHINE  ((HKEY)(intptr_t)3)

BOOL PortIniGetString(const char *szSection, const char *szKey, char *szBuf, size_t iSize);
BOOL PortIniSetString(const char *szSection, const char *szKey, const char *szValue);
BOOL PortIniDeleteValue(const char *szSection, const char *szKey);
void PortIniSetFile(const char *szNativePath);  /* override location (tests, portable mode); drops cache */
const char *PortIniGetFile();                   /* current INI file path (native) */
