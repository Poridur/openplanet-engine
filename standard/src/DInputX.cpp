/* Copyright (C) 1998-2000  Matthes Bender  RedWolf Design */

/* A mouse handling wrapper to DirectInput */

/* port: DirectInput is gone. The globals below (MouseX/Y/B0-2) are now fed by
   PortInputProcessEvent() (port/src/PlatformInput.cpp) from SDL events, in game
   coordinates. The original function names stay as the interface. */

#include <Platform.h>
#include <stdarg.h>
#include <stdio.h>

#include <DInputX.h>

int DIRangeX1, DIRangeY1, DIRangeX2, DIRangeY2;
int MouseX, MouseY, MouseB0, MouseB1, MouseB2;
long MouseStatus=0;
int g_dxFuzz=0;
int g_dyFuzz=0;
int g_iSensitivity=0;

BOOL InitDirectInput(HINSTANCE g_hinst, HWND hwnd, int resx, int resy)
	{
	/* port: no device to create; the SDL event loop delivers the mouse */
	SetMouseRange(0,0,resx-1,resy-1);
	CenterMouse();
	MouseB0=MouseB1=MouseB2=0;
	return TRUE;
	}

void DeInitDirectInput()
	{
	/* port: nothing to release */
	}

void ClipMouse2Range()
  {
  if (MouseX < DIRangeX1) MouseX = DIRangeX1;
  if (MouseX > DIRangeX2) MouseX = DIRangeX2;
  if (MouseY < DIRangeY1) MouseY = DIRangeY1;
  if (MouseY > DIRangeY2) MouseY = DIRangeY2;
  }

void DIMouseUpdatePosition(int dx, int dy)
  {
  dx += g_dxFuzz; g_dxFuzz = 0;
  dy += g_dyFuzz; g_dyFuzz = 0;
  switch (g_iSensitivity) 
    {
    case 1: dx *= 2; dy *= 2; break;
    case -1: g_dxFuzz = dx % 2; g_dyFuzz = dy % 2; dx /= 2; dy /= 2; break;
    }
  MouseX += dx; MouseY += dy;
  ClipMouse2Range();
  }

void SetMouseRange(int x1, int y1, int x2, int y2)
  {
  DIRangeX1=x1; DIRangeY1=y1;
  DIRangeX2=x2; DIRangeY2=y2;
  ClipMouse2Range();
  }

void CenterMouse()
  {
  MouseX=(DIRangeX2-DIRangeX1)/2; 
  MouseY=(DIRangeY2-DIRangeY1)/2;
  ClipMouse2Range();
  }  

void DirectInputSyncAcquire(BOOL fActive)
  {
  /* port: focus handling is done by the SDL window layer */
  }

void DirectInputCritical() 
  {                     
  /* port: input arrives through PortInputProcessEvent(); nothing to poll */
  }
