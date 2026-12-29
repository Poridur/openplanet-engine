/* OpenPlanet Engine - dynamic game resolution (see port/include/DisplayScale.h)
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE. */
#include <C4Include.h>
#include <PlatformWindow.h>
#include <DisplayScale.h>

static bool AutoMode() { return Config.Graphics.Resolution == C4RES_Auto; }

/* Fit to the landscape: a viewport larger than the landscape shows the
   background around it (original behaviour, centred). In Auto mode a larger
   factor is taken instead while the border would be more than LandscapeSlack
   of the viewport, so small maps fill the screen (fewer, bigger pixels). */
static const int LandscapeSlack = 15; /* percent */

static bool ViewFitsLandscape(int iWdt, int iHgt)
	{
	if (GBackWdt <= 0 || GBackHgt <= 0) return true; /* no landscape yet */
	int iViews = Max(1, Game.GraphicsSystem.GetViewportCount());
	/* same split as C4GraphicsSystem::RecalculateViewports */
	int iViewsH = Max(1, (int) sqrt((double) iViews));
	int iViewsX = iViews / iViewsH + ((iViews % iViewsH) ? 1 : 0);
	int iAreaHgt = iHgt - Engine.DDraw.TextHeight();
	int iViewWdt = iWdt / iViewsX, iViewHgt = iAreaHgt / iViewsH;
	return iViewWdt * (100 - LandscapeSlack) <= GBackWdt * 100
	    && iViewHgt * (100 - LandscapeSlack) <= GBackHgt * 100;
	}

static bool AutoResolution(HWND hWnd, int &iWdt, int &iHgt)
	{
	PortAutoScale sc;
	if (!PortGetAutoScale(hWnd, sc)) return false;
	int k = sc.MinFactor;
	while (k < sc.MaxFactor && !ViewFitsLandscape(sc.UseWdt / k, sc.UseHgt / k)) k++;
	iWdt = sc.UseWdt / k; iHgt = sc.UseHgt / k;
	return iWdt > 0 && iHgt > 0;
	}

void PortAutoResolutionInit(HWND hWnd)
	{
	if (!AutoMode() || !hWnd) return;
	PortSetIntegerScaling(hWnd, true);
	int iWdt, iHgt;
	if (AutoResolution(hWnd, iWdt, iHgt))
		{ Config.Graphics.ResX = iWdt; Config.Graphics.ResY = iHgt; }
	}

void PortAutoResolutionCheck()
	{
	if (!AutoMode() || !Application.Fullscreen || !FullScreen.Active) return;
	if (!Application.hWindow || !Engine.DDraw.lpBack) return;
	int iWdt, iHgt;
	if (!AutoResolution(Application.hWindow, iWdt, iHgt)) return;
	if (iWdt == Config.Graphics.ResX && iHgt == Config.Graphics.ResY) return;
	if (!Engine.DDraw.PortResize(iWdt, iHgt)) return;
	Config.Graphics.ResX = iWdt; Config.Graphics.ResY = iHgt;
	Game.GraphicsSystem.PortResolutionChanged();
	}

/* Relayout after the flip chain changed its size (Config.Graphics.ResX/ResY):
   the same steps C4Game::Init does for the initial resolution. */
void C4GraphicsSystem::PortResolutionChanged()
	{
	int iWdt = Config.Graphics.ResX, iHgt = Config.Graphics.ResY;
	// Message board: full screen startup log or the bottom line
	if (MessageBoard.Output.Surface)
		{
		if (MessageBoard.IsStartup())
			MessageBoard.Output.Set(Engine.DDraw.lpBack, 0, 0, iWdt, iHgt);
		else
			MessageBoard.Output.Set(Engine.DDraw.lpBack, 0, iHgt - Engine.DDraw.TextHeight(), iWdt, Engine.DDraw.TextHeight());
		}
	// Viewports (resets menu positions), background
	RecalculateViewports();
	RedrawBackground = TRUE;
	/* the mouse cursor position is clamped into the new viewport by the next mouse move */
	}

void PortDrawLoader(C4Facet &fctLoader, C4Facet &cgo)
	{
	if (!lpDDraw || !fctLoader.Surface || !cgo.Surface || fctLoader.Wdt <= 0 || fctLoader.Hgt <= 0 || cgo.Wdt <= 0 || cgo.Hgt <= 0) return;
	int fx = fctLoader.X, fy = fctLoader.Y, fw = fctLoader.Wdt, fh = fctLoader.Hgt;
	/* crop the source to the target's aspect ratio (cover) */
	if ((long long) fw * cgo.Hgt > (long long) cgo.Wdt * fh)
		{ int w = (int) ((long long) fh * cgo.Wdt / cgo.Hgt); fx += (fw - w) / 2; fw = Max(1, w); }
	else if ((long long) fw * cgo.Hgt < (long long) cgo.Wdt * fh)
		{ int h = (int) ((long long) fw * cgo.Hgt / cgo.Wdt); fy += (fh - h) / 2; fh = Max(1, h); }
	lpDDraw->Blit(fctLoader.Surface, fx, fy, fw, fh, cgo.Surface, cgo.X, cgo.Y, cgo.Wdt, cgo.Hgt, TRUE);
	}
