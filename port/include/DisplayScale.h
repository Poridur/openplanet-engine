/* OpenPlanet Engine - dynamic game resolution ("Auto", Graphics.Resolution=4)
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * In Auto mode the logical engine resolution (Config.Graphics.ResX/ResY, the
 * size of the 8-bit flip chain) follows the window: PortGetAutoResolution
 * (PlatformWindow.cpp) picks an integer scale factor, the image is presented
 * with integer scaling (no stretching, no black bars apart from < 1 game
 * pixel and the safe-area insets). When the window changes (resize, rotation,
 * fullscreen switch, display change) the flip chain is resized in place and
 * the engine layout (message board, viewports, menus) is recalculated.
 * The resolution only affects drawing; see docs/PORTING.md (determinism). */
#pragma once

#include <Platform.h>

struct C4Facet;

/* Called after the fullscreen carrier window exists (C4FullScreen::Init),
   before CStdDDraw::Init: sets Config.Graphics.ResX/ResY for Auto mode. */
void PortAutoResolutionInit(HWND hWnd);
/* Called once per frame from C4FullScreen::Execute: applies a changed
   window size (Auto mode only). */
void PortAutoResolutionCheck();
/* Loader screen: draw the picture so that it fills cgo without distortion
   (cropped to the target's aspect ratio; the classic 4:3 modes are unchanged). */
void PortDrawLoader(C4Facet &fctLoader, C4Facet &cgo);
