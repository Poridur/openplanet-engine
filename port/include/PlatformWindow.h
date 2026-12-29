/* OpenPlanet Engine - SDL3 windows and presentation
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * HWND (see Platform.h) is a pointer to struct PlatformWindow. Each window
 * owns an SDL_Window + SDL_Renderer + streaming texture. The 8-bit engine
 * image is converted through the palette to XRGB8888 and presented with
 * SDL logical presentation (letterbox or integer scaling, nearest filter),
 * so game coordinates stay ResX x ResY on any display / DPI. */
#pragma once

#include <Platform.h>

struct SDL_Window;
struct SDL_Renderer;
struct SDL_Texture;
struct CPortSurface;

struct PlatformWindow
	{
	SDL_Window *Window = nullptr;
	SDL_Renderer *Renderer = nullptr;
	SDL_Texture *Texture = nullptr;
	int TexWdt = 0, TexHgt = 0;
	uint32_t *Frame = nullptr;          /* CPU copy of the last presented image (TexWdt x TexHgt) */
	/* Logical (game) size of the presented content */
	int LogicalWdt = 0, LogicalHgt = 0;
	bool Fullscreen = false;
	bool IntegerScale = false;
	/* Window client content in console (windowed) mode, XRGB8888, size in points */
	uint32_t *WinBuffer = nullptr;
	int WinBufWdt = 0, WinBufHgt = 0;
	void *UserData = nullptr;           /* free for the application layer */
	PlatformWindow *Next = nullptr;
	};

/* --- window management (application layer) --- */
/* fFullscreen=true: "fullscreen desktop" (borderless, no display mode change).
   Initializes the SDL video subsystem if necessary. Returns NULL on failure. */
HWND PortCreateMainWindow(const char *szTitle, int iWdt, int iHgt, bool fFullscreen);
void PortDestroyMainWindow(HWND hWnd);
SDL_Window *PortGetSDLWindow(HWND hWnd);              /* nullptr-safe */
HWND PortFindWindow(uint32_t idSDLWindow);            /* SDL_WindowID -> HWND, NULL if unknown */

/* Switch between fullscreen desktop and window; iLogicalWdt/Hgt > 0 set the
   presentation size (CStdDDraw::Init does this with ResX x ResY). */
bool PortSetWindowFullscreen(HWND hWnd, bool fFullscreen, int iLogicalWdt = 0, int iLogicalHgt = 0);
void PortSetIntegerScaling(HWND hWnd, bool fInteger);  /* default: letterbox */
void PortSetVSync(HWND hWnd, bool fVSync);             /* default: off */
/* Dynamic resolution ("Auto"): the game image is the usable window area
   (window pixels minus symmetric horizontal safe-area insets, e.g. the notch)
   divided by an integer factor k (window pixels per game pixel), presented
   with PortSetIntegerScaling(true). MinFactor: the shorter side has at least
   480 game pixels where possible, a game pixel is never smaller than one point
   (phones), at most 2048x1536 game pixels. MaxFactor: at least 320x200 game
   pixels. OPENPLANET_SCALE=<k> forces k. false if hWnd is invalid or the
   window has no size (minimized). */
struct PortAutoScale { int UseWdt = 0, UseHgt = 0, MinFactor = 1, MaxFactor = 1; };
bool PortGetAutoScale(HWND hWnd, PortAutoScale &rScale);

/* --- one shared window for start menu and game (port/src/frontend) --- */
/* While a window is retained, PortDestroyMainWindow() only hands it back
   (SDL window and renderer stay alive) and the next PortCreateMainWindow()
   returns it again, so menu -> game -> menu switches do not recreate the
   window (no flicker, no fullscreen space animation). NULL ends retaining
   and destroys a window that is not in use. */
void PortRetainMainWindow(HWND hWnd);
/* Window or fullscreen for the game/menu window: false if env
   OPENPLANET_WINDOWED=1, else the stored frontend option (default: fullscreen). */
bool PortPreferFullscreen();
void PortSetPreferFullscreen(bool fFullscreen);

/* --- offscreen windows (developer mode viewports, port/src/console) --- */
/* A window without SDL window and renderer: PortBlitToWindow renders into its
   client buffer and keeps the result in Frame (TexWdt x TexHgt), which the
   console UI shows. Destroy with DestroyWindow / PortDestroyMainWindow. */
HWND PortCreateOffscreenWindow(int iWdt, int iHgt);
/* New client size (content is cleared) */
void PortSetOffscreenSize(HWND hWnd, int iWdt, int iHgt);

/* --- input coordinate mapping --- */
/* SDL window coordinates (mouse events, points) -> logical game coordinates
   (0..ResX-1 / 0..ResY-1), honouring letterbox, scaling and High-DPI.
   Results are clamped into the logical area. false if hWnd invalid. */
bool PortWindowToGame(HWND hWnd, float fWinX, float fWinY, int &iGameX, int &iGameY);
/* SDL touch finger coordinates (normalized 0..1 of the window) -> game coordinates */
bool PortTouchToGame(HWND hWnd, float fNormX, float fNormY, int &iGameX, int &iGameY);
/* true if the window point lies inside the presented content (not on a letterbox bar) */
bool PortWindowPointInGame(HWND hWnd, float fWinX, float fWinY);

/* --- presentation (used by CStdDDraw) --- */
/* Present a whole 8-bit surface with a 0xAARRGGBB palette */
bool PortPresentSurface(HWND hWnd, CPortSurface *pSfc, const DWORD *pPalette);
/* Console mode: copy (stretched) part of a surface into the window client
   buffer at tX,tY (window points) and present the window */
bool PortBlitToWindow(HWND hWnd, CPortSurface *pSfc, int fX, int fY, int fWdt, int fHgt,
                      int tX, int tY, int tWdt, int tHgt, const DWORD *pPalette);
/* Re-present the last content (expose / resize events) */
void PortRedrawWindow(HWND hWnd);
/* Present the fullscreen primary surface if it was changed outside PageFlip
   (call from the application's event loop, e.g. once per frame) */
void PortRefreshDisplay();
/* Called while a frame is presented, after the game image is drawn and before
   SDL_RenderPresent (on-screen controls). The hook may change the render state
   (logical presentation, viewport); it is restored afterwards. NULL removes it. */
typedef void (*PortOverlayFn)(HWND hWnd, SDL_Renderer *pRenderer);
void PortSetOverlayHook(PortOverlayFn fn);
/* Read back what was presented last (XRGB8888, TexWdt x TexHgt); for tests */
bool PortReadWindowContent(HWND hWnd, uint32_t *pDst);
