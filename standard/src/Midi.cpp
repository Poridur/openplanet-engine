/* Copyright (C) 1998-2000  Matthes Bender  RedWolf Design */

/* Play midis using mci */

/* port: MCI replaced by the SDL3/TinySoundFont synth, see PlatformAudio.h */

#include <Platform.h>
#include <PlatformAudio.h>
#include <Midi.h>
#include <stdio.h>

/* port: song end notification, provided by the application layer (port/include/PlatformMessages.h) */
#ifndef MM_MCINOTIFY
#define MM_MCINOTIFY 0x03B9
#define MCI_NOTIFY_SUCCESSFUL 0x0001
BOOL PostMessage(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
#endif

static HWND g_hNotifyWnd = NULL;
static void MidiEndCallback(void *)
	{
	if (g_hNotifyWnd) PostMessage(g_hNotifyWnd, MM_MCINOTIFY, MCI_NOTIFY_SUCCESSFUL, 0);
	}
static void SetNotify(HWND hWnd)
	{
	g_hNotifyWnd = hWnd;
	PlatformMidiSetEndCallback(MidiEndCallback, NULL);
	}

BOOL PlayMidi(const char *sFileName, HWND appWnd)
	{
  SetNotify(appWnd);
  return PlatformMidiPlayFile(sFileName) ? TRUE : FALSE;
	}

BOOL PlayMidiMemory(const BYTE *pData, size_t iSize, HWND appWnd)
	{
  SetNotify(appWnd);
  return PlatformMidiPlayMemory(pData, iSize) ? TRUE : FALSE;
	}

BOOL PauseMidi()
	{
	return PlatformMidiPause() ? TRUE : FALSE;
	}

BOOL ResumeMidi(HWND appWnd)
	{
	SetNotify(appWnd);
	return PlatformMidiResume() ? TRUE : FALSE;
	}

BOOL StopMidi()
	{
	PlatformMidiStop();
	return TRUE;
	}

BOOL ReplayMidi(HWND appWnd)
	{
	SetNotify(appWnd);
	return PlatformMidiReplay() ? TRUE : FALSE;
	}

BOOL MidiPlaying()
	{
	return PlatformMidiPlaying() ? TRUE : FALSE;
	}

BOOL MidiAvailable()
	{
	return PlatformMidiAvailable() ? TRUE : FALSE;
	}

BOOL MidiEnded()
	{
	return PlatformMidiEnded() ? TRUE : FALSE;
	}
