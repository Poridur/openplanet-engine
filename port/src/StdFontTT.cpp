/* OpenPlanet Engine - glyph source for the CStdFont bitmap font
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * The engine builds its font surface once (CStdFont::Init) from 1-bit glyphs
 * in a character cell of iCellHgt pixels (GDI LOGFONT lfHeight>0: 16 for the
 * default RXFontSize 10). Glyph sources, selected by OPENPLANET_FONT:
 *
 *   auto (default)   with FreeType: the installed system font of the configured
 *                    face name (Comic Sans MS, as in the original), rasterized
 *                    monochrome with its TrueType hinting like GDI; if that font
 *                    is not found (iOS, Android, most Linux systems) or the build
 *                    has no FreeType: pixel. Comic Sans MS is a Microsoft font and
 *                    is never shipped, only loaded from the system at run time.
 *   pixel            OpenPlanet Pixel, a hand-drawn pixel font for the 16 px
 *                    cell (port/res/fonts/OpenPlanetPixel.txt); one font pixel is
 *                    one game pixel, so text scales exactly like the graphics.
 *   system           installed TrueType font of the configured face name, else embedded
 *   embedded         embedded Comic Neue Bold (SIL OFL 1.1)
 *   <path>           any .ttf file
 *
 * OPENPLANET_FONT_SEARCH_OFF=1 skips the system font search of "auto" (pixel).
 *
 * TrueType fonts are rasterized 1-bit like GDI on an 8-bit DC, by
 * OPENPLANET_FONT_RASTER:
 *   auto (default)   freetype if built with OPENPLANET_FREETYPE, else stbfit
 *   freetype         FreeType, monochrome with the font's TrueType hinting
 *                    (what GDI did; looks like the original with Comic Sans MS)
 *   autohint         FreeType, monochrome with the FreeType auto-hinter
 *   stbfit           stb_truetype, x-height snapped to the pixel grid, each
 *                    glyph shifted to its sharpest sub-pixel phase, threshold 96
 *   stb              stb_truetype unhinted, threshold OPENPLANET_FONT_THRESHOLD
 *                    (default 80; the rasterizer of earlier port versions)
 *
 * GDI metrics: the ppem is the cell height scaled by unitsPerEm /
 * (usWinAscent + usWinDescent), the baseline sits at the scaled usWinAscent. */

#include <Platform.h>
#include <PlatformGfx.h>
#include <cmath>
#include <cstdio>
#include <string>
#include <filesystem>
#ifdef __APPLE__
#include <TargetConditionals.h>
#endif
#include <vector>

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "../third_party/stb_truetype.h"

#include "../third_party/fonts/ComicNeue-Bold.ttf.h"
#include "PixelFont.inc"

#ifdef OPENPLANET_HAVE_FREETYPE
#include <ft2build.h>
#include FT_FREETYPE_H
#endif

enum PortFontKind { PFK_Pixel, PFK_Stb, PFK_StbFit, PFK_FreeType, PFK_AutoHint };

struct CPortFont
	{
	PortFontKind Kind = PFK_Pixel;
	std::vector<unsigned char> Data;   /* file data (empty for embedded) */
	const unsigned char *pData = nullptr;
	size_t DataSize = 0;
	stbtt_fontinfo Info;
	int WinAscent = 0, WinDescent = 0, XHeight = 0;
	std::string Source;
#ifdef OPENPLANET_HAVE_FREETYPE
	FT_Library Library = nullptr;
	FT_Face Face = nullptr;
	int FaceCell = 0;                  /* cell height the face size is set for */
#endif
	~CPortFont()
		{
#ifdef OPENPLANET_HAVE_FREETYPE
		if (Face) FT_Done_Face(Face);
		if (Library) FT_Done_FreeType(Library);
#endif
		}
	};

int PortCp1252ToUnicode(BYTE byChar)
	{
	static const unsigned short Cp1252High[32] = {
		0x20AC,0xFFFF,0x201A,0x0192,0x201E,0x2026,0x2020,0x2021,0x02C6,0x2030,0x0160,0x2039,0x0152,0xFFFF,0x017D,0xFFFF,
		0xFFFF,0x2018,0x2019,0x201C,0x201D,0x2022,0x2013,0x2014,0x02DC,0x2122,0x0161,0x203A,0x0153,0xFFFF,0x017E,0x0178 };
	if (byChar >= 0x80 && byChar < 0xA0) return Cp1252High[byChar - 0x80];
	return byChar;
	}

static bool LoadFile(const std::string &sPath, std::vector<unsigned char> &rData)
	{
	FILE *f = fopen(sPath.c_str(), "rb");
	if (!f) return false;
	fseek(f, 0, SEEK_END); long iSize = ftell(f); fseek(f, 0, SEEK_SET);
	if (iSize <= 0) { fclose(f); return false; }
	rData.resize(iSize);
	bool fOk = fread(&rData[0], 1, iSize, f) == (size_t) iSize;
	fclose(f);
	return fOk;
	}

static bool InitFace(CPortFont *pFont)
	{
	int iOffset = stbtt_GetFontOffsetForIndex(pFont->pData, 0);
	if (iOffset < 0 || !stbtt_InitFont(&pFont->Info, pFont->pData, iOffset)) return false;
	/* OS/2 usWinAscent/usWinDescent as used by GDI; fall back to hhea */
	stbtt_uint32 os2 = stbtt__find_table((stbtt_uint8 *) pFont->pData, iOffset, "OS/2");
	if (os2)
		{
		pFont->WinAscent = ttUSHORT((stbtt_uint8 *) pFont->pData + os2 + 74);
		pFont->WinDescent = ttUSHORT((stbtt_uint8 *) pFont->pData + os2 + 76);
		if (ttUSHORT((stbtt_uint8 *) pFont->pData + os2) >= 2)
			pFont->XHeight = ttSHORT((stbtt_uint8 *) pFont->pData + os2 + 86);
		}
	if (pFont->WinAscent + pFont->WinDescent <= 0)
		{
		int iAsc, iDesc, iGap; stbtt_GetFontVMetrics(&pFont->Info, &iAsc, &iDesc, &iGap);
		pFont->WinAscent = iAsc; pFont->WinDescent = -iDesc;
		}
	return pFont->WinAscent + pFont->WinDescent > 0;
	}

static std::string LowerCase(std::string s)
	{
	for (char &c : s) c = (char) tolower((unsigned char) c);
	return s;
	}

/* Lower-case file names of the regular style of a GDI face name */
static void GetFaceFileNames(const char *szFace, std::vector<std::string> &rFiles)
	{
	std::string sFace = LowerCase(szFace ? szFace : "");
	if (sFace.empty()) return;
	if (sFace == "comic sans ms")
		{ rFiles.push_back("comic.ttf"); rFiles.push_back("comic sans ms.ttf"); rFiles.push_back("comic_sans_ms.ttf"); rFiles.push_back("comicsansms.ttf"); }
	else if (sFace == "arial")
		rFiles.push_back("arial.ttf");
	rFiles.push_back(sFace + ".ttf");
	std::string sUnderscore = sFace; for (char &c : sUnderscore) if (c == ' ') c = '_';
	rFiles.push_back(sUnderscore + ".ttf");
	}

/* Font directories of the platform (scanned recursively, a few levels deep).
   iOS/Android: none, there is no Comic Sans there (pixel font). */
static void GetFontDirs(std::vector<std::string> &rDirs)
	{
	const char *szHome = getenv("HOME");
	std::string sHome = szHome ? szHome : "";
#ifdef _WIN32
	const char *szWinDir = getenv("WINDIR");
	rDirs.push_back(std::string(szWinDir ? szWinDir : "C:\\Windows") + "\\Fonts");
	if (const char *szLocal = getenv("LOCALAPPDATA")) rDirs.push_back(std::string(szLocal) + "\\Microsoft\\Windows\\Fonts");
#elif defined(__APPLE__)
#if !TARGET_OS_IPHONE
	rDirs.push_back("/System/Library/Fonts/Supplemental");
	rDirs.push_back("/Library/Fonts");
	if (!sHome.empty()) rDirs.push_back(sHome + "/Library/Fonts");
	rDirs.push_back("/System/Library/Fonts");
#endif
#elif !defined(__ANDROID__)
	rDirs.push_back("/usr/share/fonts/truetype/msttcorefonts");
	rDirs.push_back("/usr/share/fonts");
	rDirs.push_back("/usr/local/share/fonts");
	if (const char *szXdg = getenv("XDG_DATA_HOME")) rDirs.push_back(std::string(szXdg) + "/fonts");
	if (!sHome.empty()) { rDirs.push_back(sHome + "/.local/share/fonts"); rDirs.push_back(sHome + "/.fonts"); }
#endif
	}

/* Case-insensitive search of the regular font file of a face name */
static bool FindSystemFont(const char *szFace, std::string &rPath)
	{
	namespace fs = std::filesystem;
	std::vector<std::string> Files, Dirs;
	GetFaceFileNames(szFace, Files);
	GetFontDirs(Dirs);
	if (Files.empty()) return false;
	/* by file name priority (comic.ttf before the others), per directory order */
	for (const std::string &sDir : Dirs)
		{
		std::error_code ec;
		if (!fs::is_directory(sDir, ec)) continue;
		std::vector<std::pair<int, std::string>> Found;
		fs::recursive_directory_iterator it(sDir, fs::directory_options::skip_permission_denied, ec), end;
		for (; !ec && it != end; it.increment(ec))
			{
			if (it.depth() > 4) { it.disable_recursion_pending(); }
			std::error_code ec2;
			if (!it->is_regular_file(ec2)) continue;
			std::string sName = LowerCase(it->path().filename().string());
			for (size_t i = 0; i < Files.size(); i++)
				if (sName == Files[i]) Found.push_back({ (int) i, it->path().string() });
			}
		if (!Found.empty())
			{
			size_t iBest = 0;
			for (size_t i = 1; i < Found.size(); i++) if (Found[i].first < Found[iBest].first) iBest = i;
			rPath = Found[iBest].second;
			return true;
			}
		}
	return false;
	}

static PortFontKind GetRasterKind()
	{
	const char *sz = getenv("OPENPLANET_FONT_RASTER");
	std::string s = sz ? sz : "auto";
#ifdef OPENPLANET_HAVE_FREETYPE
	if (s == "freetype" || s == "auto") return PFK_FreeType;
	if (s == "autohint") return PFK_AutoHint;
#endif
	if (s == "stb") return PFK_Stb;
	return PFK_StbFit;
	}

#ifdef OPENPLANET_HAVE_FREETYPE
static bool InitFreeType(CPortFont *pFont)
	{
	if (FT_Init_FreeType(&pFont->Library)) return false;
	if (FT_New_Memory_Face(pFont->Library, pFont->pData, (FT_Long) pFont->DataSize, 0, &pFont->Face)) return false;
	FT_Select_Charmap(pFont->Face, FT_ENCODING_UNICODE);
	return true;
	}
#endif

/* A TrueType font: system/embedded/path */
static bool LoadTrueType(CPortFont *pFont, const char *szFaceName, const char *szEnv)
	{
	pFont->Kind = GetRasterKind();
	std::vector<std::string> Candidates;
	bool fEmbeddedOnly = szEnv && !strcmp(szEnv, "embedded");
	if (szEnv && *szEnv && strcmp(szEnv, "embedded") && strcmp(szEnv, "system")) Candidates.push_back(szEnv);
	if (!fEmbeddedOnly) { std::string sFound; if (FindSystemFont(szFaceName, sFound)) Candidates.push_back(sFound); }
	bool fOk = false;
	for (const std::string &sPath : Candidates)
		if (LoadFile(sPath, pFont->Data))
			{
			pFont->pData = &pFont->Data[0]; pFont->DataSize = pFont->Data.size();
			if (InitFace(pFont)) { pFont->Source = sPath; fOk = true; break; }
			pFont->Data.clear();
			}
	if (!fOk)
		{
		/* Embedded fallback */
		pFont->pData = PortFontComicNeueBold; pFont->DataSize = sizeof(PortFontComicNeueBold);
		if (!InitFace(pFont)) return false;
		pFont->Source = "<embedded>";
		}
#ifdef OPENPLANET_HAVE_FREETYPE
	if (pFont->Kind == PFK_FreeType || pFont->Kind == PFK_AutoHint)
		if (!InitFreeType(pFont)) pFont->Kind = PFK_StbFit;
#endif
	return true;
	}

CPortFont *PortFontOpen(const char *szFaceName)
	{
	const char *szEnv = getenv("OPENPLANET_FONT");
	CPortFont *pFont = new CPortFont;
	bool fAuto = !szEnv || !*szEnv || !strcmp(szEnv, "auto");
	if (fAuto)
		{
#ifdef OPENPLANET_HAVE_FREETYPE
		/* default: Comic Sans MS from the system, hinted monochrome via FreeType */
		const char *szOff = getenv("OPENPLANET_FONT_SEARCH_OFF");
		std::string sPath;
		if ((!szOff || !*szOff || *szOff == '0') && FindSystemFont(szFaceName, sPath))
			{
			PortFontKind eKind = GetRasterKind();
			if (LoadFile(sPath, pFont->Data))
				{
				pFont->pData = &pFont->Data[0]; pFont->DataSize = pFont->Data.size();
				if (InitFace(pFont))
					{
					pFont->Kind = eKind;
					if (eKind == PFK_FreeType || eKind == PFK_AutoHint)
						if (!InitFreeType(pFont)) pFont->Kind = PFK_StbFit;
					pFont->Source = sPath;
					fprintf(stderr, "Font: %s (%s)\n", szFaceName ? szFaceName : "?",
					        pFont->Kind == PFK_FreeType ? "FreeType mono" : "system");
					return pFont;
					}
				}
			pFont->Data.clear(); pFont->pData = nullptr; pFont->DataSize = 0;
			}
#endif
		}
	if (fAuto || !strcmp(szEnv, "pixel"))
		{
		pFont->Kind = PFK_Pixel;
		pFont->Source = "<OpenPlanet Pixel>";
		fprintf(stderr, "Font: OpenPlanet Pixel%s\n", fAuto ? " (fallback)" : "");
		return pFont;
		}
	if (!LoadTrueType(pFont, szFaceName, szEnv)) { delete pFont; return nullptr; }
	fprintf(stderr, "Font: %s (%s)\n", pFont->Source.c_str(), pFont->Kind == PFK_FreeType ? "FreeType mono" : "TrueType");
	return pFont;
	}

void PortFontClose(CPortFont *pFont)
	{
	delete pFont;
	}

const char *PortFontGetSource(CPortFont *pFont)
	{
	return pFont ? pFont->Source.c_str() : "";
	}

/* ------------------------------------------------------- pixel font --- */

/* The pixel font is drawn for its 16 px cell; other cell heights get it
   centered (small differences) or a TrueType fallback (see PortFontGetMetrics). */
static bool PixelFits(int iCellHgt) { return iCellHgt >= PixelFontHeight - 2 && iCellHgt <= PixelFontHeight + 8; }

static void PixelDrawChar(BYTE byChar, int iCellHgt, BYTE *pDst, int iPitch, int iClipWdt, int iClipHgt, BYTE byCol)
	{
	int iOffY = (iCellHgt - PixelFontHeight) / 2;
	const unsigned short *pRows = PixelFontRows[byChar];
	for (int y = 0; y < PixelFontHeight; y++)
		{
		int ty = y + iOffY;
		if (ty < 0 || ty >= iClipHgt || !pRows[y]) continue;
		for (int x = 0; x < 16 && x < iClipWdt; x++)
			if (pRows[y] >> x & 1) pDst[iPitch * ty + x] = byCol;
		}
	}

/* ---------------------------------------------------------- TrueType --- */

static int GetGlyph(CPortFont *pFont, BYTE byChar)
	{
	int iCode = PortCp1252ToUnicode(byChar);
	if (iCode == 0xFFFF) return 0;
	return stbtt_FindGlyphIndex(&pFont->Info, iCode);
	}

/* GDI: integer ppem for a positive lfHeight (cell height) */
static int GetPpem(CPortFont *pFont, int iCellHgt)
	{
	int iUpem = ttUSHORT(pFont->Info.data + pFont->Info.head + 18);
	return (int) lround((double) iCellHgt * iUpem / (pFont->WinAscent + pFont->WinDescent));
	}

static float GetStbScale(CPortFont *pFont, int iCellHgt)
	{
	float fScale = (float) iCellHgt / (float) (pFont->WinAscent + pFont->WinDescent);
	if (pFont->Kind == PFK_StbFit && pFont->XHeight > 0)
		{
		/* snap the x-height to whole pixels: flat tops of lowercase letters */
		float fX = pFont->XHeight * fScale, fXRound = floorf(fX + 0.5f);
		if (fXRound >= 1) fScale *= fXRound / fX;
		}
	return fScale;
	}

static int GetBaseline(CPortFont *pFont, int iCellHgt)
	{
	if (pFont->Kind == PFK_FreeType || pFont->Kind == PFK_AutoHint)
		{
		int iUpem = ttUSHORT(pFont->Info.data + pFont->Info.head + 18);
		return (int) lround((double) pFont->WinAscent * GetPpem(pFont, iCellHgt) / iUpem);
		}
	return (int) (pFont->WinAscent * GetStbScale(pFont, iCellHgt) + 0.5f);
	}

#ifdef OPENPLANET_HAVE_FREETYPE
static FT_GlyphSlot LoadFreeTypeGlyph(CPortFont *pFont, int iCellHgt, BYTE byChar, bool fRender)
	{
	if (pFont->FaceCell != iCellHgt)
		{
		int iPpem = GetPpem(pFont, iCellHgt);
		if (FT_Set_Pixel_Sizes(pFont->Face, iPpem, iPpem)) return nullptr;
		pFont->FaceCell = iCellHgt;
		}
	int iCode = PortCp1252ToUnicode(byChar);
	FT_UInt iGlyph = iCode == 0xFFFF ? 0 : FT_Get_Char_Index(pFont->Face, iCode);
	FT_Int32 iFlags = FT_LOAD_TARGET_MONO | (pFont->Kind == PFK_AutoHint ? FT_LOAD_FORCE_AUTOHINT : 0);
	if (FT_Load_Glyph(pFont->Face, iGlyph, iFlags)) return nullptr;
	if (fRender && FT_Render_Glyph(pFont->Face->glyph, FT_RENDER_MODE_MONO)) return nullptr;
	return pFont->Face->glyph;
	}
#endif

bool PortFontGetMetrics(CPortFont *pFont, int iCellHgt, int *piAdvance, int *piFontHgt)
	{
	if (!pFont || iCellHgt <= 0) return false;
	if (pFont->Kind == PFK_Pixel && !PixelFits(iCellHgt))
		{
		/* configured font size far from the pixel font: TrueType instead */
		if (!LoadTrueType(pFont, nullptr, "embedded")) return false;
		}
	for (int c = 0; c < 256; c++)
		{
		if (pFont->Kind == PFK_Pixel) { piAdvance[c] = PixelFontAdvance[c]; continue; }
#ifdef OPENPLANET_HAVE_FREETYPE
		if (pFont->Kind == PFK_FreeType || pFont->Kind == PFK_AutoHint)
			{
			FT_GlyphSlot pSlot = LoadFreeTypeGlyph(pFont, iCellHgt, (BYTE) c, false);
			piAdvance[c] = pSlot ? (int) ((pSlot->advance.x + 32) >> 6) : 0;
			continue;
			}
#endif
		int iAdv, iLsb;
		stbtt_GetGlyphHMetrics(&pFont->Info, GetGlyph(pFont, (BYTE) c), &iAdv, &iLsb);
		piAdvance[c] = (int) (iAdv * GetStbScale(pFont, iCellHgt) + 0.5f);
		}
	if (piFontHgt) *piFontHgt = iCellHgt;
	return true;
	}

static int PortFontThreshold() { const char *sz = getenv("OPENPLANET_FONT_THRESHOLD"); return sz ? atoi(sz) : 80; }

static void PutPixel(BYTE *pDst, int iPitch, int tx, int ty, int iClipWdt, int iClipHgt, BYTE byCol)
	{
	if (tx >= 0 && tx < iClipWdt && ty >= 0 && ty < iClipHgt) pDst[iPitch * ty + tx] = byCol;
	}

void PortFontDrawChar(CPortFont *pFont, int iCellHgt, BYTE byChar, BYTE *pDst, int iPitch,
                      int iClipWdt, int iClipHgt, BYTE byCol)
	{
	if (!pFont || !pDst) return;
	/* Control characters have no glyph (drawn as nothing) */
	if (byChar < 32) return;
	if (pFont->Kind == PFK_Pixel) { PixelDrawChar(byChar, iCellHgt, pDst, iPitch, iClipWdt, iClipHgt, byCol); return; }
	int iBaseline = GetBaseline(pFont, iCellHgt);
#ifdef OPENPLANET_HAVE_FREETYPE
	if (pFont->Kind == PFK_FreeType || pFont->Kind == PFK_AutoHint)
		{
		FT_GlyphSlot pSlot = LoadFreeTypeGlyph(pFont, iCellHgt, byChar, true);
		if (!pSlot) return;
		const FT_Bitmap &b = pSlot->bitmap;
		for (int y = 0; y < (int) b.rows; y++)
			for (int x = 0; x < (int) b.width; x++)
				if (b.buffer[y * b.pitch + (x >> 3)] >> (7 - (x & 7)) & 1)
					PutPixel(pDst, iPitch, pSlot->bitmap_left + x, iBaseline - pSlot->bitmap_top + y, iClipWdt, iClipHgt, byCol);
		return;
		}
#endif
	int iGlyph = GetGlyph(pFont, byChar);
	if (stbtt_IsGlyphEmpty(&pFont->Info, iGlyph)) return;
	float fScale = GetStbScale(pFont, iCellHgt);
	int iThreshold = PortFontThreshold();
	float fShiftX = 0;
	if (pFont->Kind == PFK_StbFit)
		{
		/* grid fitting light: the horizontal sub-pixel phase with the fewest
		   half-covered pixels gives the crispest stems */
		iThreshold = 96;
		long iBest = -1;
		for (int i = 0; i < 4; i++)
			{
			float fSx = i * 0.25f; int x0, y0, x1, y1;
			stbtt_GetGlyphBitmapBoxSubpixel(&pFont->Info, iGlyph, fScale, fScale, fSx, 0, &x0, &y0, &x1, &y1);
			int iW = x1 - x0, iH = y1 - y0; if (iW <= 0 || iH <= 0) continue;
			std::vector<unsigned char> Cov((size_t) iW * iH);
			stbtt_MakeGlyphBitmapSubpixel(&pFont->Info, &Cov[0], iW, iH, iW, fScale, fScale, fSx, 0, iGlyph);
			long iGrey = 0; for (unsigned char c : Cov) iGrey += c < 128 ? c : 255 - c;
			if (iBest < 0 || iGrey < iBest) { iBest = iGrey; fShiftX = fSx; }
			}
		}
	int x0, y0, x1, y1;
	stbtt_GetGlyphBitmapBoxSubpixel(&pFont->Info, iGlyph, fScale, fScale, fShiftX, 0, &x0, &y0, &x1, &y1);
	int iW = x1 - x0, iH = y1 - y0;
	if (iW <= 0 || iH <= 0) return;
	std::vector<unsigned char> Cov((size_t) iW * iH);
	stbtt_MakeGlyphBitmapSubpixel(&pFont->Info, &Cov[0], iW, iH, iW, fScale, fScale, fShiftX, 0, iGlyph);
	for (int y = 0; y < iH; y++)
		for (int x = 0; x < iW; x++)
			if (Cov[(size_t) y * iW + x] >= iThreshold)
				PutPixel(pDst, iPitch, x0 + x, iBaseline + y0 + y, iClipWdt, iClipHgt, byCol);
	}
