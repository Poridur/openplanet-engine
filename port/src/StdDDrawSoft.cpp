/* OpenPlanet Engine - software implementation of CStdDDraw (replaces DirectDraw)
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * The original engine used DirectDraw in 8-bit palette mode, mostly through
 * the emulation layer (HEL). This file reproduces the DirectDraw semantics the
 * engine relies on with plain indexed CPortSurface buffers:
 *  - CreateSurface: system memory surface, source color key = index 0
 *  - Blt (Blit/BlitSurface/BlitSurfaceTile/WipeSurface): honours an attached
 *    clipper; without clipper a destination rect outside the surface fails
 *    (DDERR_INVALIDRECT), source rect must lie inside the source surface,
 *    nearest-neighbour stretching, optional source color key
 *  - BltFast: no stretching, no color key, no clipping (rects must be valid)
 *  - one shared clipper object: SetPrimaryClipper changes the clip list seen
 *    by every surface that has it attached (lpBack + ApplyPrimaryClipper)
 *  - fullscreen: lpPrimary/lpBack form a flip chain (PageFlip swaps buffers)
 * The primary surface is presented through the SDL3 renderer
 * (port/src/PlatformWindow.cpp). */

#include <Platform.h>
#include <limits.h>
#include <vector>

#include <Standard.h>
#include <StdSurface.h>
#include <StdFacet.h>
#include <StdFont.h>
#include <StdDDraw.h>
#include <PlatformWindow.h>

/* ------------------------------------------------------------ surfaces --- */

CPortSurface *PortCreateSurface(int iWdt, int iHgt)
	{
	if (iWdt<=0 || iHgt<=0) return NULL;
	CPortSurface *pSfc = new CPortSurface;
	pSfc->Wdt = iWdt; pSfc->Hgt = iHgt;
	pSfc->Pitch = (iWdt+3) & ~3;
	pSfc->Bits = (BYTE*) calloc((size_t)pSfc->Pitch*iHgt, 1);
	if (!pSfc->Bits) { delete pSfc; return NULL; }
	return pSfc;
	}

void PortDestroySurface(CPortSurface *pSfc)
	{
	if (!pSfc) return;
	free(pSfc->Bits);
	delete pSfc;
	}

/* ------------------------------------------------------------- general --- */

void CStdDDraw::Default()
	{
	lpPrimary=NULL;
	lpBack=NULL;
	hDisplayWnd=NULL;
	fFullscreen=FALSE;
	ResX=ResY=0;
	for (int i=0; i<256; i++) PrimaryPalette[i]=0xFF000000;
	fClipperList=FALSE;
	ClipperX1=ClipperY1=ClipperX2=ClipperY2=0;
	fPrimaryDirty=FALSE;
	dwLastPresent=0;
	fBackAttached=FALSE;
	fPageLock=FALSE;
	Font.Default();
	ClipX1=ClipY1=INT_MIN;
	ClipX2=ClipY2=INT_MAX;
	StoreClipX1=ClipX1; StoreClipY1=ClipY1; StoreClipX2=ClipX2; StoreClipY2=ClipY2;
	Pattern=NULL;
	PatQuickMod=FALSE;
	}

void CStdDDraw::Clear()
	{
	Font.Clear();
	NoPattern();
	if (lpBack) { PortDestroySurface(lpBack); lpBack=NULL; }
	if (lpPrimary) { PortDestroySurface(lpPrimary); lpPrimary=NULL; }
	fBackAttached=FALSE;
	fClipperList=FALSE;
	hDisplayWnd=NULL;
	lpDDraw=NULL;
	}

BOOL CStdDDraw::Init(HWND hWnd, BOOL Fullscreen, int iResX, int iResY, BOOL fUsePageLock)
	{
	Clear(); Default();
	if (iResX<=0 || iResY<=0) return Error("SetDislpayMode failure.");
	ResX=iResX; ResY=iResY;
	fFullscreen=Fullscreen;
	hDisplayWnd=hWnd;

	if (!CreatePrimarySurfaces(Fullscreen))
		return Error("CreatePrimarySurfaces failure.");

	if (!CreatePrimaryClipper())
		return Error("CreatePrimaryClipper failure.");

	if (!CreatePrimaryPalette(Fullscreen ? lpPrimary : lpBack))
		return Error("CreatePrimaryPalette failure.");

	/* Fullscreen: "fullscreen desktop" presentation with ResX x ResY logical size */
	if (Fullscreen && hWnd)
		if (!SetDisplayMode(iResX,iResY,8))
			return Error("SetDislpayMode failure.");

	fPageLock = fUsePageLock;

	// Global access pointer
	lpDDraw = this;

	return TRUE;
	}

BOOL CStdDDraw::SetDisplayMode(int iResX, int iResY, int iColorDepth)
	{
	if (!hDisplayWnd) return FALSE;
	/* keep the window mode chosen at window creation (PortPreferFullscreen) */
	return PortSetWindowFullscreen(hDisplayWnd,hDisplayWnd->Fullscreen,iResX,iResY);
	}

BOOL CStdDDraw::CreatePrimarySurfaces(BOOL fFlipAttach)
	{
	// Flip chain: primary and back of display size, no color key
	if (fFlipAttach)
		{
		if (!(lpPrimary=PortCreateSurface(ResX,ResY))) return FALSE;
		if (!(lpBack=PortCreateSurface(ResX,ResY))) return FALSE;
		fBackAttached=TRUE;
		return TRUE;
		}
	// Console mode: primary (desktop stand-in) and system memory back
	if (!(lpPrimary=PortCreateSurface(ResX,ResY))) return FALSE;
	if (!(lpBack=CreateSurface(MaxResX,MaxResY))) return FALSE;
	fBackAttached=FALSE;
	return TRUE;
	}

BOOL CStdDDraw::CreatePrimaryClipper()
	{
	fClipperList=FALSE;
	return TRUE;
	}

BOOL CStdDDraw::CreatePrimaryPalette(SURFACE sfcAttachTo)
	{
	for (int i=0; i<256; i++) PrimaryPalette[i]=0xFF000000;
	return TRUE;
	}

BOOL CStdDDraw::AttachPrimaryPalette(SURFACE sfcSurface)
	{
	// All surfaces share the one primary palette
	return sfcSurface ? TRUE : FALSE;
	}

BOOL CStdDDraw::SurfaceSetColorKey(SURFACE sfcSurface, BYTE byCol)
	{
	if (!sfcSurface) return FALSE;
	sfcSurface->ColorKey=byCol;
	return TRUE;
	}

/* --------------------------------------------------------- presentation --- */

BOOL CStdDDraw::PresentPrimary(BOOL fForce)
	{
	if (!hDisplayWnd || !lpPrimary || !fFullscreen) return FALSE;
	DWORD dwNow=timeGetTime();
	if (!fForce && (dwNow-dwLastPresent<20)) { fPrimaryDirty=TRUE; return TRUE; }
	fPrimaryDirty=FALSE;
	dwLastPresent=dwNow;
	return PortPresentSurface(hDisplayWnd,lpPrimary,PrimaryPalette);
	}

void CStdDDraw::PortTouchPrimary(SURFACE sfcTarget)
	{
	// DirectDraw shows writes to the visible surface immediately
	if (sfcTarget && (sfcTarget==lpPrimary) && fFullscreen && hDisplayWnd)
		PresentPrimary(FALSE);
	}

BOOL CStdDDraw::PageFlip()
	{
	if (!lpPrimary || !lpBack) return FALSE;
	// Only a flip chain is flippable (DDERR_NOTFLIPPABLE otherwise)
	if (!fBackAttached) return FALSE;
	// Swap buffer memory: the surface pointers stay valid as with DirectDraw
	BYTE *pBits=lpPrimary->Bits; lpPrimary->Bits=lpBack->Bits; lpBack->Bits=pBits;
	PresentPrimary(TRUE);
	return TRUE;
	}

/* Dynamic resolution: give the flip chain a new size. The CPortSurface objects
   stay the same (facets keep pointing to lpPrimary/lpBack), only the pixel
   buffers are replaced. The content is cleared; the caller redraws. */
BOOL CStdDDraw::PortResize(int iResX, int iResY)
	{
	if (iResX<=0 || iResY<=0) return FALSE;
	if (!fBackAttached || !lpPrimary || !lpBack) return FALSE;
	if (lpPrimary->LockCount || lpBack->LockCount) return FALSE;
	if (iResX==ResX && iResY==ResY) return TRUE;
	int iPitch = (iResX+3) & ~3;
	BYTE *pPrim = (BYTE*) calloc((size_t)iPitch*iResY, 1);
	BYTE *pBack = (BYTE*) calloc((size_t)iPitch*iResY, 1);
	if (!pPrim || !pBack) { free(pPrim); free(pBack); return FALSE; }
	NoPrimaryClipper();
	SURFACE pSfcs[2] = { lpPrimary, lpBack };
	BYTE *pBits[2] = { pPrim, pBack };
	for (int i=0; i<2; i++)
		{
		free(pSfcs[i]->Bits);
		pSfcs[i]->Bits = pBits[i];
		pSfcs[i]->Wdt = iResX; pSfcs[i]->Hgt = iResY; pSfcs[i]->Pitch = iPitch;
		pSfcs[i]->HasClipper = false;
		}
	ResX=iResX; ResY=iResY;
	if (hDisplayWnd) PortSetWindowFullscreen(hDisplayWnd,hDisplayWnd->Fullscreen,ResX,ResY);
	return TRUE;
	}

void PortRefreshDisplay()
	{
	if (lpDDraw && lpDDraw->IsFullscreen())
		lpDDraw->PresentPrimary(TRUE);
	}

BOOL CStdDDraw::BlitSurface2Window(SURFACE sfcSource,
																	 int fX, int fY, int fWdt, int fHgt,
																	 HWND hWnd,
																	 int tX, int tY, int tWdt, int tHgt)
	{
	if (!sfcSource || !hWnd) return FALSE;
	// Original quirk: "(fHgt=tHgt)" - equal widths blit unstretched with target height
	if (fWdt==tWdt) fHgt=tHgt;
	return PortBlitToWindow(hWnd,sfcSource,fX,fY,fWdt,fHgt,tX,tY,tWdt,tHgt,PrimaryPalette);
	}

/* -------------------------------------------------------------- palette --- */

BOOL CStdDDraw::SetPrimaryPalette(BYTE *pBuf)
	{
	if (!pBuf) return FALSE;
	for (int cnt=0; cnt<256; cnt++)
		PrimaryPalette[cnt] = 0xFF000000 | ((DWORD)pBuf[cnt*3+0]<<16) | ((DWORD)pBuf[cnt*3+1]<<8) | (DWORD)pBuf[cnt*3+2];
	// Palette changes are visible immediately (fades)
	if (fFullscreen) PresentPrimary(TRUE);
	return TRUE;
	}

BOOL CStdDDraw::SetPrimaryPaletteQuad(BYTE *pBuf)
	{
	if (!pBuf) return FALSE;
	for (int cnt=0; cnt<256; cnt++)
		PrimaryPalette[cnt] = 0xFF000000 | ((DWORD)pBuf[cnt*4+2]<<16) | ((DWORD)pBuf[cnt*4+1]<<8) | (DWORD)pBuf[cnt*4+0];
	if (fFullscreen) PresentPrimary(TRUE);
	return TRUE;
	}

/* -------------------------------------------------------------- clipper --- */

BOOL CStdDDraw::SetPrimaryClipper(int iX1, int iY1, int iX2, int iY2)
	{
	// Set clip list of the shared clipper object, attach to back surface
	fClipperList=TRUE;
	ClipperX1=iX1; ClipperY1=iY1; ClipperX2=iX2; ClipperY2=iY2;
	if (lpBack)
		{
		lpBack->HasClipper=true;
		lpBack->ClipX1=iX1; lpBack->ClipY1=iY1; lpBack->ClipX2=iX2; lpBack->ClipY2=iY2;
		}
	// Store drawing clip values
	ClipX1=iX1; ClipY1=iY1;	ClipX2=iX2; ClipY2=iY2;
	return TRUE;
	}

BOOL CStdDDraw::ApplyPrimaryClipper(SURFACE sfcSurface)
	{
	if (!sfcSurface) return FALSE;
	sfcSurface->HasClipper=true;
	sfcSurface->ClipX1=ClipperX1; sfcSurface->ClipY1=ClipperY1;
	sfcSurface->ClipX2=ClipperX2; sfcSurface->ClipY2=ClipperY2;
	return TRUE;
	}

BOOL CStdDDraw::DetachPrimaryClipper(SURFACE sfcSurface)
	{
	if (!sfcSurface) return FALSE;
	sfcSurface->HasClipper=false;
	return TRUE;
	}

BOOL CStdDDraw::NoPrimaryClipper()
	{
	if (lpBack) lpBack->HasClipper=false;
	ClipX1=ClipY1=INT_MIN;
	ClipX2=ClipY2=INT_MAX;
	return TRUE;
	}

/* Effective Blt clip rect of a target (inclusive). The clip list of the shared
   clipper is authoritative (it may have changed after attaching). */
void CStdDDraw::PortGetBlitClip(SURFACE sfcTarget, int &rX1, int &rY1, int &rX2, int &rY2)
	{
	rX1=0; rY1=0; rX2=sfcTarget->Wdt-1; rY2=sfcTarget->Hgt-1;
	if (sfcTarget->HasClipper)
		{
		if (!fClipperList) { rX2=rX1-1; return; } // no clip list: nothing visible
		rX1=Max(rX1,ClipperX1); rY1=Max(rY1,ClipperY1);
		rX2=Min(rX2,ClipperX2); rY2=Min(rY2,ClipperY2);
		}
	}

/* -------------------------------------------------------------- surface --- */

SURFACE CStdDDraw::CreateSurface(int iWdt, int iHgt)
	{
	SURFACE sfcSurface = PortCreateSurface(iWdt,iHgt);
	if (!sfcSurface) return NULL;
	if (!SurfaceSetColorKey(sfcSurface,0))
		{ DestroySurface(sfcSurface); return NULL; }
	return sfcSurface;
	}

void CStdDDraw::DestroySurface(SURFACE sfcSurface)
	{
	if (!sfcSurface) return;
	// Never free the display surfaces through here
	if (sfcSurface==lpPrimary || sfcSurface==lpBack) return;
	PortDestroySurface(sfcSurface);
	}

BOOL CStdDDraw::GetSurfaceSize(SURFACE sfcSurface, int &iWdt, int &iHgt)
	{
	if (!sfcSurface) return FALSE;
	iWdt=sfcSurface->Wdt;
	iHgt=sfcSurface->Hgt;
	return TRUE;
	}

BYTE* CStdDDraw::LockSurface(SURFACE sfcSurface, int &lPitch, int *lpSfcWdt, int *lpSfcHgt)
	{
	if (!sfcSurface || !sfcSurface->Bits) return NULL;
	sfcSurface->LockCount++;
	if (lpSfcWdt) *lpSfcWdt=sfcSurface->Wdt;
	if (lpSfcHgt) *lpSfcHgt=sfcSurface->Hgt;
	lPitch=sfcSurface->Pitch;
	return sfcSurface->Bits;
	}

void CStdDDraw::UnLockSurface(SURFACE sfcSurface)
	{
	if (!sfcSurface) return;
	if (sfcSurface->LockCount>0) sfcSurface->LockCount--;
	if (!sfcSurface->LockCount) PortTouchPrimary(sfcSurface);
	}

HDC CStdDDraw::GetSurfaceDC(SURFACE sfcSurface)
	{
	// No GDI: text is rendered by CStdFont, window output by BlitSurface2Window
	return NULL;
	}

BOOL CStdDDraw::WipeSurface(SURFACE sfcSurface)
	{
	if (!sfcSurface) return FALSE;
	// Color fill blt with NULL dest rect: whole surface, clipped by clipper
	int x1,y1,x2,y2; PortGetBlitClip(sfcSurface,x1,y1,x2,y2);
	for (int y=y1; y<=y2; y++)
		if (x2>=x1) memset(sfcSurface->Bits+sfcSurface->Pitch*y+x1,0,x2-x1+1);
	PortTouchPrimary(sfcSurface);
	return TRUE;
	}

/* ----------------------------------------------------------------- blit --- */

BOOL CStdDDraw::BlitFast(SURFACE sfcSource, int fx, int fy,
								SURFACE sfcTarget, int tx, int ty, int wdt, int hgt)
	{
	if (!sfcSource || !sfcTarget) return FALSE;
	if (wdt<=0 || hgt<=0) return FALSE;
	// BltFast does not clip: invalid rects fail
	if (fx<0 || fy<0 || fx+wdt>sfcSource->Wdt || fy+hgt>sfcSource->Hgt) return FALSE;
	if (tx<0 || ty<0 || tx+wdt>sfcTarget->Wdt || ty+hgt>sfcTarget->Hgt) return FALSE;
	for (int y=0; y<hgt; y++)
		memmove(sfcTarget->Bits+sfcTarget->Pitch*(ty+y)+tx,
						sfcSource->Bits+sfcSource->Pitch*(fy+y)+fx, wdt);
	PortTouchPrimary(sfcTarget);
	return TRUE;
	}

BOOL CStdDDraw::Blit(SURFACE sfcSource, int fx, int fy, int fwdt, int fhgt,
										 SURFACE sfcTarget, int tx, int ty, int twdt, int thgt,
										 BOOL fSrcColKey)
	{
	if (!sfcSource || !sfcTarget) return FALSE;
	if (fwdt<=0 || fhgt<=0 || twdt<=0 || thgt<=0) return FALSE;
	// Source rect must be inside source surface
	if (fx<0 || fy<0 || (int64_t)fx+fwdt>sfcSource->Wdt || (int64_t)fy+fhgt>sfcSource->Hgt) return FALSE;
	// Without clipper the dest rect must be inside the target surface
	if (!sfcTarget->HasClipper)
		if (tx<0 || ty<0 || (int64_t)tx+twdt>sfcTarget->Wdt || (int64_t)ty+thgt>sfcTarget->Hgt) return FALSE;
	int cx1,cy1,cx2,cy2; PortGetBlitClip(sfcTarget,cx1,cy1,cx2,cy2);
	int x1=Max(tx,cx1), y1=Max(ty,cy1), x2=(int)Min((int64_t)tx+twdt-1,(int64_t)cx2), y2=(int)Min((int64_t)ty+thgt-1,(int64_t)cy2);
	if (x1>x2 || y1>y2) return TRUE; // completely clipped
	// Overlapping self blit: work on a copy of the source rect
	std::vector<BYTE> Tmp; const BYTE *pSrc; int iSrcPitch;
	if (sfcSource==sfcTarget)
		{
		Tmp.resize((size_t)fwdt*fhgt);
		for (int y=0; y<fhgt; y++) memcpy(&Tmp[(size_t)y*fwdt],sfcSource->Bits+sfcSource->Pitch*(fy+y)+fx,fwdt);
		pSrc=&Tmp[0]; iSrcPitch=fwdt;
		}
	else
		{ pSrc=sfcSource->Bits+sfcSource->Pitch*fy+fx; iSrcPitch=sfcSource->Pitch; }
	int iKey = (fSrcColKey && sfcSource->ColorKey>=0) ? sfcSource->ColorKey : -1;
	bool fStretch = (fwdt!=twdt) || (fhgt!=thgt);
	// Precalculated horizontal source offsets (nearest neighbour)
	std::vector<int> SrcX;
	if (fStretch)
		{
		SrcX.resize(x2-x1+1);
		for (int x=x1; x<=x2; x++) SrcX[x-x1]=(int)((int64_t)(x-tx)*fwdt/twdt);
		}
	for (int y=y1; y<=y2; y++)
		{
		int sy = fStretch ? (int)((int64_t)(y-ty)*fhgt/thgt) : (y-ty);
		const BYTE *pSrcLine = pSrc+iSrcPitch*sy;
		BYTE *pDst = sfcTarget->Bits+sfcTarget->Pitch*y+x1;
		if (!fStretch)
			{
			const BYTE *pS = pSrcLine+(x1-tx);
			if (iKey<0) memcpy(pDst,pS,x2-x1+1);
			else
				for (int x=x1; x<=x2; x++,pS++,pDst++)
					if (*pS!=iKey) *pDst=*pS;
			}
		else
			{
			if (iKey<0)
				for (int x=x1; x<=x2; x++,pDst++) *pDst=pSrcLine[SrcX[x-x1]];
			else
				for (int x=x1; x<=x2; x++,pDst++)
					{ BYTE b=pSrcLine[SrcX[x-x1]]; if (b!=iKey) *pDst=b; }
			}
		}
	PortTouchPrimary(sfcTarget);
	return TRUE;
	}

BOOL CStdDDraw::BlitSurface(SURFACE sfcSurface, SURFACE sfcTarget, int tx, int ty)
	{
	int wdt,hgt;
	if (!GetSurfaceSize(sfcSurface,wdt,hgt)) return FALSE;
	return Blit(sfcSurface,0,0,wdt,hgt,sfcTarget,tx,ty,wdt,hgt,FALSE);
	}

/* ----------------------------------------------------------------- text --- */

BOOL CStdDDraw::InitFont(const char *szFontName, int iSize)
	{
	if (!lpBack) return FALSE;
	iSize=iSize*16/10;
	return Font.Init(NULL,szFontName,iSize);
	}
