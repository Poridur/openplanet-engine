/* OpenPlanet Engine - audio platform layer
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * Software mixer (sound effect voices + MIDI synthesizer) on top of SDL3.
 * The mixer renders 44.1 kHz float stereo. It can be driven by an SDL audio
 * device (normal operation) or pulled manually with PlatformAudioMix()
 * (offline rendering / tests: PlatformAudioInit(false)). */
#pragma once

#include <stddef.h>
#include <stdint.h>

#define PAUDIO_RATE 44100

/* --- mixer ------------------------------------------------------------- */
/* fOpenDevice=false: no SDL device, caller pulls samples with PlatformAudioMix. */
bool PlatformAudioInit(bool fOpenDevice = true);
void PlatformAudioShutdown();
bool PlatformAudioReady();
/* Stop/continue the device (app in the background, screen locked). Voices and the MIDI
 * song keep their position; the callback is not called while paused. */
void PlatformAudioPause();
void PlatformAudioResume();
/* Render iFrames stereo frames (interleaved float, PAUDIO_RATE) into pOut. */
void PlatformAudioMix(float *pOut, int iFrames);

/* --- sound effects (shape follows DirectSound static buffers) ---------- */
struct PAudioSound;
/* pData: raw PCM, iBits 8 (unsigned) or 16 (signed LE). iVoices = simultaneous instances. */
PAudioSound *PAudioSoundCreate(const void *pData, size_t iBytes, int iChannels, int iRate, int iBits, int iVoices);
void PAudioSoundDestroy(PAudioSound *pSnd);
/* Start a free voice (steals the oldest if iVoices>1 and all busy). false if none available. */
bool PAudioSoundPlay(PAudioSound *pSnd, bool fLoop);
void PAudioSoundStop(PAudioSound *pSnd);
bool PAudioSoundPlaying(PAudioSound *pSnd);
int  PAudioSoundVoices(PAudioSound *pSnd);
bool PAudioSoundVoicePlaying(PAudioSound *pSnd, int iVoice);
/* Linear gain (0..1). */
void PAudioSoundSetGain(PAudioSound *pSnd, float fGain);

/* --- MIDI (TinySoundFont) ---------------------------------------------- */
/* Path of the SoundFont: explicit path, else env OPENPLANET_SOUNDFONT, else search list
 * (see PlatformAudioMidi.cpp). Loading happens lazily on the first play. */
void PlatformMidiSetSoundFont(const char *szPath);
/* true if a SoundFont file was found (does not load it). */
bool PlatformMidiAvailable();
const char *PlatformMidiSoundFontPath();
/* folder where a SoundFont is looked for first (shown in the menu hint); with a trailing separator */
const char *PlatformMidiSoundFontFolder();
bool PlatformMidiPlayMemory(const void *pData, size_t iBytes);
bool PlatformMidiPlayFile(const char *szFileName);
bool PlatformMidiPause();
bool PlatformMidiResume();
bool PlatformMidiReplay();
void PlatformMidiStop();
/* true while a song is running and not paused (false after it ended). */
bool PlatformMidiPlaying();
/* true once the song ended by itself (not after Stop); reset by the next play. */
bool PlatformMidiEnded();
/* Called (from the audio thread, outside the mixer lock) when a song ends by itself. */
void PlatformMidiSetEndCallback(void (*pfn)(void *), void *pUser);
/* 0..1 master volume of the music. */
void PlatformMidiSetGain(float fGain);
