/* Copyright (C) 1998-2000  Matthes Bender  RedWolf Design */

/* A wrapper to DirectSound - derived from DXSDK samples */

/* port: DirectSound replaced by the SDL3 software mixer in port/src/PlatformAudio.cpp.
   The DSndObj* interface is unchanged; WAV parsing is bounds-checked and endian safe. */

#include <Platform.h>
#include <PlatformAudio.h>
#include <math.h>

#include <DSoundX.h>

BOOL InitDirectSound(HWND hwnd)
  {
  /* port: hwnd unused */
  return PlatformAudioInit(true) ? TRUE : FALSE;
  }

void DeInitDirectSound()
  {
  PlatformAudioShutdown();
  }

struct CSoundObject
  {
  PAudioSound *pSound;   // port: mixer sound (shared sample data, iConcurrent voices)
  long lVolume;          // DirectSound volume: hundredths of dB, 0 = full, -10000 = silent
  };

static DWORD ReadLE32(const BYTE *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((DWORD)p[3] << 24); }
static WORD  ReadLE16(const BYTE *p) { return (WORD)(p[0] | (p[1] << 8)); }

/* port: replaces DSGetWaveResource; returns PCM format + data pointer inside the memory buffer. */
static BOOL DSGetWave(const BYTE *pvRes, size_t iSize, int *piChannels, int *piRate, int *piBits, const BYTE **ppData, size_t *piDataSize)
	{
  BOOL fFmt = FALSE, fData = FALSE;
  size_t iPos = 12;
  if (!pvRes || iSize < 12) return FALSE;
  if (memcmp(pvRes, "RIFF", 4) || memcmp(pvRes + 8, "WAVE", 4)) return FALSE;
  while (iPos + 8 <= iSize)
		{
    DWORD dwLength = ReadLE32(pvRes + iPos + 4);
    const BYTE *pChunk = pvRes + iPos + 8;
    size_t iAvail = iSize - (iPos + 8);
    if (!memcmp(pvRes + iPos, "fmt ", 4) && !fFmt)
			{
      if (dwLength < 16 || iAvail < 16) return FALSE;
      WORD wTag = ReadLE16(pChunk);
      if (wTag != 1 /* PCM */ && wTag != 0xFFFE /* extensible */) return FALSE;
      *piChannels = ReadLE16(pChunk + 2);
      *piRate = (int)ReadLE32(pChunk + 4);
      *piBits = ReadLE16(pChunk + 14);
      fFmt = TRUE;
			}
    else if (!memcmp(pvRes + iPos, "data", 4) && !fData)
			{
      *ppData = pChunk;
      *piDataSize = dwLength < iAvail ? dwLength : iAvail;   // truncated files: play what is there
      fData = TRUE;
			}
    if (fFmt && fData) return TRUE;
    if (dwLength > iAvail) break;
    iPos += 8 + ((size_t)dwLength + 1 & ~(size_t)1);
		}
  return FALSE;
	}

CSoundObject *DSndObjCreate(BYTE *bpWaveBuf, int iConcurrent)
	{
  return DSndObjCreateEx(bpWaveBuf, 0x7FFFFFFF, iConcurrent);
	}

CSoundObject *DSndObjCreateEx(BYTE *bpWaveBuf, size_t iSize, int iConcurrent)
	{
  int iChannels, iRate, iBits;
  const BYTE *pbData; size_t cbData;
  if (!PlatformAudioReady()) return NULL;
  if (iSize == 0x7FFFFFFF)
		{
    // port: size unknown (original interface): trust the RIFF header
    if (!bpWaveBuf) return NULL;
    iSize = 8 + (size_t)ReadLE32(bpWaveBuf + 4);
		}
  if (!DSGetWave(bpWaveBuf, iSize, &iChannels, &iRate, &iBits, &pbData, &cbData)) return NULL;
	// Minimum one concurrent buffer
  if (iConcurrent < 1) iConcurrent = 1;
  PAudioSound *pSnd = PAudioSoundCreate(pbData, cbData, iChannels, iRate, iBits, iConcurrent);
  if (!pSnd) return NULL;
  CSoundObject *pSO = new CSoundObject;
  pSO->pSound = pSnd;
  pSO->lVolume = 0;
	// Return sound object
  return pSO;
	}

void DSndObjDestroy(CSoundObject *pSO)
  {
  if (!pSO) return;
  PAudioSoundDestroy(pSO->pSound);
  delete pSO;
  }

BOOL DSndObjPlay(CSoundObject *pSO, DWORD dwPlayFlags)
  {
  if (!pSO) return FALSE;
  // Looping: only with a single buffer (as in the original)
  if ((dwPlayFlags & DSBPLAY_LOOPING) && PAudioSoundVoices(pSO->pSound) != 1) return FALSE;
  return PAudioSoundPlay(pSO->pSound, (dwPlayFlags & DSBPLAY_LOOPING) != 0) ? TRUE : FALSE;
  }

BOOL DSndObjPlaying(CSoundObject *pSO)
  {
  return pSO && PAudioSoundPlaying(pSO->pSound);
  }

BOOL DSndObjSetVolume(CSoundObject *pSO, long lVolume)
  {
  if (!pSO) return TRUE;
  if (lVolume > 0) lVolume = 0;
  if (lVolume < -10000) lVolume = -10000;
  pSO->lVolume = lVolume;
  PAudioSoundSetGain(pSO->pSound, lVolume <= -10000 ? 0.0f : (float)pow(10.0, lVolume / 2000.0));
  return TRUE;
  }

BOOL DSndObjGetVolume(CSoundObject *pSO, long *lpVolume)
  {
  if (!pSO) return TRUE;
  *lpVolume = pSO->lVolume;
  return TRUE;
  }

BOOL DSndObjStop(CSoundObject *pSO)
  {
  if (!pSO) return FALSE;
  PAudioSoundStop(pSO->pSound);
  return TRUE;
  }
