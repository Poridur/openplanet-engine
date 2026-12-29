/* OpenPlanet Engine - graphics helpers (TrueType bitmap font rasterizer)
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * Replaces the GDI text output CStdFont used to build its bitmap font.
 * Font lookup for a face name (e.g. "Comic Sans MS"):
 *   1. env OPENPLANET_FONT=<path to .ttf>  (or "embedded" to skip system fonts)
 *   2. installed system font of that name (Windows/macOS/Linux font dirs)
 *   3. embedded Comic Neue (SIL OFL 1.1, port/third_party/fonts) */
#pragma once

#include <Platform.h>

struct CPortFont;

CPortFont *PortFontOpen(const char *szFaceName);
void PortFontClose(CPortFont *pFont);
/* Path of the font file in use ("<embedded>" for the built-in font) */
const char *PortFontGetSource(CPortFont *pFont);
/* GDI-like metrics for a cell height of iCellHgt pixels (LOGFONT lfHeight>0):
   piAdvance[256] receives the advance width of every cp1252 character. */
bool PortFontGetMetrics(CPortFont *pFont, int iCellHgt, int *piAdvance, int *piFontHgt);
/* Draw a cp1252 character 1-bit (no antialiasing, like GDI on 8-bit surfaces)
   with color index byCol into pDst, top-left of the character cell; clipped
   to iClipWdt x iClipHgt (ExtTextOut ETO_CLIPPED). */
void PortFontDrawChar(CPortFont *pFont, int iCellHgt, BYTE byChar, BYTE *pDst, int iPitch,
                      int iClipWdt, int iClipHgt, BYTE byCol);
/* cp1252 -> Unicode code point */
int PortCp1252ToUnicode(BYTE byChar);
