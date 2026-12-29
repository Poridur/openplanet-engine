/* Copyright (C) 1998-2000  Matthes Bender  RedWolf Design */

/* Simple joystick handling with DirectInput 1 */

#include <Platform.h>
/* #include <WindowsX.h> (port: via Platform.h) */
/* #include <MMSystem.h> (port: via Platform.h) */

#include <Standard.h>
#include <StdJoystick.h>
#include <PlatformInput.h> /* port: PortGamepadGetState */

DWORD dwStdGamepadMaxX = 0;
DWORD dwStdGamepadMinX = 0;
DWORD dwStdGamepadMaxY = 0;
DWORD dwStdGamepadMinY = 0;

BOOL StdSetGamepadCalibration(int iMinX, int iMaxX, int iMinY, int iMaxY)
	{
	dwStdGamepadMaxX = iMaxX;
	dwStdGamepadMinX = iMinX;
	dwStdGamepadMaxY = iMaxY;
	dwStdGamepadMinY = iMinY;
	/* port: SDL axes always span 0..65535 (see StdGetJoyPos). An uncalibrated config (0/0)
	   would otherwise self-calibrate on the first, centred reading and report a permanent
	   "right/down". Start from the full range instead. */
	if (dwStdGamepadMaxX <= dwStdGamepadMinX) { dwStdGamepadMinX = 0; dwStdGamepadMaxX = 65535; }
	if (dwStdGamepadMaxY <= dwStdGamepadMinY) { dwStdGamepadMinY = 0; dwStdGamepadMaxY = 65535; }
	return TRUE;
	}

BOOL StdGetGamepadCalibration(int &iMinX, int &iMaxX, int &iMinY, int &iMaxY)
	{
	iMaxX = dwStdGamepadMaxX;
	iMinX = dwStdGamepadMinX;
	iMaxY = dwStdGamepadMaxY;
	iMinY = dwStdGamepadMinY;
	return TRUE;
	}

BOOL StdGetGamepad(int id, BOOL fExtended, DWORD &dwPos, DWORD &dwButtons)
	{
	DWORD dwXPos,dwYPos;

	if (!StdGetJoyPos(id,fExtended,dwXPos,dwYPos,dwButtons)) return FALSE;

	// Calibration range
	dwStdGamepadMaxX = Max(dwStdGamepadMaxX,dwXPos);
	dwStdGamepadMinX = Min(dwStdGamepadMinX,dwXPos);
	dwStdGamepadMaxY = Max(dwStdGamepadMaxY,dwYPos);
	dwStdGamepadMinY = Min(dwStdGamepadMinY,dwYPos);

	DWORD dwCenterX = (dwStdGamepadMaxX + dwStdGamepadMinX) / 2;
	DWORD dwCenterY = (dwStdGamepadMaxY + dwStdGamepadMinY) / 2;
	DWORD dwRangeX = (dwStdGamepadMaxX - dwCenterX) / 3;
	DWORD dwRangeY = (dwStdGamepadMaxY - dwCenterY) / 3;

	// Evaluate
	dwPos = PAD_None;
	if ( dwXPos < dwCenterX - dwRangeX )  dwPos |= PAD_Left;
	if ( dwXPos > dwCenterX + dwRangeX )  dwPos |= PAD_Right;
	if ( dwYPos < dwCenterY - dwRangeY )  dwPos |= PAD_Up;
	if ( dwYPos > dwCenterY + dwRangeY )  dwPos |= PAD_Down;

	return TRUE;

	}

BOOL StdGetJoyPos(int id, BOOL fExtended, DWORD &dwXPos, DWORD &dwYPos, DWORD &dwButtons)
  {
	/* port: joyGetPos/joyGetPosEx replaced by SDL_Gamepad (hotplug, port/src/PlatformInput.cpp).
	   Values keep the old raw shape: axes 0..65535, buttons as bit mask. */
	return PortGamepadGetState(id,&dwXPos,&dwYPos,&dwButtons) ? TRUE : FALSE;
  }

int GetFirstSetBit(DWORD dwBitArray)
	{
	for (int bitn=0; bitn<32; bitn++)
		if ( dwBitArray & ((DWORD) 1 << bitn) )
			return bitn;
	
	return -1;
	}

