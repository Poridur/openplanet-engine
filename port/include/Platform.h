/* OpenPlanet Engine - platform layer
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * Replaces <windows.h>, DirectX and the MS C runtime extensions the original
 * Clonk Planet engine (RedWolf Design) was written against. Included first
 * by every engine/standard translation unit instead of the Win32 headers. */
#pragma once

#include <stdint.h>
#include <stddef.h>
#ifdef __cplusplus
#include <cstdio> /* before the fopen macro below: <cstdio> would #undef it */
#endif
#include <string.h>
#ifdef _WIN32
/* Windows: real CRT (io.h, direct.h, ...), but never <windows.h> here: its names
 * (HWND, PostMessage, DWORD as unsigned long, ...) clash with this layer. */
#include <io.h>
#include <direct.h>
#include <sys/stat.h>
#include <sys/timeb.h>
#ifdef _MSC_VER
#define strcasecmp _stricmp
#define strncasecmp _strnicmp
#endif
#else
#include <strings.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include <math.h>
#include <time.h>

/* --- fixed-width Win32 base types (DWORD must stay 32 bit: file formats!) --- */
typedef uint8_t  BYTE;
typedef uint16_t WORD;
typedef uint32_t DWORD;
typedef int32_t  LONG;
typedef unsigned int UINT;
typedef int      BOOL;
typedef char     CHAR;
typedef intptr_t  LPARAM;
typedef uintptr_t WPARAM;
typedef intptr_t  LRESULT;
typedef void    *LPVOID;
typedef char    *LPSTR;
typedef const char *LPCSTR;
#define PLATFORM_BASE_TYPES 1

#ifndef TRUE
#define TRUE 1
#define FALSE 0
#endif

#undef _MAX_PATH
#undef MAX_PATH
#undef _MAX_FNAME
#undef _MAX_EXT
#define _MAX_PATH  1024
#define MAX_PATH   _MAX_PATH
#define _MAX_FNAME 256
#define _MAX_EXT   256

#define LOWORD(l) ((WORD)((uintptr_t)(l) & 0xffff))
#define HIWORD(l) ((WORD)(((uintptr_t)(l) >> 16) & 0xffff))
#define MAKELONG(a, b) ((LONG)(((WORD)(a)) | ((DWORD)((WORD)(b))) << 16))
#define RGB(r, g, b) ((DWORD)(((BYTE)(r) | ((WORD)((BYTE)(g)) << 8)) | (((DWORD)(BYTE)(b)) << 16)))
#define GetRValue(c) ((BYTE)(c))
#define GetGValue(c) ((BYTE)(((WORD)(c)) >> 8))
#define GetBValue(c) ((BYTE)((c) >> 16))
typedef DWORD COLORREF;

struct RECT { LONG left, top, right, bottom; };
struct POINT { LONG x, y; };
struct SIZE { LONG cx, cy; };
typedef RECT *LPRECT;

struct PALETTEENTRY { BYTE peRed, peGreen, peBlue, peFlags; };

/* --- MS C runtime names --- */
#ifndef _WIN32
#define stricmp  strcasecmp
#define strnicmp strncasecmp
#define _stricmp strcasecmp
#define _strnicmp strncasecmp
#endif

/* --- time / misc --- */
DWORD timeGetTime();
DWORD GetTickCount();
void Sleep(DWORD ms);

/* --- opaque Win32 handles: kept only so original signatures compile.
 *     The SDL3 backend never dereferences them. --- */
typedef struct PlatformWindow *HWND;
typedef struct PlatformDC *HDC;
typedef struct PlatformInstance *HINSTANCE;
typedef struct PlatformFont *HFONT;
typedef struct PlatformBitmap *HBITMAP;
typedef struct PlatformKey *HKEY;
typedef struct PlatformMenu *HMENU;
typedef struct PlatformIcon *HICON;
typedef struct PlatformCursor *HCURSOR;
typedef void *HANDLE;
typedef LONG HRESULT;

/* --- BMP file structures (little endian, packed, fixed width) --- */
#pragma pack(push, 1)
struct BITMAPFILEHEADER { WORD bfType; DWORD bfSize; WORD bfReserved1, bfReserved2; DWORD bfOffBits; };
struct BITMAPINFOHEADER {
	DWORD biSize; LONG biWidth, biHeight; WORD biPlanes, biBitCount;
	DWORD biCompression, biSizeImage; LONG biXPelsPerMeter, biYPelsPerMeter;
	DWORD biClrUsed, biClrImportant; };
struct RGBQUAD { BYTE rgbBlue, rgbGreen, rgbRed, rgbReserved; };
#pragma pack(pop)
static_assert(sizeof(BITMAPFILEHEADER) == 14, "BMP header layout");
static_assert(sizeof(BITMAPINFOHEADER) == 40, "BMP info layout");
#define BI_RGB 0

/* --- MS CRT file system API (implemented in port/src/PlatformFile.cpp) --- */
#ifndef _WIN32 /* Windows: io.h/direct.h/sys/stat.h provide the real functions */
#define _A_NORMAL 0x00
#define _A_RDONLY 0x01
#define _A_HIDDEN 0x02
#define _A_SYSTEM 0x04
#define _A_SUBDIR 0x10
#define _A_ARCH   0x20
struct _finddata_t
	{
	unsigned attrib;
	time_t time_create, time_access, time_write;
	uint32_t size;
	char name[_MAX_PATH];
	};
intptr_t _findfirst(const char *szFileSpec, struct _finddata_t *pData);
int _findnext(intptr_t hFind, struct _finddata_t *pData);
int _findclose(intptr_t hFind);
int _mkdir(const char *szPath);
int _rmdir(const char *szPath);
int _chdir(const char *szPath);
char *_getcwd(char *szBuf, int iSize);
char *_fullpath(char *szAbs, const char *szRel, size_t iMax);
int _chmod(const char *szPath, int iMode);
long filelength(int fd);
#endif /* !_WIN32 */
/* Win32 file API (implemented in port/src/PlatformFile.cpp; return values like Win32) */
BOOL DeleteFile(const char *szPath);
BOOL CopyFile(const char *szSource, const char *szTarget, BOOL fFailIfExists);
BOOL CreateDirectory(const char *szPath, void *pSecurityAttributes);
DWORD GetTempPath(DWORD dwLen, char *szBuf);              /* with trailing separator; returns length */
DWORD GetModuleFileName(HINSTANCE hModule, char *szBuf, DWORD dwLen); /* path of the running program; returns length */
BOOL SetCurrentDirectory(const char *szPath);
#ifndef _WIN32
#define _S_IREAD  0400
#define _S_IWRITE 0200
#endif
#define CopyMemory(d, s, n) memmove((d), (s), (n))
#define ZeroMemory(d, n) memset((d), 0, (n))
typedef BYTE *LPBYTE;

/* --- calling conventions (meaningless outside 32-bit Windows) --- */
#define WINAPI
#define APIENTRY
#define CALLBACK
#ifndef _WIN32
#define __stdcall
#define __cdecl
#endif

/* --- sys/timeb replacement --- */
#ifndef _WIN32 /* Windows: <sys/timeb.h> */
struct _timeb { time_t time; unsigned short millitm; short timezone, dstflag; };
void _ftime(struct _timeb *pTime);
#endif

/* --- threads (implemented in port/src/PlatformThread.cpp) --- */
typedef DWORD (*LPTHREAD_START_ROUTINE)(LPVOID);
HANDLE CreateThread(void *pAttr, size_t iStack, LPTHREAD_START_ROUTINE pFn, LPVOID pPar, DWORD dwFlags, DWORD *pThreadId);
BOOL CloseHandle(HANDLE h);
BOOL TerminateThread(HANDLE h, DWORD dwCode);
DWORD WaitForSingleObject(HANDLE h, DWORD dwMs);
#define INFINITE 0xFFFFFFFF
#define WAIT_OBJECT_0 0
#define WAIT_TIMEOUT 258

/* --- Path / file system boundary (port/src/PlatformFile.cpp) ---
 * Convention: engine-internal paths are '\\'-separated like the original
 * (absolute POSIX paths look like "\Users\x\game"). Every function in the
 * MS CRT section above accepts '\\' and '/'. Names are resolved
 * case-insensitively on case-sensitive file systems. Code that calls the
 * OS directly must go through PortPath()/PortFOpen(). */
char *PortPath(const char *szInternal, char *szNative);     /* szNative: >= _MAX_PATH+1 bytes; returns szNative */
void PortInternalPath(char *szPath);                        /* in place: native ('/') -> internal ('\\') */
FILE *PortFOpen(const char *szPath, const char *szMode);    /* fopen() with PortPath() applied */
const char *PortGetDataPath();     /* game data directory (env OPENPLANET_DATA or working dir; iOS/Android: app documents), internal form, no trailing sep */
void PortSetDataPath(const char *szNative);   /* change the game data directory (native path); empty = back to env/working dir */
void PortEnterDataDir();           /* iOS/Android: chdir to the data directory (desktop: no-op, the working dir is used) */
const char *PortGetTempPath();     /* internal form, with trailing '\\' */
const char *PortGetConfigDir();    /* user config directory (env OPENPLANET_CONFIG_DIR overrides), internal form, trailing '\\' */
const char *PortGetUserLanguage(); /* "DE" or "US" */
#ifndef PORT_NO_FOPEN_MACRO
#define fopen(p, m) PortFOpen((p), (m))
#endif

/* port: cooperative termination, see PlatformThread.h */
BOOL GetExitCodeThread(HANDLE h, DWORD *pdwExit);
#define STILL_ACTIVE 259

/* --- window message emulation (app layer) --- */
#include <PlatformMessages.h>

/* --- input layer (VK codes, mouse/gamepad/touch) --- */
#include <PlatformInput.h>
