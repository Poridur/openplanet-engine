/* OpenPlanet Engine - audio platform layer: mixer and sound effect voices
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE. */

#include <SDL3/SDL.h>
#include <PlatformAudio.h>
#include "PlatformAudioInternal.h"
#include <vector>
#include <algorithm>
#include <string.h>
#include <stdio.h>

struct PAudioVoice { bool fPlaying = false, fLoop = false; size_t iPos = 0; unsigned iStart = 0; };

struct PAudioSound
	{
	std::vector<float> Samples;   // stereo interleaved, PAUDIO_RATE
	size_t iFrames = 0;
	std::vector<PAudioVoice> Voices;
	int iCurrent = 0;
	unsigned iClock = 0;
	float fGain = 1.0f;
	};

static SDL_Mutex *g_pLock = NULL;
static std::vector<PAudioSound *> g_Sounds;
static SDL_AudioStream *g_pStream = NULL;
static bool g_fReady = false, g_fSDLAudio = false;

void PAudioLock()   { if (g_pLock) SDL_LockMutex(g_pLock); }
void PAudioUnlock() { if (g_pLock) SDL_UnlockMutex(g_pLock); }

static void SDLCALL AudioCallback(void *, SDL_AudioStream *pStream, int iAdditional, int)
	{
	float buf[2 * 1024];
	while (iAdditional > 0)
		{
		int iFrames = (int)std::min<size_t>(iAdditional / (2 * sizeof(float)) + 1, 1024);
		PlatformAudioMix(buf, iFrames);
		SDL_PutAudioStreamData(pStream, buf, iFrames * 2 * sizeof(float));
		iAdditional -= iFrames * 2 * (int)sizeof(float);
		}
	}

bool PlatformAudioInit(bool fOpenDevice)
	{
	if (g_fReady) return true;
	g_pLock = SDL_CreateMutex();
	if (!g_pLock) return false;
	if (fOpenDevice)
		{
		if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) { fprintf(stderr, "Audio: %s\n", SDL_GetError()); SDL_DestroyMutex(g_pLock); g_pLock = NULL; return false; }
		g_fSDLAudio = true;
		SDL_AudioSpec spec; SDL_zero(spec);
		spec.format = SDL_AUDIO_F32; spec.channels = 2; spec.freq = PAUDIO_RATE;
		g_pStream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, AudioCallback, NULL);
		if (!g_pStream)
			{
			fprintf(stderr, "Audio: cannot open device (%s): %s\n", SDL_GetCurrentAudioDriver() ? SDL_GetCurrentAudioDriver() : "no driver", SDL_GetError());
			SDL_QuitSubSystem(SDL_INIT_AUDIO); g_fSDLAudio = false;
			SDL_DestroyMutex(g_pLock); g_pLock = NULL;
			return false;
			}
		}
	g_fReady = true;
	if (g_pStream) SDL_ResumeAudioStreamDevice(g_pStream);
	return true;
	}

void PlatformAudioShutdown()
	{
	if (!g_fReady) return;
	if (g_pStream) { SDL_DestroyAudioStream(g_pStream); g_pStream = NULL; }
	PlatformMidiStop();
	PAudioMidiShutdown();
	g_fReady = false;
	PAudioLock();
	for (PAudioSound *s : g_Sounds) s->Voices.clear();
	PAudioUnlock();
	if (g_fSDLAudio) { SDL_QuitSubSystem(SDL_INIT_AUDIO); g_fSDLAudio = false; }
	SDL_DestroyMutex(g_pLock); g_pLock = NULL;
	}

bool PlatformAudioReady() { return g_fReady; }

void PlatformAudioPause() { if (g_pStream) SDL_PauseAudioStreamDevice(g_pStream); }
void PlatformAudioResume() { if (g_pStream) SDL_ResumeAudioStreamDevice(g_pStream); }

void PlatformAudioMix(float *pOut, int iFrames)
	{
	memset(pOut, 0, sizeof(float) * 2 * (size_t)iFrames);
	if (!g_fReady) return;
	PAudioLock();
	for (PAudioSound *s : g_Sounds)
		{
		const float *src = s->Samples.data();
		for (PAudioVoice &v : s->Voices)
			{
			if (!v.fPlaying) continue;
			float *dst = pOut;
			int n = iFrames;
			while (n > 0 && v.fPlaying)
				{
				size_t iAvail = s->iFrames - v.iPos;
				int iCopy = (int)std::min<size_t>(iAvail, (size_t)n);
				const float *p = src + v.iPos * 2;
				for (int i = 0; i < iCopy * 2; i++) dst[i] += p[i] * s->fGain;
				dst += iCopy * 2; n -= iCopy; v.iPos += iCopy;
				if (v.iPos >= s->iFrames)
					{
					if (v.fLoop && s->iFrames) v.iPos = 0;
					else { v.fPlaying = false; v.iPos = 0; }
					}
				}
			}
		}
	PAudioMidiRender(pOut, iFrames);
	PAudioUnlock();
	PAudioMidiFireEnd();
	for (int i = 0; i < iFrames * 2; i++) pOut[i] = std::max(-1.0f, std::min(1.0f, pOut[i]));
	}

PAudioSound *PAudioSoundCreate(const void *pData, size_t iBytes, int iChannels, int iRate, int iBits, int iVoices)
	{
	if (!g_fReady || !pData || !iBytes || iChannels < 1 || iChannels > 2 || iRate < 1) return NULL;
	SDL_AudioFormat fmt = iBits == 8 ? SDL_AUDIO_U8 : iBits == 16 ? SDL_AUDIO_S16LE : SDL_AUDIO_UNKNOWN;
	if (fmt == SDL_AUDIO_UNKNOWN) return NULL;
	size_t iFrameBytes = (size_t)iChannels * (iBits / 8);
	iBytes -= iBytes % iFrameBytes;
	if (!iBytes) return NULL;
	SDL_AudioSpec src, dst; SDL_zero(src); SDL_zero(dst);
	src.format = fmt; src.channels = iChannels; src.freq = iRate;
	dst.format = SDL_AUDIO_F32; dst.channels = 2; dst.freq = PAUDIO_RATE;
	Uint8 *pOut = NULL; int iOutLen = 0;
	if (!SDL_ConvertAudioSamples(&src, (const Uint8 *)pData, (int)iBytes, &dst, &pOut, &iOutLen) || !pOut)
		return NULL;
	PAudioSound *s = new PAudioSound;
	s->Samples.assign((float *)pOut, (float *)pOut + iOutLen / sizeof(float));
	SDL_free(pOut);
	s->iFrames = s->Samples.size() / 2;
	s->Voices.resize(std::max(1, iVoices));
	PAudioLock();
	g_Sounds.push_back(s);
	PAudioUnlock();
	return s;
	}

void PAudioSoundDestroy(PAudioSound *s)
	{
	if (!s) return;
	PAudioLock();
	g_Sounds.erase(std::remove(g_Sounds.begin(), g_Sounds.end(), s), g_Sounds.end());
	PAudioUnlock();
	delete s;
	}

bool PAudioSoundPlay(PAudioSound *s, bool fLoop)
	{
	if (!s) return false;
	PAudioLock();
	bool fOk = false;
	int n = (int)s->Voices.size();
	// Same policy as the DirectSound original: current buffer if idle; with several
	// buffers advance, and steal the next one if it is busy too. One buffer: refuse.
	PAudioVoice *v = &s->Voices[s->iCurrent];
	if (v->fPlaying && n > 1)
		{
		s->iCurrent = (s->iCurrent + 1) % n;
		v = &s->Voices[s->iCurrent];
		}
	if (!v->fPlaying || n > 1)
		{
		v->fPlaying = true; v->fLoop = fLoop; v->iPos = 0;
		fOk = true;
		}
	PAudioUnlock();
	return fOk;
	}

void PAudioSoundStop(PAudioSound *s)
	{
	if (!s) return;
	PAudioLock();
	for (PAudioVoice &v : s->Voices) { v.fPlaying = false; v.iPos = 0; }
	PAudioUnlock();
	}

bool PAudioSoundPlaying(PAudioSound *s)
	{
	if (!s) return false;
	PAudioLock();
	bool f = false;
	for (PAudioVoice &v : s->Voices) f = f || v.fPlaying;
	PAudioUnlock();
	return f;
	}

int PAudioSoundVoices(PAudioSound *s) { return s ? (int)s->Voices.size() : 0; }

bool PAudioSoundVoicePlaying(PAudioSound *s, int i)
	{
	if (!s || i < 0 || i >= (int)s->Voices.size()) return false;
	PAudioLock();
	bool f = s->Voices[i].fPlaying;
	PAudioUnlock();
	return f;
	}

void PAudioSoundSetGain(PAudioSound *s, float fGain)
	{
	if (!s) return;
	PAudioLock();
	s->fGain = fGain < 0 ? 0 : fGain;
	PAudioUnlock();
	}
