/* OpenPlanet Engine - SDL3 windows and presentation
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE. */

#include <Platform.h>
#include <PlatformWindow.h>
#include <PortSurface.h>
#include <PlatformRegistry.h>
#include <SDL3/SDL.h>

static PlatformWindow *FirstWindow = nullptr;
/* Shared menu/game window (PortRetainMainWindow) and whether nobody owns it right now */
static PlatformWindow *RetainedWindow = nullptr;
static bool RetainedFree = false;
static PortOverlayFn OverlayHook = nullptr;

void PortSetOverlayHook(PortOverlayFn fn) { OverlayHook = fn; }

static bool IsValidWindow(HWND hWnd)
	{
	for (PlatformWindow *p = FirstWindow; p; p = p->Next)
		if (p == hWnd) return true;
	return false;
	}

/* -------------------------------------------------------------- windows --- */

HWND PortCreateMainWindow(const char *szTitle, int iWdt, int iHgt, bool fFullscreen)
	{
	if (iWdt <= 0 || iHgt <= 0) return nullptr;
	/* hand out the retained window again (menu <-> game) */
	if (RetainedWindow && RetainedFree)
		{
		PlatformWindow *pPW = RetainedWindow;
		RetainedFree = false;
		if (pPW->Window)
			{
			SDL_SetWindowTitle(pPW->Window, szTitle ? szTitle : "");
			if (pPW->Fullscreen != fFullscreen)
				{
				SDL_SetWindowFullscreenMode(pPW->Window, nullptr);
				SDL_SetWindowFullscreen(pPW->Window, fFullscreen);
				}
			}
		pPW->Fullscreen = fFullscreen;
		pPW->LogicalWdt = iWdt; pPW->LogicalHgt = iHgt;
		pPW->IntegerScale = false;
		pPW->UserData = nullptr;
		return pPW;
		}
	if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) return nullptr;
	SDL_WindowFlags dwFlags = SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_RESIZABLE;
	if (fFullscreen) dwFlags |= SDL_WINDOW_FULLSCREEN;
	/* tests: OPENPLANET_WINDOW_SIZE also sizes a game window started without the menu */
	int iWinWdt = iWdt, iWinHgt = iHgt;
	if (const char *szSize = SDL_getenv("OPENPLANET_WINDOW_SIZE"))
		{
		int a = 0, b = 0;
		if (SDL_sscanf(szSize, "%dx%d", &a, &b) == 2 && a >= 200 && b >= 150) { iWinWdt = a; iWinHgt = b; }
		}
	SDL_Window *pWnd = SDL_CreateWindow(szTitle ? szTitle : "", iWinWdt, iWinHgt, dwFlags);
	if (!pWnd) { SDL_QuitSubSystem(SDL_INIT_VIDEO); return nullptr; }
	SDL_Renderer *pRnd = SDL_CreateRenderer(pWnd, nullptr);
	if (!pRnd) { SDL_DestroyWindow(pWnd); SDL_QuitSubSystem(SDL_INIT_VIDEO); return nullptr; }
	SDL_SetRenderVSync(pRnd, 0);
	PlatformWindow *pPW = new PlatformWindow;
	pPW->Window = pWnd;
	pPW->Renderer = pRnd;
	pPW->Fullscreen = fFullscreen;
	pPW->LogicalWdt = iWdt; pPW->LogicalHgt = iHgt;
	pPW->Next = FirstWindow; FirstWindow = pPW;
	SDL_SetRenderDrawColor(pRnd, 0, 0, 0, 255);
	SDL_RenderClear(pRnd);
	SDL_RenderPresent(pRnd);
	return pPW;
	}

HWND PortCreateOffscreenWindow(int iWdt, int iHgt)
	{
	if (iWdt <= 0 || iHgt <= 0) return nullptr;
	if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) return nullptr; /* balanced by PortDestroyMainWindow */
	PlatformWindow *pPW = new PlatformWindow;
	pPW->Next = FirstWindow; FirstWindow = pPW;
	PortSetOffscreenSize(pPW, iWdt, iHgt);
	return pPW;
	}

void PortSetOffscreenSize(HWND hWnd, int iWdt, int iHgt)
	{
	if (!IsValidWindow(hWnd) || hWnd->Window || iWdt <= 0 || iHgt <= 0) return;
	if (hWnd->WinBuffer && hWnd->WinBufWdt == iWdt && hWnd->WinBufHgt == iHgt) return;
	delete [] hWnd->WinBuffer;
	hWnd->WinBuffer = new uint32_t[(size_t) iWdt * iHgt]();
	hWnd->WinBufWdt = iWdt; hWnd->WinBufHgt = iHgt;
	hWnd->LogicalWdt = iWdt; hWnd->LogicalHgt = iHgt;
	}

void PortDestroyMainWindow(HWND hWnd)
	{
	if (!IsValidWindow(hWnd)) return;
	if (hWnd == RetainedWindow) { RetainedFree = true; return; }
	for (PlatformWindow **pp = &FirstWindow; *pp; pp = &(*pp)->Next)
		if (*pp == hWnd) { *pp = hWnd->Next; break; }
	if (hWnd->Texture) SDL_DestroyTexture(hWnd->Texture);
	if (hWnd->Renderer) SDL_DestroyRenderer(hWnd->Renderer);
	if (hWnd->Window) SDL_DestroyWindow(hWnd->Window);
	delete [] hWnd->Frame;
	delete [] hWnd->WinBuffer;
	delete hWnd;
	SDL_QuitSubSystem(SDL_INIT_VIDEO);
	}

void PortRetainMainWindow(HWND hWnd)
	{
	if (hWnd && !IsValidWindow(hWnd)) return;
	if (hWnd == RetainedWindow) return;
	PlatformWindow *pOld = RetainedWindow; bool fOldFree = RetainedFree;
	RetainedWindow = hWnd; RetainedFree = false;
	if (pOld && fOldFree) PortDestroyMainWindow(pOld);
	}

static const char *FrontendSection = "OpenPlanet\\Frontend";

bool PortPreferFullscreen()
	{
	const char *szEnv = SDL_getenv("OPENPLANET_WINDOWED");
	if (szEnv && *szEnv && SDL_strcmp(szEnv, "0")) return false;
	char szVal[16] = "";
	if (PortIniGetString(FrontendSection, "Fullscreen", szVal, sizeof(szVal)) && szVal[0])
		return SDL_atoi(szVal) != 0;
	return true;
	}

void PortSetPreferFullscreen(bool fFullscreen)
	{
	PortIniSetString(FrontendSection, "Fullscreen", fFullscreen ? "1" : "0");
	}

SDL_Window *PortGetSDLWindow(HWND hWnd)
	{
	if (!IsValidWindow(hWnd)) return nullptr;
	return hWnd->Window;
	}

HWND PortFindWindow(uint32_t idSDLWindow)
	{
	for (PlatformWindow *p = FirstWindow; p; p = p->Next)
		if (p->Window && SDL_GetWindowID(p->Window) == idSDLWindow) return p;
	return nullptr;
	}

static void ApplyPresentation(HWND hWnd)
	{
	if (!hWnd->Renderer || hWnd->LogicalWdt <= 0 || hWnd->LogicalHgt <= 0) return;
	SDL_SetRenderLogicalPresentation(hWnd->Renderer, hWnd->LogicalWdt, hWnd->LogicalHgt,
		hWnd->IntegerScale ? SDL_LOGICAL_PRESENTATION_INTEGER_SCALE : SDL_LOGICAL_PRESENTATION_LETTERBOX);
	}

bool PortSetWindowFullscreen(HWND hWnd, bool fFullscreen, int iLogicalWdt, int iLogicalHgt)
	{
	if (!IsValidWindow(hWnd)) return false;
	if (hWnd->Window)
		{
		SDL_SetWindowFullscreenMode(hWnd->Window, nullptr); /* desktop mode, no mode switch */
		SDL_SetWindowFullscreen(hWnd->Window, fFullscreen);
		}
	hWnd->Fullscreen = fFullscreen;
	if (iLogicalWdt > 0 && iLogicalHgt > 0) { hWnd->LogicalWdt = iLogicalWdt; hWnd->LogicalHgt = iLogicalHgt; }
	ApplyPresentation(hWnd);
	return true;
	}

void PortSetIntegerScaling(HWND hWnd, bool fInteger)
	{
	if (!IsValidWindow(hWnd)) return;
	hWnd->IntegerScale = fInteger;
	ApplyPresentation(hWnd);
	}

void PortSetVSync(HWND hWnd, bool fVSync)
	{
	if (!IsValidWindow(hWnd) || !hWnd->Renderer) return;
	SDL_SetRenderVSync(hWnd->Renderer, fVSync ? 1 : 0);
	}

bool PortGetAutoScale(HWND hWnd, PortAutoScale &rScale)
	{
	if (!IsValidWindow(hWnd) || !hWnd->Window) return false;
	if (SDL_GetWindowFlags(hWnd->Window) & SDL_WINDOW_MINIMIZED) return false;
	int iPtW = 0, iPtH = 0, iPxW = 0, iPxH = 0;
	SDL_GetWindowSize(hWnd->Window, &iPtW, &iPtH);
	SDL_GetWindowSizeInPixels(hWnd->Window, &iPxW, &iPxH);
	if (iPtW <= 0 || iPtH <= 0 || iPxW <= 0 || iPxH <= 0) return false;
	float fDensity = (float) iPxW / iPtW;
	/* safe area: keep the notch side free (symmetric, so the centred image fits);
	   the bottom inset (home indicator) may overlap the game */
	int iInsetX = 0, iInsetY = 0;
	SDL_Rect rSafe;
	if (SDL_GetWindowSafeArea(hWnd->Window, &rSafe) && rSafe.w > 0 && rSafe.h > 0)
		{
		iInsetX = SDL_max(rSafe.x, iPtW - rSafe.x - rSafe.w);
		iInsetY = rSafe.y;
		}
	int iUseW = iPxW - (int) (2 * iInsetX * fDensity), iUseH = iPxH - (int) (2 * iInsetY * fDensity);
	if (iUseW < 320 || iUseH < 200) { iUseW = iPxW; iUseH = iPxH; }
	/* smallest factor: shorter side >= 480 game pixels where possible, a game pixel >= 1 point */
	int k = SDL_max(1, SDL_min(iUseW, iUseH) / 480);
	k = SDL_max(k, (int) SDL_ceilf(fDensity - 0.01f));
	/* the software renderer converts every pixel each frame: bound the size */
	while (iUseW / k > 2048 || iUseH / k > 1536) k++;
	/* largest factor: the engine's smallest classic mode is 320x200 */
	int kMax = SDL_max(1, SDL_min(iUseW / 320, iUseH / 200));
	if (kMax < k) k = kMax = SDL_max(1, SDL_min(k, kMax));
	if (const char *szScale = SDL_getenv("OPENPLANET_SCALE"))
		if (SDL_atoi(szScale) > 0) k = kMax = SDL_atoi(szScale);
	rScale.UseWdt = iUseW; rScale.UseHgt = iUseH;
	rScale.MinFactor = k; rScale.MaxFactor = kMax;
	return true;
	}

/* ------------------------------------------------------------ input map --- */

static bool WindowToLogical(HWND hWnd, float fWinX, float fWinY, float &rX, float &rY)
	{
	if (!IsValidWindow(hWnd)) return false;
	rX = fWinX; rY = fWinY;
	if (hWnd->Renderer)
		if (!SDL_RenderCoordinatesFromWindow(hWnd->Renderer, fWinX, fWinY, &rX, &rY))
			{ rX = fWinX; rY = fWinY; }
	return true;
	}

bool PortWindowToGame(HWND hWnd, float fWinX, float fWinY, int &iGameX, int &iGameY)
	{
	float fX, fY;
	if (!WindowToLogical(hWnd, fWinX, fWinY, fX, fY)) return false;
	int iX = (int) SDL_floorf(fX), iY = (int) SDL_floorf(fY);
	if (hWnd->LogicalWdt > 0) iX = SDL_clamp(iX, 0, hWnd->LogicalWdt - 1);
	if (hWnd->LogicalHgt > 0) iY = SDL_clamp(iY, 0, hWnd->LogicalHgt - 1);
	iGameX = iX; iGameY = iY;
	return true;
	}

bool PortWindowPointInGame(HWND hWnd, float fWinX, float fWinY)
	{
	float fX, fY;
	if (!WindowToLogical(hWnd, fWinX, fWinY, fX, fY)) return false;
	return fX >= 0 && fY >= 0 && fX < hWnd->LogicalWdt && fY < hWnd->LogicalHgt;
	}

bool PortTouchToGame(HWND hWnd, float fNormX, float fNormY, int &iGameX, int &iGameY)
	{
	if (!IsValidWindow(hWnd)) return false;
	int iWdt = hWnd->LogicalWdt, iHgt = hWnd->LogicalHgt;
	if (hWnd->Window) SDL_GetWindowSize(hWnd->Window, &iWdt, &iHgt);
	return PortWindowToGame(hWnd, fNormX * iWdt, fNormY * iHgt, iGameX, iGameY);
	}

/* --------------------------------------------------------- presentation --- */

static bool EnsureFrame(HWND hWnd, int iWdt, int iHgt)
	{
	if (hWnd->Frame && hWnd->TexWdt == iWdt && hWnd->TexHgt == iHgt) return true;
	delete [] hWnd->Frame;
	hWnd->Frame = new uint32_t[(size_t) iWdt * iHgt]();
	if (hWnd->Texture) { SDL_DestroyTexture(hWnd->Texture); hWnd->Texture = nullptr; }
	hWnd->TexWdt = iWdt; hWnd->TexHgt = iHgt;
	if (hWnd->Renderer)
		{
		hWnd->Texture = SDL_CreateTexture(hWnd->Renderer, SDL_PIXELFORMAT_XRGB8888,
		                                  SDL_TEXTUREACCESS_STREAMING, iWdt, iHgt);
		if (!hWnd->Texture) return false;
		SDL_SetTextureScaleMode(hWnd->Texture, SDL_SCALEMODE_NEAREST);
		}
	return true;
	}

/* Debug: OPENPLANET_SHOT_DIR=<dir> writes the presented frame as shot_NNN.png
   every OPENPLANET_SHOT_INTERVAL ms (default 2000). For tests without screen capture. */
static void DebugShot(HWND hWnd)
	{
	static const char *szDir = SDL_getenv("OPENPLANET_SHOT_DIR");
	if (!szDir || !hWnd->Frame) return;
	static Uint64 iNext = 0; static int iCount = 0;
	const char *szInt = SDL_getenv("OPENPLANET_SHOT_INTERVAL");
	Uint64 iNow = SDL_GetTicks();
	if (iNow < iNext) return;
	iNext = iNow + (szInt ? SDL_atoi(szInt) : 2000);
	SDL_Surface *pSfc = SDL_CreateSurfaceFrom(hWnd->TexWdt, hWnd->TexHgt, SDL_PIXELFORMAT_XRGB8888, hWnd->Frame, hWnd->TexWdt * 4);
	if (!pSfc) return;
	char szPath[1024]; SDL_snprintf(szPath, sizeof(szPath), "%s/shot_%03d.png", szDir, iCount++);
	SDL_SavePNG(pSfc, szPath);
	SDL_DestroySurface(pSfc);
	}

/* Upload Frame to the texture and present it */
static bool PresentFrame(HWND hWnd)
	{
	DebugShot(hWnd);
	if (!hWnd->Renderer || !hWnd->Texture || !hWnd->Frame) return hWnd->Frame != nullptr;
	void *pPixels; int iPitch;
	if (!SDL_LockTexture(hWnd->Texture, nullptr, &pPixels, &iPitch)) return false;
	for (int y = 0; y < hWnd->TexHgt; y++)
		memcpy((BYTE *) pPixels + (size_t) iPitch * y, hWnd->Frame + (size_t) hWnd->TexWdt * y, (size_t) hWnd->TexWdt * 4);
	SDL_UnlockTexture(hWnd->Texture);
	ApplyPresentation(hWnd);
	SDL_SetRenderDrawColor(hWnd->Renderer, 0, 0, 0, 255);
	SDL_RenderClear(hWnd->Renderer);
	SDL_RenderTexture(hWnd->Renderer, hWnd->Texture, nullptr, nullptr);
	if (OverlayHook)
		{
		OverlayHook(hWnd, hWnd->Renderer);
		SDL_SetRenderViewport(hWnd->Renderer, nullptr);
		SDL_SetRenderClipRect(hWnd->Renderer, nullptr);
		SDL_SetRenderScale(hWnd->Renderer, 1, 1);
		ApplyPresentation(hWnd);
		}
	return SDL_RenderPresent(hWnd->Renderer);
	}

bool PortPresentSurface(HWND hWnd, CPortSurface *pSfc, const DWORD *pPalette)
	{
	if (!IsValidWindow(hWnd) || !pSfc || !pSfc->Bits || !pPalette) return false;
	if (!EnsureFrame(hWnd, pSfc->Wdt, pSfc->Hgt)) return false;
	hWnd->LogicalWdt = pSfc->Wdt; hWnd->LogicalHgt = pSfc->Hgt;
	for (int y = 0; y < pSfc->Hgt; y++)
		{
		const BYTE *pSrc = pSfc->Bits + (size_t) pSfc->Pitch * y;
		uint32_t *pDst = hWnd->Frame + (size_t) pSfc->Wdt * y;
		for (int x = 0; x < pSfc->Wdt; x++) pDst[x] = pPalette[pSrc[x]];
		}
	return PresentFrame(hWnd);
	}

/* Console mode window buffer follows the window size (points) */
static bool EnsureWinBuffer(HWND hWnd)
	{
	int iWdt = hWnd->WinBufWdt, iHgt = hWnd->WinBufHgt;
	if (hWnd->Window) SDL_GetWindowSize(hWnd->Window, &iWdt, &iHgt);
	else if (!iWdt) { iWdt = hWnd->LogicalWdt; iHgt = hWnd->LogicalHgt; }
	if (iWdt <= 0 || iHgt <= 0) return false;
	if (hWnd->WinBuffer && iWdt == hWnd->WinBufWdt && iHgt == hWnd->WinBufHgt) return true;
	uint32_t *pNew = new uint32_t[(size_t) iWdt * iHgt]();
	if (hWnd->WinBuffer)
		for (int y = 0; y < SDL_min(iHgt, hWnd->WinBufHgt); y++)
			memcpy(pNew + (size_t) iWdt * y, hWnd->WinBuffer + (size_t) hWnd->WinBufWdt * y,
			       (size_t) SDL_min(iWdt, hWnd->WinBufWdt) * 4);
	delete [] hWnd->WinBuffer;
	hWnd->WinBuffer = pNew; hWnd->WinBufWdt = iWdt; hWnd->WinBufHgt = iHgt;
	return true;
	}

bool PortBlitToWindow(HWND hWnd, CPortSurface *pSfc, int fX, int fY, int fWdt, int fHgt,
                      int tX, int tY, int tWdt, int tHgt, const DWORD *pPalette)
	{
	if (!IsValidWindow(hWnd) || !pSfc || !pSfc->Bits || !pPalette) return false;
	if (fWdt <= 0 || fHgt <= 0 || tWdt <= 0 || tHgt <= 0) return false;
	if (!EnsureWinBuffer(hWnd)) return false;
	bool fStretch = (fWdt != tWdt) || (fHgt != tHgt);
	/* GDI semantics: clip to window client area, source pixels outside the surface are skipped */
	int x1 = SDL_max(tX, 0), y1 = SDL_max(tY, 0);
	int x2 = SDL_min(tX + tWdt, hWnd->WinBufWdt) - 1, y2 = SDL_min(tY + tHgt, hWnd->WinBufHgt) - 1;
	for (int y = y1; y <= y2; y++)
		{
		int sy = fY + (fStretch ? (int) ((int64_t) (y - tY) * fHgt / tHgt) : (y - tY));
		if (sy < 0 || sy >= pSfc->Hgt) continue;
		const BYTE *pSrc = pSfc->Bits + (size_t) pSfc->Pitch * sy;
		uint32_t *pDst = hWnd->WinBuffer + (size_t) hWnd->WinBufWdt * y;
		for (int x = x1; x <= x2; x++)
			{
			int sx = fX + (fStretch ? (int) ((int64_t) (x - tX) * fWdt / tWdt) : (x - tX));
			if (sx < 0 || sx >= pSfc->Wdt) continue;
			pDst[x] = pPalette[pSrc[sx]];
			}
		}
	if (!EnsureFrame(hWnd, hWnd->WinBufWdt, hWnd->WinBufHgt)) return false;
	hWnd->LogicalWdt = hWnd->WinBufWdt; hWnd->LogicalHgt = hWnd->WinBufHgt;
	memcpy(hWnd->Frame, hWnd->WinBuffer, (size_t) hWnd->WinBufWdt * hWnd->WinBufHgt * 4);
	return PresentFrame(hWnd);
	}

void PortRedrawWindow(HWND hWnd)
	{
	if (!IsValidWindow(hWnd)) return;
	PresentFrame(hWnd);
	}

bool PortReadWindowContent(HWND hWnd, uint32_t *pDst)
	{
	if (!IsValidWindow(hWnd) || !hWnd->Frame || !pDst) return false;
	memcpy(pDst, hWnd->Frame, (size_t) hWnd->TexWdt * hWnd->TexHgt * 4);
	return true;
	}
