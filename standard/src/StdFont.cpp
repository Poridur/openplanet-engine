/* Copyright (C) 1998-2000  Matthes Bender  RedWolf Design */

/* Class providing a quick bitmap font in DirectDraw created using true type */

#include <Platform.h>
#include <stdio.h>
/* #include <DDraw.h> (port: via Platform.h) */

#include <Standard.h>
#include <StdSurface.h>
#include <StdFacet.h>
#include <StdFont.h>
#include <StdDDraw.h>
#include <PlatformGfx.h> /* port */

const int FNT_CharSpace = 0;

CStdFont::CStdFont()
	{
	Default();
	}

CStdFont::~CStdFont()
	{
	Clear();
	}

void CStdFont::Default()
	{
	Surface.Default();
	for (int cnt=0; cnt<FNT_MaxChar; cnt++)	Character[cnt].Default();
	}

void CStdFont::Clear()
	{
	Surface.Clear();
	for (int cnt=0; cnt<FNT_MaxChar; cnt++)	Character[cnt].Clear();
	}

/* port: GDI font creation (CreateFont/GetTextExtentPoint32/ExtTextOut on the
   surface DC) replaced by the stb_truetype rasterizer in port/src/StdFontTT.cpp.
   Layout, color rows and palette handling are as in the original. */
BOOL CStdFont::Init(HDC hdc, const char *szFontname, int iSize)
	{
	BYTE byColorIndex[FNT_MaxCol]={31,16,39,47,55,63,71,79,87,95};
	int cnt;
	
	// Open TrueType font
	CPortFont *pFont = PortFontOpen(szFontname);
	if (!pFont) return FALSE;
	
	// Get character & surface extent
	int iAdvance[FNT_MaxChar];
	int iSfcWdt=0,iFontHgt=0;
	if (!PortFontGetMetrics(pFont,iSize,iAdvance,&iFontHgt)) { PortFontClose(pFont); return FALSE; }
	for (cnt=0; cnt<FNT_MaxChar; cnt++)
		{
		Character[cnt].Wdt=iAdvance[cnt];
		iSfcWdt+=iAdvance[cnt]+FNT_CharSpace;
		}

	// Create font surface
	if (!Surface.Create(iSfcWdt,(iFontHgt+2)*FNT_MaxCol)) { PortFontClose(pFont); return FALSE; }
	// Set font index colors
	for (cnt=0; cnt<FNT_MaxCol; cnt++) Surface.SetPalette(byColorIndex[cnt],20*cnt+30,10*cnt,5*cnt);
	Surface.AttachPalette();

	// Set & draw characters (1-bit, color index of the row, clipped to the cell)
	int cx=0,cy=0;
	if (!Surface.Lock()) { PortFontClose(pFont); return FALSE; }
	for (int cnt2=0; cnt2<FNT_MaxCol; cnt2++)
		{
		for (cnt=0; cnt<FNT_MaxChar; cnt++)
			{
			PortFontDrawChar(pFont,iSize,(BYTE)cnt,Surface.Bits+Surface.Pitch*cy+cx,Surface.Pitch,
											 Character[cnt].Wdt,iFontHgt,byColorIndex[cnt2]);
			Character[cnt].Set(Surface.Surface,cx,0,Character[cnt].Wdt,iFontHgt);
			cx+=Character[cnt].Wdt+FNT_CharSpace; 
			}
		cy+=iFontHgt+FNT_CharSpace; cx=0;
		}
	Surface.Unlock();

	// Close font
	PortFontClose(pFont);
	
	// Success 
	return TRUE;
	}

BOOL CStdFont::CharOut(BYTE chChar, SURFACE sfcSurface, int iX, int iY, int iColor)
	{
	if (iColor!=FTrans)	Character[chChar].Draw(sfcSurface,iX,iY,0,BoundBy(iColor,0,FNT_MaxCol-1));
	return TRUE;
	}

BOOL CStdFont::StringOut(const char *szText, SURFACE sfcDest, int iTx, int iTy, int iFCol, int iBCol, BYTE byForm)
	{
	if (!szText) return FALSE;
	// Alignment
	switch (byForm)
		{
		case ACenter: iTx-=GetTextWidth(szText)/2; break;
		case ARight:  iTx-=GetTextWidth(szText);	 break;
		}
	// Draw string
	for (szText; *szText; szText++)
		{
		CharOut(*((BYTE*)szText),sfcDest,iTx+1,iTy+1,iBCol);
		CharOut(*((BYTE*)szText),sfcDest,iTx,iTy,iFCol);
		iTx+=Character[*((BYTE*)szText)].Wdt;
		}
	return TRUE;
	}

int CStdFont::GetTextWidth(const char *szText)
	{
	if (!szText) return FALSE;
	int iLineWidth=0,iMaxLineWidth=0;
	for (const char *cPos=szText; *cPos; *cPos++)
		{
		// Line break
		if (*cPos == '|') iLineWidth=0;
		// Add line width
		else iLineWidth += Character[*((BYTE*)cPos)].Wdt;
		// Get max line
		if (iLineWidth>iMaxLineWidth) iMaxLineWidth=iLineWidth;
		}
	return iMaxLineWidth;
	}

int CStdFont::GetTextHeight(const char *szText)
	{
	if (!szText) return Character[0].Hgt;
	int iLines = 1 + SCharCount('|',szText);
	int iResult=0; /* port: VC6 for-scope */
	for (; *szText; szText++) iResult=Max(iResult,Character[*((BYTE*)szText)].Hgt);
	iResult*=iLines; 
	return iResult;
	}

BOOL CStdFont::TextOut(const char *szText, SURFACE sfcDest, int iTx, int iTy, int iFCol, int iBCol, BYTE byForm)
	{
	static char szLinebuf[2500+1];
	for (int cnt=0; SCopySegment(szText,cnt,szLinebuf,'|',2500); cnt++,iTy+=GetTextHeight())
		StringOut(szLinebuf,sfcDest,iTx,iTy,iFCol,iBCol,byForm);
	return TRUE;
	}

BOOL CStdFont::TextExtent(const char *szText, int &rWdt, int &rHgt)
	{
	rWdt = GetTextWidth(szText); rHgt = GetTextHeight(szText);
	return TRUE;
	}
