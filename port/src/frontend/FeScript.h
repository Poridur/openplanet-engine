/* OpenPlanet Engine - scripted input for automated tests of menu and game
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * OPENPLANET_MENU_SCRIPT="cmd; cmd; ..." (or "@file" with one command per
 * line) is played back from a timer thread by pushing ordinary SDL events,
 * so it drives the start menu and the running game alike.
 *
 *   wait <ms>                      pause
 *   click <x> <y>                  left mouse click at window point x,y
 *   rclick <x> <y>                 right mouse click
 *   move <x> <y>                   mouse motion
 *   tap <x> <y>                    finger tap (touch)
 *   swipe <x1> <y1> <x2> <y2> [ms] finger drag
 *   hold <x> <y> [ms]              finger down, wait (default 800 ms), up
 *   fdown|fmove|fup <id> <x> <y>   single finger events (multi-touch: id 1, 2, ...)
 *   wheel <x> <y> <dy>             mouse wheel (dy > 0 scrolls up)
 *   key <name>                     key press + release (SDL key name: Return, Escape, Down, J, ...)
 *   keydown <name> / keyup <name>  hold a key / let it go (auto repeat is not simulated)
 *   text <string>                  text input (UTF-8, rest of the command)
 *   pad <button>                   gamepad button (a b x y back start leftshoulder rightshoulder dpup dpdown dpleft dpright)
 *   shot <name>                    screenshot of the window (menu, or game with touch
 *                                  controls) to $OPENPLANET_SHOT_DIR/<name>.png
 *   resize <w> <h>                 set the window size in points (leaves fullscreen)
 *   mdown|mup <x> <y> [r]          left (r: right) mouse button down / up
 *   drag <x1> <y1> <x2> <y2> [ms]  left button drag in steps (developer mode: move objects, draw)
 *   fileanswer <path>              answer for the next file dialog of the developer mode
 *                                  (path in native form; none = cancel)
 *   log <text>                     print to stderr
 *   quit                           SDL_EVENT_QUIT (ends the program)
 */
#pragma once

#include <SDL3/SDL.h>
#include <string>

/* starts playback once per process (no-op without the environment variable) */
void FeScriptStart();
/* user event type carrying a screenshot request (data1 = heap char* name) */
Uint32 FeScriptShotEvent();
/* window the events are addressed to and its size in points (finger coordinates) */
void FeScriptSetWindow(Uint32 idWindow, int iWdt, int iHgt);
/* main thread: executes script events that need it (resize); true if ev was one */
bool FeScriptHandleEvent(const SDL_Event &ev);
/* true while a script is running (menu renders continuously, no idle waits) */
bool FeScriptActive();
/* developer mode file dialogs: next scripted answer (fileanswer), false if none queued */
bool FeScriptTakeFileAnswer(std::string &rPath);
