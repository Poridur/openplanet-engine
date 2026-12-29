/* OpenPlanet Engine - developer mode viewport windows
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * Port versions of the console parts of engine/src/C4Viewport.cpp (excluded
 * there with #ifdef PORT_CONSOLE_WINDOWS). The logic follows the original
 * (RedWolf Design, Clonk Source Code License, ISC). A viewport window is an
 * offscreen PlatformWindow: C4Viewport::BlitOutput renders into it as before,
 * the console UI shows the image in an ImGui window and sends the input here
 * as window messages in viewport client coordinates. Window position, size and
 * the scroll bars are handled by the UI (ConsoleUI.cpp). */
#include "ConsoleUI.h"
#include <PlatformWindow.h>

/* scroll bar codes (Win32) used by WM_HSCROLL / WM_VSCROLL */
#define SB_LINEUP        0
#define SB_LINELEFT      0
#define SB_LINEDOWN      1
#define SB_LINERIGHT     1
#define SB_PAGEUP        2
#define SB_PAGELEFT      2
#define SB_PAGEDOWN      3
#define SB_PAGERIGHT     3
#define SB_THUMBPOSITION 4
#define SB_THUMBTRACK    5

static const int ViewportScrollSpeed=10;

LRESULT APIENTRY ViewportWinProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
	{
	// port: the UI forgets the window (also if the viewport is already being deleted)
	if (uMsg==WM_DESTROY) PortConsoleUI::RemoveViewport(hwnd);

	// Determine viewport
	C4Viewport *cvp;
	if (!(cvp=Game.GraphicsSystem.GetViewport(hwnd)))
		return DefWindowProc(hwnd, uMsg, wParam, lParam);

	// Process message
	switch (uMsg)
		{
		//---------------------------------------------------------------------------------------------------------------------------
		case WM_KEYDOWN:
			// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
			if (Console.Keydown((WORD) wParam)) return 0;
			// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
			switch (wParam)
				{
				case VK_SCROLL:
					cvp->TogglePlayerLock();
					break;
				case VK_DELETE:
					Console.EditCursor.Delete();
					break;
				default:
					Game.KeyboardInput((WORD) wParam);
					break;
				}
			return 0;
		//------------------------------------------------------------------------------------------------------------
		case WM_SYSKEYDOWN:
			Game.KeyboardInput((WORD) wParam,TRUE);
			return FALSE;
		case WM_KEYUP: case WM_SYSKEYUP: /* port: hold-to-walk keys */
			Game.KeyboardRelease((WORD) wParam);
			return FALSE;
		//----------------------------------------------------------------------------------------------------------------------------------
		case WM_DESTROY:
			/* window position: kept by the UI (editor.ini) */
			break;
		//----------------------------------------------------------------------------------------------------------------------------------
		case WM_CLOSE:
			Game.GraphicsSystem.CloseViewport(hwnd);
			break;
		//----------------------------------------------------------------------------------------------------------------------------------
		case WM_DROPFILES:
			cvp->DropFiles((HANDLE) wParam);
			break;
		//----------------------------------------------------------------------------------------------------------------------------------
		case WM_USER_DROPDEF:
			Game.DropDef((C4ID) lParam,cvp->ViewX+LOWORD(wParam),cvp->ViewY+HIWORD(wParam));
			break;
		//----------------------------------------------------------------------------------------------------------------------------------
		case WM_SIZE:
			cvp->UpdateOutputSize();
			break;
		//----------------------------------------------------------------------------------------------------------------------------------
		case WM_PAINT:
			if (Game.Halt) Game.GraphicsSystem.Execute();
			break;
		//----------------------------------------------------------------------------------------------------------------------------------
		case WM_HSCROLL:
			switch (LOWORD(wParam))
				{
				case SB_THUMBTRACK: case SB_THUMBPOSITION: cvp->ViewX=HIWORD(wParam); break;
				case SB_LINELEFT: cvp->ViewX-=ViewportScrollSpeed; break;
				case SB_LINERIGHT: cvp->ViewX+=ViewportScrollSpeed; break;
				case SB_PAGELEFT: cvp->ViewX-=cvp->ViewWdt; break;
				case SB_PAGERIGHT: cvp->ViewX+=cvp->ViewWdt; break;
				}
			cvp->Execute();
			cvp->ScrollBarsByViewPosition();
			return 0;
		//----------------------------------------------------------------------------------------------------------------------------------
		case WM_VSCROLL:
			switch (LOWORD(wParam))
				{
				case SB_THUMBTRACK: case SB_THUMBPOSITION: cvp->ViewY=HIWORD(wParam); break;
				case SB_LINEUP: cvp->ViewY-=ViewportScrollSpeed; break;
				case SB_LINEDOWN: cvp->ViewY+=ViewportScrollSpeed; break;
				case SB_PAGEUP: cvp->ViewY-=cvp->ViewWdt; break;
				case SB_PAGEDOWN: cvp->ViewY+=cvp->ViewWdt; break;
				}
			cvp->Execute();
			cvp->ScrollBarsByViewPosition();
			return 0;
		//----------------------------------------------------------------------------------------------------------------------------------
		}

	// Viewport mouse control
	if (Game.MouseControl.IsViewport(cvp) && (Console.EditCursor.GetMode()==C4CNS_ModePlay))
		{
		switch (uMsg)
			{
			case WM_LBUTTONDOWN: Game.MouseControl.Move(C4MC_Button_LeftDown,LOWORD(lParam),HIWORD(lParam),(WORD) wParam); break;
			case WM_LBUTTONUP: Game.MouseControl.Move(C4MC_Button_LeftUp,LOWORD(lParam),HIWORD(lParam),(WORD) wParam); break;
			case WM_RBUTTONDOWN: Game.MouseControl.Move(C4MC_Button_RightDown,LOWORD(lParam),HIWORD(lParam),(WORD) wParam); break;
			case WM_RBUTTONUP: Game.MouseControl.Move(C4MC_Button_RightUp,LOWORD(lParam),HIWORD(lParam),(WORD) wParam); break;
			case WM_LBUTTONDBLCLK: Game.MouseControl.Move(C4MC_Button_LeftDouble,LOWORD(lParam),HIWORD(lParam),(WORD) wParam); break;
			case WM_RBUTTONDBLCLK: Game.MouseControl.Move(C4MC_Button_RightDouble,LOWORD(lParam),HIWORD(lParam),(WORD) wParam); break;
			/* the system cursor is hidden over the viewport by the UI (SetCursor(NULL) in the original) */
			case WM_MOUSEMOVE: Game.MouseControl.Move(C4MC_Button_None,LOWORD(lParam),HIWORD(lParam),(WORD) wParam); break;
			}
		}
	// Console edit cursor control
	else
		{
		switch (uMsg)
			{
			case WM_LBUTTONDOWN: Console.EditCursor.LeftButtonDown(wParam & MK_CONTROL); break;
			case WM_LBUTTONUP: Console.EditCursor.LeftButtonUp(); break;
			case WM_RBUTTONDOWN: Console.EditCursor.RightButtonDown(wParam & MK_CONTROL); break;
			case WM_RBUTTONUP: Console.EditCursor.RightButtonUp(); break;
			case WM_MOUSEMOVE: Console.EditCursor.Move(cvp->ViewX+LOWORD(lParam),cvp->ViewY+HIWORD(lParam),(WORD) wParam); break;
			}
		}

	return DefWindowProc(hwnd, uMsg, wParam, lParam);
	}

HWND C4Viewport::CreateViewportWindow(HWND hParent, HINSTANCE hInst, const char *szCaption)
	{
	/* initial client size of the original (400x250 window); the UI resizes it to its window */
	HWND hwnd = PortCreateOffscreenWindow(400,250);
	if (!hwnd) return NULL;
	PortSetWndProc(hwnd, ViewportWinProc);
	PortConsoleUI::AddViewport(hwnd, szCaption);
	return hwnd;
	}

BOOL C4Viewport::Init(HWND hParent, HINSTANCE hInst, int iPlayer)
	{
	// Set Player
	if (!ValidPlr(iPlayer)) iPlayer = NO_OWNER;
	Player=iPlayer;
	// Create window
	hWnd = CreateViewportWindow( hParent, hInst,
															 (Player==NO_OWNER) ?
															 LoadResStr(IDS_CNS_VIEWPORT) :
															 Game.Players.Get(Player)->Name );
	if (!hWnd) return FALSE;
	// Position and size: restored by the UI
	// Updates
	UpdateOutputSize();
	// Disable player lock on unowned viewports
	if (!ValidPlr(Player)) TogglePlayerLock();
	// Draw
	Execute();
	// Success
	return TRUE;
	}

/* hDrop: PortDropFile (the UI translates SDL_EVENT_DROP_FILE) */
BOOL C4Viewport::DropFiles(HANDLE hDrop)
	{
	if (!Console.Editing) { Console.Message(LoadResStr(IDS_CNS_NONETEDIT)); return FALSE; }
	const PortDropFile *pDrop = (const PortDropFile *) hDrop;
	if (!pDrop || !pDrop->szFilename) return FALSE;
	Game.DropFile(pDrop->szFilename,ViewX+pDrop->iX,ViewY+pDrop->iY);
	return TRUE;
	}

/* the UI draws scroll bars for unlocked viewports and reads/writes ViewX/ViewY */
BOOL C4Viewport::ViewPositionByScrollBars()
	{
	return !PlayerLock;
	}

BOOL C4Viewport::ScrollBarsByViewPosition()
	{
	return !PlayerLock;
	}

BOOL C4Viewport::UpdateOutputSize()
	{
	if (!hWnd) return FALSE;
	// Output size: client buffer of the offscreen window
	OutX=0; OutY=0;
	OutWdt=hWnd->WinBufWdt; OutHgt=hWnd->WinBufHgt;
	// Scroll bars
	ScrollBarsByViewPosition();
	// Reset menus
	ResetMenuPositions=TRUE;
	// Done
	return TRUE;
	}
