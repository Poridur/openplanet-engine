/* OpenPlanet Engine - start menu (replaces the Planet.exe frontend)
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * Own SDL_Renderer based menu in port/src/frontend. main() runs it when the
 * program is started without a scenario; after the game the menu comes back
 * in the same process (menu and game share one window, PortRetainMainWindow). */
#pragma once

#include <string>

/* Shows the menu until the player starts a round (true, rCmdLine = engine
   command line: "scenario" "player"...) or quits (false). Loads/saves Config. */
bool PortFrontendRun(std::string &rCmdLine);
/* The last round could not be started: the menu shows this reason (engine log line, cp1252) */
void PortFrontendSetMessage(const char *szMessage);
/* Destroys the shared window at program end */
void PortFrontendShutdown();
