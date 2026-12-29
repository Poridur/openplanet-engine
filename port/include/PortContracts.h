/* OpenPlanet Engine - functions the app layer needs from other port layers.
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 * Implemented in the graphics (PlatformWindow) and input (PlatformInput) layers. */
#pragma once
#include <Platform.h>
#include <SDL3/SDL.h>

/* graphics layer */
#include <PlatformWindow.h>

/* input layer */
WORD PortKeyToVK(const SDL_KeyboardEvent &rEvent);
void PortInputProcessEvent(const SDL_Event *pEvent);
