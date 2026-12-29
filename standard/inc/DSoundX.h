/* Copyright (C) 1998-2000  Matthes Bender  RedWolf Design */

/* A wrapper to DirectSound - derived from DXSDK samples */

/* port: backed by the SDL3 mixer (port/include/PlatformAudio.h) */

struct CSoundObject;

BOOL InitDirectSound(HWND hwnd = NULL); /* port: hwnd unused */
void DeInitDirectSound();
CSoundObject *DSndObjCreate(BYTE *bpWaveBuf, int iConcurrent = 1);
CSoundObject *DSndObjCreateEx(BYTE *bpWaveBuf, size_t iSize, int iConcurrent = 1); /* port: bounds-checked */
BOOL DSndObjPlay(CSoundObject *hSO, DWORD dwPlayFlags);
BOOL DSndObjStop(CSoundObject *hSO);
BOOL DSndObjPlaying(CSoundObject *hSO);
void DSndObjDestroy(CSoundObject *hSO);
BOOL DSndObjSetVolume(CSoundObject *pSO, long lVolume);
BOOL DSndObjGetVolume(CSoundObject *pSO, long *lpVolume); /* port: declared here */

#define DSBPLAY_LOOPING 0x00000001
