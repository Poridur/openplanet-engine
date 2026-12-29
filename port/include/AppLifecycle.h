/* OpenPlanet Engine - app lifecycle and on-screen keyboard (iOS, Android, harmless on the desktop)
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * - audio session hint (mix with other apps, respect the silent switch)
 * - app goes to the background / screen locks: pause the game (like the pause button),
 *   stop the audio device, save the config; resume audio when coming back
 * - on-screen keyboard: PortTextInputSet() shows/hides it, only on touch platforms */
#pragma once

struct SDL_Window;
struct SDL_Rect;

/* after SDL_Init, once */
void PortAppLifecycleInit();
/* true while the app is in the background */
bool PortAppInBackground();
/* True on iOS/Android: text input must be started explicitly (the keyboard pops up). */
bool PortTextInputIsOnScreenKeyboard();
/* Show (fWant) or hide the on-screen keyboard for pWin; pArea = text field in window points
   (the keyboard is kept clear of it), NULL = bottom strip. No-op on desktop platforms. */
void PortTextInputSet(SDL_Window *pWin, bool fWant, const SDL_Rect *pArea = nullptr);
