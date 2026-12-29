/* OpenPlanet Engine - determinism / network sync debugging hooks (see port/src/SyncLog.cpp).
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE. */
#pragma once

/* Called once per C4Game::Execute: writes the state checksum line of the
 * current frame to $OPENPLANET_SYNC_LOG (no-op if unset or no new frame). */
void PortSyncLogFrame();

/* true and the seed if $OPENPLANET_RANDOM_SEED is set (tests only). */
bool PortSyncFixedSeed(int &riSeed);
