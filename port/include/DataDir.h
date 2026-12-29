/* OpenPlanet Engine - game data directory search
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * The game content is not part of the program. Where the program finds it
 * (first hit wins; every candidate must pass PortIsDataDir):
 *   1. environment OPENPLANET_DATA
 *   2. the working directory (command line use, "--data" does a chdir first)
 *   3. the path remembered in openplanet.ini ([OpenPlanet] DataDir, set by the menu)
 *   4. next to the program: its folder, "ClonkPlanet", "Game", "data" inside it;
 *      for a macOS app bundle the folder that contains the .app
 *   5. the per-user data folder PortDefaultDataDir()
 * All paths here are native (OS) paths in UTF-8. */
#pragma once
#include <string>

/* true if the folder looks like an extracted game (contains Objects.c4d) */
bool PortIsDataDir(const std::string &sNativeDir);
/* per-user game folder: ~/Library/Application Support/OpenPlanetEngine/Game,
   %APPDATA%\OpenPlanetEngine\Game, $XDG_DATA_HOME/openplanet/game (~/.local/share/openplanet/game) */
std::string PortDefaultDataDir();
/* searches as listed above; "" if nothing was found */
std::string PortFindDataDir();
/* makes the folder the game data directory (chdir + PortSetDataPath);
   fRemember also stores it in openplanet.ini. */
bool PortUseDataDir(const std::string &sNativeDir, bool fRemember);
/* PortFindDataDir + PortUseDataDir (no remember). Returns false if no data was found. */
bool PortInitDataDir();
