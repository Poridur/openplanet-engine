/* OpenPlanet Engine - audio platform layer (internal)
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE. */
#pragma once
void PAudioLock();
void PAudioUnlock();
/* Called with the lock held: adds the MIDI synth output to pOut (stereo float). */
void PAudioMidiRender(float *pOut, int iFrames);
void PAudioMidiShutdown();
/* Called after the lock was released: fires the song-end callback if one is pending. */
void PAudioMidiFireEnd();
