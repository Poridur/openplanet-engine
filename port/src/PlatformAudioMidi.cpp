/* OpenPlanet Engine - audio platform layer: MIDI playback
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * Software synthesizer: TinySoundFont (tsf.h) + TinyMidiLoader (tml.h), MIT.
 * The SoundFont is NOT part of the repository; see docs/AUDIO.md / LICENSES/THIRD_PARTY.md. */

#include <SDL3/SDL.h>
#include <PlatformAudio.h>
#include "PlatformAudioInternal.h"
#include <string>
#include <vector>
#include <stdio.h>
#include <stdlib.h>

#define TSF_IMPLEMENTATION
#include "../third_party/tinysoundfont/tsf.h"
#define TML_IMPLEMENTATION
#include "../third_party/tinysoundfont/tml.h"

static tsf *g_pSF = NULL;
static std::string g_SFPath;             // explicit / found path
static bool g_fSFExplicit = false;
static tml_message *g_pMidi = NULL, *g_pCur = NULL;
static double g_dMsec = 0;               // song position in milliseconds
static double g_dEndMsec = 0;            // position at which the song (plus tail) is over
static bool g_fPlaying = false, g_fPaused = false, g_fEnded = false;
static float g_fGain = 0.8f;   // headroom: dense songs clip at 1.0
static void (*g_pfnEnd)(void *) = NULL;
static void *g_pEndUser = NULL;
static bool g_fEndPending = false;

static bool FileExists(const std::string &s)
	{
	FILE *f = fopen(s.c_str(), "rb");
	if (!f) return false;
	fclose(f);
	return true;
	}

static const char *g_szNames[] = { "soundfont.sf2", "GeneralUser-GS.sf2", "GeneralUser GS.sf2", "default.sf2" };

static std::string FindSoundFont()
	{
	if (g_fSFExplicit) return FileExists(g_SFPath) ? g_SFPath : std::string();
	if (const char *e = getenv("OPENPLANET_SOUNDFONT"))
		if (*e && FileExists(e)) return e;
	std::vector<std::string> dirs;
	if (char *p = SDL_GetPrefPath("OpenPlanet", "OpenPlanetEngine")) { dirs.push_back(p); SDL_free(p); }
	if (const char *b = SDL_GetBasePath()) dirs.push_back(b);
	dirs.push_back("");
	for (const std::string &d : dirs)
		for (const char *n : g_szNames)
			if (FileExists(d + n)) return d + n;
	return "";
	}

void PlatformMidiSetSoundFont(const char *szPath)
	{
	PAudioLock();
	if (g_pSF) { tsf_close(g_pSF); g_pSF = NULL; }
	g_fSFExplicit = szPath && *szPath;
	g_SFPath = g_fSFExplicit ? szPath : "";
	PAudioUnlock();
	}

bool PlatformMidiAvailable() { return !FindSoundFont().empty(); }
const char *PlatformMidiSoundFontFolder()
	{
	static std::string s;
	if (char *p = SDL_GetPrefPath("OpenPlanet", "OpenPlanetEngine")) { s = p; SDL_free(p); }
	return s.c_str();
	}
const char *PlatformMidiSoundFontPath() { g_SFPath = FindSoundFont(); return g_SFPath.c_str(); }

static tsf *EnsureSoundFont()
	{
	if (g_pSF) return g_pSF;
	std::string path = FindSoundFont();
	if (path.empty()) return NULL;
	tsf *f = tsf_load_filename(path.c_str());
	if (!f) return NULL;
	tsf_set_output(f, TSF_STEREO_INTERLEAVED, PAUDIO_RATE, 0.0f);
	tsf_set_max_voices(f, 64);
	g_pSF = f;
	return f;
	}

static void StartSong()
	{
	tsf_reset(g_pSF);
	for (int c = 0; c < 16; c++) tsf_channel_set_presetnumber(g_pSF, c, 0, c == 9);
	g_pCur = g_pMidi; g_dMsec = 0;
	g_fPlaying = true; g_fPaused = false; g_fEnded = false;
	}

static void FreeSong()
	{
	g_fPlaying = false; g_fPaused = false; g_fEnded = false; g_fEndPending = false;
	if (g_pSF) tsf_note_off_all(g_pSF);
	if (g_pMidi) { tml_free(g_pMidi); g_pMidi = NULL; }
	g_pCur = NULL;
	}

bool PlatformMidiPlayMemory(const void *pData, size_t iBytes)
	{
	if (!PlatformAudioReady() || !pData || !iBytes) return false;
	// Heavy work (SoundFont load, parse) outside the mixer lock when possible.
	PAudioLock(); bool fHave = g_pSF != NULL; PAudioUnlock();
	tsf *pNew = NULL;
	if (!fHave)
		{
		std::string path = FindSoundFont();
		if (path.empty()) return false;
		pNew = tsf_load_filename(path.c_str());
		if (!pNew) return false;
		tsf_set_output(pNew, TSF_STEREO_INTERLEAVED, PAUDIO_RATE, 0.0f);
		tsf_set_max_voices(pNew, 64);
		}
	tml_message *pMidi = tml_load_memory(pData, (int)iBytes);
	bool fOk = false;
	PAudioLock();
	if (pNew) { if (g_pSF) tsf_close(pNew); else g_pSF = pNew; }
	if (pMidi && g_pSF)
		{
		FreeSong();
		g_pMidi = pMidi; pMidi = NULL;
		unsigned int iLen = 0;
		tml_get_info(g_pMidi, NULL, NULL, NULL, NULL, &iLen);
		g_dEndMsec = iLen + 2500.0;   // release tail
		StartSong();
		fOk = true;
		}
	PAudioUnlock();
	if (pMidi) tml_free(pMidi);
	return fOk;
	}

bool PlatformMidiPlayFile(const char *szFileName)
	{
	FILE *f = fopen(szFileName, "rb");
	if (!f) return false;
	std::vector<unsigned char> buf;
	unsigned char tmp[4096]; size_t n;
	while ((n = fread(tmp, 1, sizeof tmp, f)) > 0) buf.insert(buf.end(), tmp, tmp + n);
	fclose(f);
	return PlatformMidiPlayMemory(buf.data(), buf.size());
	}

bool PlatformMidiPause()
	{
	bool f = false;
	PAudioLock();
	if (g_pMidi && g_fPlaying && !g_fPaused) { g_fPaused = true; if (g_pSF) tsf_note_off_all(g_pSF); f = true; }
	PAudioUnlock();
	return f;
	}

bool PlatformMidiResume()
	{
	bool f = false;
	PAudioLock();
	if (g_pMidi && g_fPlaying && g_fPaused) { g_fPaused = false; f = true; }
	PAudioUnlock();
	return f;
	}

bool PlatformMidiReplay()
	{
	bool f = false;
	PAudioLock();
	if (g_pMidi && g_pSF) { StartSong(); f = true; }
	PAudioUnlock();
	return f;
	}

void PlatformMidiStop()
	{
	PAudioLock();
	FreeSong();
	PAudioUnlock();
	}

bool PlatformMidiPlaying()
	{
	PAudioLock();
	bool f = g_fPlaying && !g_fPaused;
	PAudioUnlock();
	return f;
	}

bool PlatformMidiEnded() { PAudioLock(); bool f = g_fEnded; PAudioUnlock(); return f; }

void PlatformMidiSetEndCallback(void (*pfn)(void *), void *pUser)
	{
	PAudioLock(); g_pfnEnd = pfn; g_pEndUser = pUser; PAudioUnlock();
	}

void PAudioMidiFireEnd()
	{
	void (*pfn)(void *) = NULL; void *pUser = NULL;
	PAudioLock();
	if (g_fEndPending) { g_fEndPending = false; pfn = g_pfnEnd; pUser = g_pEndUser; }
	PAudioUnlock();
	if (pfn) pfn(pUser);
	}

void PlatformMidiSetGain(float fGain) { PAudioLock(); g_fGain = fGain < 0 ? 0 : fGain; PAudioUnlock(); }

void PAudioMidiShutdown()
	{
	PAudioLock();
	FreeSong();
	if (g_pSF) { tsf_close(g_pSF); g_pSF = NULL; }
	PAudioUnlock();
	}

static void ApplyMessage(const tml_message *m)
	{
	switch (m->type)
		{
		case TML_PROGRAM_CHANGE:
			tsf_channel_set_presetnumber(g_pSF, m->channel, m->program, m->channel == 9);
			break;
		case TML_NOTE_ON:
			if (m->velocity == 0) tsf_channel_note_off(g_pSF, m->channel, m->key);
			else tsf_channel_note_on(g_pSF, m->channel, m->key, (unsigned char)m->velocity / 127.0f);
			break;
		case TML_NOTE_OFF:
			tsf_channel_note_off(g_pSF, m->channel, m->key);
			break;
		case TML_PITCH_BEND:
			tsf_channel_set_pitchwheel(g_pSF, m->channel, m->pitch_bend);
			break;
		case TML_CONTROL_CHANGE:
			tsf_channel_midi_control(g_pSF, m->channel, m->control, m->control_value);
			break;
		}
	}

void PAudioMidiRender(float *pOut, int iFrames)
	{
	if (!g_pSF || !g_fPlaying || g_fPaused) return;
	static std::vector<float> tmp;
	const int Block = 64;
	while (iFrames > 0)
		{
		int n = iFrames < Block ? iFrames : Block;
		g_dMsec += n * 1000.0 / PAUDIO_RATE;
		while (g_pCur && g_pCur->time <= g_dMsec) { ApplyMessage(g_pCur); g_pCur = g_pCur->next; }
		if (tmp.size() < (size_t)n * 2) tmp.resize((size_t)n * 2);
		tsf_render_float(g_pSF, tmp.data(), n, 0);
		for (int i = 0; i < n * 2; i++) pOut[i] += tmp[i] * g_fGain;
		pOut += n * 2; iFrames -= n;
		if (!g_pCur && (g_dMsec >= g_dEndMsec || tsf_active_voice_count(g_pSF) == 0))
			{ g_fPlaying = false; g_fEnded = true; g_fEndPending = true; tsf_note_off_all(g_pSF); break; }
		}
	}
