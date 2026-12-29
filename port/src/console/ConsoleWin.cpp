/* OpenPlanet Engine - developer mode: port versions of the Win32 dialog parts
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * These are the member functions of C4Console, C4ToolsDlg, C4PropertyDlg and
 * C4EditCursor that the original sources implement with Win32 dialogs (they
 * are excluded there with #ifdef PORT_CONSOLE_WINDOWS). They keep the
 * original logic and hand the display part to PortConsoleUI (ConsoleUI.cpp).
 * Window handles of the tool/property/component dialogs are placeholders:
 * the original code only tests them (open or not) and destroys them. */
#include "ConsoleUI.h"
#include <PlatformWindow.h>

#include <SDL3/SDL.h>

/* placeholder "dialog windows": never registered, DestroyWindow ignores them */
static PlatformWindow ToolsDlgWindow, PropertyDlgWindow, ComponentWindow;
HWND PortComponentEditorHandle() { return &ComponentWindow; }

/* ====================================================================== C4Console === */

BOOL CALLBACK ConsoleDlgProc(HWND hDlg, UINT Msg, WPARAM wParam, LPARAM lParam);

/* Window procedure of the console window: the original ConsoleDlgProc, plus
   the end of the ImGui UI before the window goes */
static LRESULT ConsoleWndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
	{
	if (uMsg == WM_DESTROY) PortConsoleUI::Shutdown();
	if (uMsg == WM_COMMAND && (LOWORD(wParam) == IDM_FILE_OPEN || LOWORD(wParam) == IDM_FILE_OPENWPLRS)) PortConsoleUI::GameReplacing();
	LRESULT lResult = ConsoleDlgProc(hWnd, uMsg, wParam, lParam);
	if (uMsg == WM_DESTROY)
		{
		/* the console is gone: back to the state of a fresh C4Console (next round from the start menu) */
		Console.Active = FALSE;
		Console.hDialog = NULL;
		}
	return lResult;
	}

HWND C4Console::Init(HINSTANCE hInst)
	{
	// Active
	Active = TRUE;
	// Editing (disable if network)
	Editing = !Config.Network.Active;
	// Create console window (SDL window with the ImGui UI)
	if (!(hDialog = PortConsoleUI::CreateConsoleWindow())) { Active = FALSE; return NULL; }
	PortSetWndProc(hDialog, ConsoleWndProc);
	PortSetInputWindow(hDialog);
	// Set text
	SetCaption(LoadResStr(IDS_CNS_CONSOLE));
	// Enable controls
	UpdateHaltCtrls(TRUE);
	EnableControls(fGameOpen);
	ClearViewportMenu();
	// Show window and set focus
	SetFocus(hDialog);
	ShowCursor(TRUE);
	// Success
	return hDialog;
	}

BOOL C4Console::Out(const char *szText)
	{
	/* port: without console (fullscreen) the output goes to stderr for debugging */
	if (!Active) { if (szText) fprintf(stderr, "%s\n", szText); return FALSE; }
	if (!szText) return FALSE;
	PortConsoleUI::AddLog(szText);
	return TRUE;
	}

BOOL C4Console::UpdateStatusBars()
	{
	if (!Active) return FALSE;
	// Frame counter
	if (Game.FrameCounter!=FrameCounter)
		{
		FrameCounter=Game.FrameCounter;
		sprintf(OSTR,"Frame: %i",FrameCounter);
		PortConsoleUI::SetStatus(IDC_STATICFRAME,OSTR);
		}
	// Script counter
	if (Game.Script.Counter!=ScriptCounter)
		{
		ScriptCounter=Game.Script.Counter;
		sprintf(OSTR,"Script: %i",ScriptCounter);
		PortConsoleUI::SetStatus(IDC_STATICSCRIPT,OSTR);
		}
	// Time & FPS
	if ((Game.Time!=Time) || (Game.FPS!=FPS))
		{
		Time=Game.Time;
		FPS=Game.FPS;
		sprintf(OSTR,"%02d:%02d:%02d (%i FPS)",Time/3600,(Time%3600)/60,Time%60,FPS);
		PortConsoleUI::SetStatus(IDC_STATICTIME,OSTR);
		}
	// port: the status update runs with every Console.Execute - draw the UI here
	PortConsoleUI::Frame();
	return TRUE;
	}

BOOL C4Console::UpdateHaltCtrls(BOOL fHalt)
	{
	if (!Active) return FALSE;
	/* the tool bar shows Game.Halt directly */
	return TRUE;
	}

BOOL C4Console::SetCaption(const char *szCaption)
	{
	if (!Active) return FALSE;
	PortConsoleUI::SetCaption(szCaption);
	return TRUE;
	}

BOOL C4Console::Message(const char *szMessage, BOOL fQuery)
	{
	if (!Active) { if (szMessage) fprintf(stderr, "[Console] %s\n", szMessage); return FALSE; }
	return PortConsoleUI::ShowMessage(szMessage, fQuery != FALSE);
	}

void C4Console::EnableControls(BOOL fEnable)
	{
	if (!Active) return;
	/* the menus and buttons evaluate fGameOpen, Editing and the network state
	   when they are drawn (same conditions as the original) */
	}

BOOL C4Console::FileSelect(char *sFilename, int iSize, const char * szFilter, DWORD dwFlags, BOOL fSave)
	{
	return PortConsoleUI::FileSelect(sFilename, iSize, szFilter, dwFlags, fSave != FALSE);
	}

void C4Console::HelpAbout()
	{
	sprintf(OSTR,LoadResStr(IDS_CNS_ABOUT),C4XVer1,C4XVer2,C4XVer3);
	/* port: name the port */
	SAppend("\r\n\r\nOpenPlanet Engine 4.90 (SDL3, Dear ImGui)",OSTR);
	PortConsoleUI::ShowMessage(OSTR, false, true);
	}

/* The viewport, player and network menus are built from the game state when
   the menu bar is drawn (ConsoleUI.cpp), with the original item ids. */
BOOL C4Console::UpdateViewportMenu() { return Active; }
void C4Console::ClearViewportMenu() {}
BOOL C4Console::AddMenuItem(HMENU hMenu, DWORD dwID, const char *szString, BOOL fEnabled) { return Active; }
BOOL C4Console::UpdatePlayerMenu() { return Active; }
void C4Console::ClearPlayerMenu() {}
void C4Console::UpdateMenuText(HMENU hMenu) {}
void C4Console::UpdateNetMenu() {}
void C4Console::ClearNetMenu() {}

BOOL C4Console::UpdateModeCtrls(BOOL iMode)
	{
	if (!Active) return FALSE;
	/* the tool bar shows EditCursor.GetMode() directly */
	return TRUE;
	}

BOOL C4Console::UpdateCursorBar(const char *szCursor)
	{
	if (!Active) return FALSE;
	PortConsoleUI::SetStatus(IDC_STATICCURSOR,szCursor);
	return TRUE;
	}

void C4Console::UpdateInputCtrl()
	{
	if (!Active) return; /* port: the original filled the (hidden) combo box anyway */
	int cnt;
	std::vector<std::string> Fns;
	// Add scenario script functions (inserted at the top in the original, so in reverse order)
	C4ScriptFnRef *pRef;
	for (cnt=0; (pRef=Game.Script.GetFunctionRef(cnt)); cnt++)
		{
		SCopy(pRef->Name,OSTR); SAppend("()",OSTR);
		Fns.insert(Fns.begin(), OSTR);
		}
	if (Game.Script.GetFunctionRef(0)) Fns.push_back("----------");
	// Standard functions
	for (C4ScriptFnDef *pFn = C4ScriptFnMap; pFn->Identifier; pFn++)
		if (pFn->Public)
			{
			SCopy(pFn->Identifier,OSTR); SAppend("()",OSTR);
			Fns.push_back(OSTR);
			}
	PortConsoleUI::SetInputFunctions(IDD_CONSOLE, Fns);
	}

void PortConsoleGetInput(int idCtrl, char *szBuffer, int iMaxLen)
	{
	PortConsoleUI::TakeInput(idCtrl, szBuffer, iMaxLen);
	}

/* ===================================================================== C4ToolsDlg === */

BOOL C4ToolsDlg::Open()
	{
	// Create dialog window
	if (hDialog) return TRUE;
	hDialog = &ToolsDlgWindow;
	// Update contols
	UpdateLandscapeModeCtrls();
	UpdateToolCtrls();
	UpdateIFTControls();
	InitMaterialCtrls();
	EnableControls();
	return TRUE;
	}

/* ImGui draws the controls from the current values every frame */
void C4ToolsDlg::UpdateToolCtrls() {}
void C4ToolsDlg::InitMaterialCtrls() {}
void C4ToolsDlg::InitGradeCtrl() {}
void C4ToolsDlg::UpdateIFTControls() {}
void C4ToolsDlg::UpdateLandscapeModeCtrls() {}
void C4ToolsDlg::LoadBitmaps() {}
void C4ToolsDlg::EnableControls() { UpdatePreview(); }
void C4ToolsDlg::UpdatePreview() { if (hDialog) PortConsoleUI::ToolsChanged(); }
void C4ToolsDlg::PopMaterial() { if (hDialog) PortConsoleUI::PopCombo(IDC_COMBOMATERIAL); }
void C4ToolsDlg::PopTextures() { if (hDialog) PortConsoleUI::PopCombo(IDC_COMBOTEXTURE); }

/* ================================================================== C4PropertyDlg === */

BOOL C4PropertyDlg::Open()
	{
	if (hDialog) return TRUE;
	hDialog = &PropertyDlgWindow;
	return TRUE;
	}

void C4PropertyDlg::UpdateInputCtrl(C4Object *pObj)
	{
	int cnt;
	std::vector<std::string> Fns, ObjFns;
	// Add object script functions
	C4ScriptFnRef *pRef;
	// Object script available
	if (pObj && pObj->Def)
		// Scan all functions
		for (cnt=0; (pRef=pObj->Def->Script.GetFunctionRef(cnt)); cnt++)
			// Public functions only
			if (pRef->Access==C4SCR_Access_Public) /* port: the original assigned (=) here and made every function public */
				{
				SCopy(pRef->Name,OSTR); SAppend("()",OSTR);
				ObjFns.insert(ObjFns.begin(), OSTR);
				}
	Fns = ObjFns;
	if (!ObjFns.empty()) Fns.push_back("----------");
	// Standard functions
	for (C4ScriptFnDef *pFn = C4ScriptFnMap; pFn->Identifier; pFn++)
		if (pFn->Public)
			{
			SCopy(pFn->Identifier,OSTR); SAppend("()",OSTR);
			Fns.push_back(OSTR);
			}
	PortConsoleUI::SetInputFunctions(IDD_PROPERTIES, Fns);
	}

void PortPropertyDlgSetText(const char *szText)
	{
	PortConsoleUI::SetPropertyText(szText);
	}

/* =================================================================== C4EditCursor === */

BOOL C4EditCursor::DoContextMenu()
	{
	/* the popup is drawn by the UI (at the mouse position); the chosen command
	   runs Delete / Duplicate / GrabContents / OpenPropTools like the original */
	PortConsoleUI::OpenContextMenu();
	return TRUE;
	}

/* ================================================================ C4ComponentHost === */

void PortConsoleEditComponent(C4ComponentHost *pHost)
	{
	PortConsoleUI::EditComponent(pHost);
	}
