/* OpenPlanet Engine - standalone test of the software CStdDDraw
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * Runs without a display (headless CStdDDraw) and additionally through the
 * SDL "dummy" video driver (window, renderer, PageFlip, coordinate mapping).
 * Writes PNG screenshots to <outdir>. Optional <gfxdir>: directory with the
 * bitmaps of Graphics.c4g (Loader1.bmp, Background.bmp, Cursor.bmp, C4.PAL...). */

#include <Platform.h>
#include <Standard.h>
#include <StdSurface.h>
#include <StdFacet.h>
#include <StdFont.h>
#include <StdDDraw.h>
#include <Bitmap256.h>
#include <PlatformWindow.h>
#include <PlatformGfx.h>
#include <SDL3/SDL.h>
#include <zlib.h>
#include <string>
#include <vector>

/* ------------------------------------------------------------- helpers --- */
static int iFailures = 0;
#define CHECK(x) do { if (!(x)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); iFailures++; } else printf("ok   %s\n", #x); } while (0)

static void PutBE32(std::vector<unsigned char> &v, uint32_t x)
	{ v.push_back(x >> 24); v.push_back(x >> 16); v.push_back(x >> 8); v.push_back(x); }
static void PngChunk(FILE *f, const char *szType, const std::vector<unsigned char> &d)
	{
	std::vector<unsigned char> c; PutBE32(c, (uint32_t) d.size());
	c.insert(c.end(), szType, szType + 4); c.insert(c.end(), d.begin(), d.end());
	uint32_t crc = crc32(0, &c[4], (uInt) (c.size() - 4)); PutBE32(c, crc);
	fwrite(&c[0], 1, c.size(), f);
	}
static bool SavePNG(const std::string &sFile, int w, int h, const uint32_t *pXRGB)
	{
	FILE *f = fopen(sFile.c_str(), "wb"); if (!f) return false;
	fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
	std::vector<unsigned char> ihdr; PutBE32(ihdr, w); PutBE32(ihdr, h);
	ihdr.push_back(8); ihdr.push_back(2); ihdr.push_back(0); ihdr.push_back(0); ihdr.push_back(0);
	PngChunk(f, "IHDR", ihdr);
	std::vector<unsigned char> raw;
	for (int y = 0; y < h; y++)
		{
		raw.push_back(0);
		for (int x = 0; x < w; x++) { uint32_t c = pXRGB[y * w + x]; raw.push_back(c >> 16); raw.push_back(c >> 8); raw.push_back(c); }
		}
	uLongf iLen = (uLong) raw.size() + (uLong) raw.size() / 1000 + 32; std::vector<unsigned char> z(iLen);
	compress(&z[0], &iLen, &raw[0], (uLong) raw.size()); z.resize(iLen);
	PngChunk(f, "IDAT", z); PngChunk(f, "IEND", std::vector<unsigned char>());
	fclose(f); return true;
	}
static bool SaveSurfacePNG(const std::string &sFile, CPortSurface *pSfc, const DWORD *pPal)
	{
	std::vector<uint32_t> px((size_t) pSfc->Wdt * pSfc->Hgt);
	for (int y = 0; y < pSfc->Hgt; y++) for (int x = 0; x < pSfc->Wdt; x++) px[y * pSfc->Wdt + x] = pPal[pSfc->Bits[y * pSfc->Pitch + x]];
	return SavePNG(sFile, pSfc->Wdt, pSfc->Hgt, &px[0]);
	}
static bool SaveZoomPNG(const std::string &sFile, CPortSurface *pSfc, const DWORD *pPal, int x0, int y0, int w, int h, int z)
	{
	std::vector<uint32_t> px((size_t) w * z * h * z);
	for (int y = 0; y < h * z; y++) for (int x = 0; x < w * z; x++) px[y * w * z + x] = pPal[pSfc->Bits[(y0 + y / z) * pSfc->Pitch + x0 + x / z]];
	return SavePNG(sFile, w * z, h * z, &px[0]);
	}
static BYTE Px(SURFACE s, int x, int y) { return s->Bits[y * s->Pitch + x]; }

/* A simple test palette: grey ramp + font colors as set by CStdFont */
static void MakePalette(BYTE *pPal)
	{
	for (int i = 0; i < 256; i++) { pPal[i * 3] = (i * 7) & 255; pPal[i * 3 + 1] = (i * 13) & 255; pPal[i * 3 + 2] = (i * 29) & 255; }
	pPal[0] = pPal[1] = pPal[2] = 0;
	}

/* --------------------------------------------------------- semantics ---- */
static void TestSemantics(CStdDDraw &DD)
	{
	printf("--- DirectDraw semantics\n");
	SURFACE a = DD.CreateSurface(10, 10), b = DD.CreateSurface(20, 20);
	CHECK(a && b && a->ColorKey == 0 && a->Pitch == 12);
	for (int y = 0; y < 10; y++) for (int x = 0; x < 10; x++) a->Bits[y * a->Pitch + x] = (x + y) % 3; /* contains key 0 */
	memset(b->Bits, 7, b->Pitch * b->Hgt);
	CHECK(DD.Blit(a, 0, 0, 10, 10, b, 5, 5, 10, 10, TRUE));
	CHECK(Px(b, 5, 5) == 7 && Px(b, 6, 5) == 1 && Px(b, 7, 5) == 2);   /* key 0 transparent */
	CHECK(DD.Blit(a, 0, 0, 10, 10, b, 5, 5, 10, 10, FALSE) && Px(b, 5, 5) == 0);
	/* no clipper: dest outside surface fails (DDERR_INVALIDRECT) */
	CHECK(!DD.Blit(a, 0, 0, 10, 10, b, 15, 15, 10, 10, FALSE));
	CHECK(!DD.Blit(a, 5, 5, 10, 10, b, 0, 0, 10, 10, FALSE));           /* source rect outside */
	CHECK(!DD.BlitFast(a, 0, 0, b, -1, 0, 10, 10));
	CHECK(!DD.Blit(a, 1, 0, 0x7fffffff, 10, b, 0, 0, 10, 10, FALSE));    /* sizes that wrap around */
	CHECK(!DD.Blit(a, 0, 0, 10, 10, b, 1, 0, 0x7fffffff, 10, FALSE));
	/* stretch 10x10 -> 20x20 */
	CHECK(DD.Blit(a, 0, 0, 10, 10, b, 0, 0, 20, 20, FALSE) && Px(b, 2, 0) == 1 && Px(b, 3, 1) == 1 && Px(b, 19, 19) == Px(a, 9, 9));
	/* shared clipper: apply, then change clip list -> attached surface sees new list */
	DD.ApplyPrimaryClipper(b);
	DD.SetPrimaryClipper(2, 2, 4, 4);
	memset(b->Bits, 7, b->Pitch * b->Hgt);
	CHECK(DD.Blit(a, 0, 0, 10, 10, b, -5, -5, 10, 10, FALSE));          /* clipped, inclusive bounds */
	CHECK(Px(b, 1, 1) == 7 && Px(b, 2, 2) == Px(a, 7, 7) && Px(b, 4, 4) == Px(a, 9, 9) && Px(b, 5, 4) == 7);
	DD.SetPrimaryClipper(0, 0, 19, 19);
	CHECK(DD.Blit(a, 0, 0, 10, 10, b, 15, 15, 10, 10, FALSE) && Px(b, 19, 19) == Px(a, 4, 4));
	DD.DetachPrimaryClipper(b); DD.NoPrimaryClipper();
	CHECK(!DD.Blit(a, 0, 0, 10, 10, b, 15, 15, 10, 10, FALSE));
	/* drawing primitives use the primary clip values (inclusive) */
	DD.SetPrimaryClipper(3, 3, 6, 6);
	memset(b->Bits, 0, b->Pitch * b->Hgt);
	DD.DrawBox(b, 0, 0, 19, 19, 9);
	CHECK(Px(b, 2, 3) == 0 && Px(b, 3, 3) == 9 && Px(b, 6, 6) == 9 && Px(b, 7, 6) == 0);
	DD.NoPrimaryClipper();
	/* store / sub / restore */
	DD.SetPrimaryClipper(0, 0, 100, 100); DD.SubPrimaryClipper(50, 10, 200, 40);
	int x1, y1, x2, y2; DD.GetPrimaryClipper(x1, y1, x2, y2);
	CHECK(x1 == 50 && y1 == 10 && x2 == 100 && y2 == 40);
	DD.RestorePrimaryClipper(); DD.GetPrimaryClipper(x1, y1, x2, y2);
	CHECK(x1 == 0 && x2 == 100); DD.NoPrimaryClipper();
	/* duplicate, shift color, lock */
	SURFACE c = DD.DuplicateSurface(a);
	CHECK(c && Px(c, 9, 9) == Px(a, 9, 9));
	DD.SurfaceShiftColorRange(c, 1, 2, 10); CHECK(Px(c, 1, 0) == 11 && Px(c, 0, 0) == 0);
	int iPitch, iW, iH; BYTE *p = DD.LockSurface(c, iPitch, &iW, &iH); CHECK(p && iPitch == 12 && iW == 10 && iH == 10); DD.UnLockSurface(c);
	/* page flip swaps buffers */
	memset(DD.lpBack->Bits, 5, DD.lpBack->Pitch * DD.lpBack->Hgt);
	memset(DD.lpPrimary->Bits, 6, DD.lpPrimary->Pitch * DD.lpPrimary->Hgt);
	CHECK(DD.PageFlip() && Px(DD.lpPrimary, 0, 0) == 5 && Px(DD.lpBack, 0, 0) == 6);
	DD.DestroySurface(a); DD.DestroySurface(b); DD.DestroySurface(c);
	}

/* -------------------------------------------------------------- scene --- */
static void DrawScene(CStdDDraw &DD, const std::string &sGfx, BYTE *pPal)
	{
	SURFACE sfc = DD.lpBack;
	DD.WipeSurface(sfc);
	bool fHaveGfx = false;
	if (!sGfx.empty())
		{
		/* Game palette */
		FILE *f = fopen((sGfx + "/C4.PAL").c_str(), "rb");
		if (f) { fHaveGfx = fread(pPal, 1, 768, f) == 768; fclose(f); }
		CSurface Bg, Cursor, Crew, Loader;
		if (Loader.Load((sGfx + "/Loader1.bmp").c_str()))
			{
			/* Loader in the top half, scaled down */
			DD.Blit(Loader.Surface, 0, 0, Loader.Wdt, Loader.Hgt, sfc, 0, 0, 320, 240, FALSE);
			}
		if (Bg.Load((sGfx + "/Background.bmp").c_str()))
			DD.BlitSurfaceTile(Bg.Surface, sfc, 320, 0, 320, 240, 0, 0, FALSE);
		if (Cursor.Load((sGfx + "/Cursor.bmp").c_str()))
			{
			DD.Blit(Cursor.Surface, 0, 0, Cursor.Wdt, Cursor.Hgt, sfc, 330, 10, Cursor.Wdt, Cursor.Hgt, TRUE);
			DD.Blit(Cursor.Surface, 0, 0, Cursor.Wdt, Cursor.Hgt, sfc, 330, 40, Cursor.Wdt * 2, Cursor.Hgt * 2, TRUE);
			}
		if (Crew.Load((sGfx + "/Crew.bmp").c_str()))
			{
			DD.Blit(Crew.Surface, 0, 0, Crew.Wdt, Crew.Hgt, sfc, 330, 120, Crew.Wdt, Crew.Hgt, TRUE);
			DD.BlitRotate(Crew.Surface, 0, 0, Crew.Hgt, Crew.Hgt, sfc, 450, 120, Crew.Hgt, Crew.Hgt, 3000);
			DD.BlitRotate(Crew.Surface, 0, 0, Crew.Hgt, Crew.Hgt, sfc, 500, 120, Crew.Hgt, Crew.Hgt, 9000);
			}
		}
	if (!fHaveGfx) MakePalette(pPal);
	/* Primitives (bottom half) with a clipper */
	DD.SetPrimaryClipper(10, 250, 629, 469);
	DD.DrawFrame(sfc, 10, 250, 629, 469, 31);
	DD.DrawBox(sfc, 20, 260, 120, 330, 47);
	for (int i = 0; i < 12; i++) DD.DrawLine(sfc, 140, 260, 140 + i * 15, 340, 31);
	DD.DrawCircle(sfc, 360, 300, 40, 39);
	int vtx[] = { 440, 260, 520, 330, 400, 340 };
	DD.DrawPolygon(sfc, 3, vtx, 55);
	DD.DrawBox(sfc, 600, 440, 700, 500, 63); /* clipped at 629/469 */
	/* Text */
	DD.TextOut("OpenPlanet Engine - Software-DirectDraw", sfc, 20, 350, FWhite, FBlack);
	DD.TextOut("Umlaute: \xc4\xd6\xdc \xe4\xf6\xfc \xdf  \x80 \x84Zitat\x93  |zweite Zeile (Trenner '|')", sfc, 20, 370, FRed, FBlack);
	DD.TextOut("Zentriert", sfc, 320, 420, FPlayer, FBlack, ACenter);
	DD.TextOut("Rechts", sfc, 620, 440, FWhite, FBlack, ARight);
	DD.NoPrimaryClipper();
	DD.SetPrimaryPalette(pPal);
	}

int main(int argc, char **argv)
	{
	std::string sOut = argc > 1 ? argv[1] : ".";
	std::string sGfx = argc > 2 ? argv[2] : "";
	BYTE Pal[768];

	/* --- headless --- */
	{
	CStdDDraw DD;
	CHECK(DD.Init(NULL, TRUE, 640, 480, FALSE));
	CHECK(lpDDraw == &DD && DD.lpPrimary && DD.lpBack && DD.lpBack->Wdt == 640);
	TestSemantics(DD);
	CHECK(DD.InitFont("Comic Sans MS", 10));
	printf("font: %s, height %d, width(W) %d\n", "Comic Sans MS", DD.TextHeight(), DD.TextWidth());
	DrawScene(DD, sGfx, Pal);
	CHECK(DD.PageFlip());
	CHECK(SaveSurfacePNG(sOut + "/gfx_headless.png", DD.lpPrimary, DD.GetPrimaryPaletteARGB()));
	SaveZoomPNG(sOut + "/gfx_text_system.png", DD.lpPrimary, DD.GetPrimaryPaletteARGB(), 15, 345, 330, 60, 3);
	DD.Clear();
	}

	/* --- embedded font comparison --- */
	{
#ifdef _WIN32
	_putenv("OPENPLANET_FONT=embedded");
#else
	setenv("OPENPLANET_FONT", "embedded", 1);
#endif
	CStdDDraw DD;
	CHECK(DD.Init(NULL, TRUE, 640, 480, FALSE));
	CHECK(DD.InitFont("Comic Sans MS", 10));
	DrawScene(DD, sGfx, Pal);
	DD.PageFlip();
	SaveSurfacePNG(sOut + "/gfx_embeddedfont.png", DD.lpPrimary, DD.GetPrimaryPaletteARGB());
	SaveZoomPNG(sOut + "/gfx_text_embedded.png", DD.lpPrimary, DD.GetPrimaryPaletteARGB(), 15, 345, 330, 60, 3);
#ifdef _WIN32
	_putenv("OPENPLANET_FONT=");
#else
	unsetenv("OPENPLANET_FONT");
#endif
	}

	/* --- SDL dummy video driver: window, renderer, presentation, input mapping --- */
	SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
	HWND hWnd = PortCreateMainWindow("gfx_test", 1280, 800, true);
	CHECK(hWnd != NULL);
	if (hWnd)
		{
		CHECK(PortGetSDLWindow(hWnd) != NULL && PortGetSDLWindow(NULL) == NULL);
		CStdDDraw DD;
		CHECK(DD.Init(hWnd, TRUE, 640, 480, FALSE));
		DD.InitFont("Comic Sans MS", 10);
		DrawScene(DD, sGfx, Pal);
		CHECK(DD.PageFlip());
		std::vector<uint32_t> Frame((size_t) hWnd->TexWdt * hWnd->TexHgt);
		CHECK(hWnd->TexWdt == 640 && PortReadWindowContent(hWnd, &Frame[0]));
		CHECK(SavePNG(sOut + "/gfx_presented.png", hWnd->TexWdt, hWnd->TexHgt, &Frame[0]));
		int w = 0, h = 0; SDL_GetWindowSize(PortGetSDLWindow(hWnd), &w, &h);
		int gx = -1, gy = -1;
		CHECK(PortWindowToGame(hWnd, w / 2.0f, h / 2.0f, gx, gy));
		printf("window %dx%d, center -> game %d,%d\n", w, h, gx, gy);
		CHECK(Abs(gx - 320) <= 1 && Abs(gy - 240) <= 1);
		CHECK(PortTouchToGame(hWnd, 0.0f, 0.5f, gx, gy) && gx == 0);
		int dummy; CHECK(!PortWindowToGame(NULL, 0, 0, dummy, dummy));
		/* console mode output into a second window */
		HWND hView = PortCreateMainWindow("viewport", 300, 200, false);
		CHECK(DD.BlitSurface2Window(DD.lpPrimary, 0, 0, 640, 480, hView, 0, 0, 300, 200));
		std::vector<uint32_t> View((size_t) hView->TexWdt * hView->TexHgt);
		CHECK(PortReadWindowContent(hView, &View[0]));
		SavePNG(sOut + "/gfx_window.png", hView->TexWdt, hView->TexHgt, &View[0]);
		PortDestroyMainWindow(hView);
		DD.Clear();
		PortDestroyMainWindow(hWnd);
		}
	else printf("SDL: %s\n", SDL_GetError());
	SDL_Quit();

	printf("%s (%d failures)\n", iFailures ? "FAILED" : "PASSED", iFailures);
	return iFailures ? 1 : 0;
	}
