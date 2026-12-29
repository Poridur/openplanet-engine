/* Copyright (C) 1998-2000  Matthes Bender  RedWolf Design */

/* Play midis using mci */

/* port: MCI replaced by a TinySoundFont software synth (port/src/PlatformAudioMidi.cpp).
   At the end of a song the HWND given to PlayMidi/ResumeMidi/ReplayMidi receives
   PostMessage(MM_MCINOTIFY, MCI_NOTIFY_SUCCESSFUL) like with MCI; MidiEnded() allows polling. */

BOOL PlayMidi(const char *sFileName, HWND appWnd = NULL);
BOOL PlayMidiMemory(const BYTE *pData, size_t iSize, HWND appWnd = NULL); /* port: no temp file needed */
BOOL PauseMidi();
BOOL ResumeMidi(HWND appWnd = NULL);
BOOL StopMidi();
BOOL ReplayMidi(HWND appWnd = NULL);
BOOL MidiPlaying();   /* port: song running (not paused, not finished) */
BOOL MidiAvailable(); /* port: a SoundFont was found */

BOOL MidiEnded();     /* port: song ran to its end by itself (replaces MM_MCINOTIFY) */
