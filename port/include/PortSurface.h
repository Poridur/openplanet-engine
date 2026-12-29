/* OpenPlanet Engine - 8-bit software surface
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * Replaces IDirectDrawSurface2. The original engine renders exclusively in
 * 8-bit palette mode, so every surface is a plain indexed pixel buffer.
 * The primary surface is presented by the SDL3 backend (palette -> RGBA). */
#pragma once

#include <Platform.h>

struct CPortSurface
	{
	int Wdt = 0, Hgt = 0, Pitch = 0;  /* Pitch in bytes (== Wdt rounded up to 4) */
	BYTE *Bits = nullptr;            /* Wdt x Hgt indexed pixels, row-major */
	int ColorKey = -1;               /* transparent index for color-keyed blits, -1 = none */
	int LockCount = 0;
	/* Clipper attached by CStdDDraw::ApplyPrimaryClipper (inclusive coords) */
	bool HasClipper = false;
	int ClipX1 = 0, ClipY1 = 0, ClipX2 = 0, ClipY2 = 0;
	};

CPortSurface *PortCreateSurface(int iWdt, int iHgt);
void PortDestroySurface(CPortSurface *pSfc);
