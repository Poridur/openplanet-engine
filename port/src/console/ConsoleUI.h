/* OpenPlanet Engine - developer mode UI (SDL3 + Dear ImGui)
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * Concept: the console is one SDL window drawn with Dear ImGui. It contains
 * the menu bar, the tool bar (play/pause, edit modes), the status bar and
 * movable windows: console log with script input, one window per viewport,
 * the landscape tools, the object properties, the definition list and the
 * component (script/title/info) editor.
 *
 * Viewports are offscreen PlatformWindows (PortCreateOffscreenWindow): the
 * engine draws and blits them exactly as before (C4Viewport::Execute ->
 * BlitSurface2Window), the UI shows their client image as a texture and
 * forwards mouse/keyboard to ViewportWinProc as WM_* messages in viewport
 * coordinates. Engine actions triggered by the UI (menu commands, tool
 * changes, mouse input) are queued and run outside the ImGui frame, menu
 * commands as WM_COMMAND to the original ConsoleDlgProc.
 *
 * PortConsoleUI is a friend of the console classes (C4Console, C4ToolsDlg,
 * C4PropertyDlg, C4EditCursor, C4ComponentHost, C4Viewport,
 * C4GraphicsSystem). */
#pragma once

#include <C4Include.h>
#include <PortConsole.h>

#include <functional>
#include <string>
#include <vector>

/* cp1252 (engine) <-> UTF-8 (ImGui, SDL) */
std::string PortCp1252ToUtf8(const char *szText);
std::string PortUtf8ToCp1252(const char *szText);

class PortConsoleUI
	{
	public:
		/* console window (C4Console::Init) and its end (WM_DESTROY) */
		static HWND CreateConsoleWindow();
		static void Shutdown();
		static bool Running();
		/* draws a frame if due (called from C4Console::UpdateStatusBars, i.e. every Execute) */
		static void Frame();
		/* run fn outside the ImGui frame (next Frame call) */
		static void Defer(std::function<void()> fn);
		/* a menu command replaces the open scenario (Open, Open with players): the next frame
		   opens a viewport for the new game, as for the first start */
		static void GameReplacing();

		/* console state */
		static void AddLog(const char *szText);
		static void SetStatus(int idCtrl, const char *szText);
		static void SetCaption(const char *szText);
		static void SetInputFunctions(int idDlg, const std::vector<std::string> &rFunctions);
		static void TakeInput(int idCtrl, char *szBuffer, int iMaxLen);
		static void SetPropertyText(const char *szText);
		static void ToolsChanged();
		static void PopCombo(int idCtrl);
		static void OpenContextMenu();
		static void EditComponent(C4ComponentHost *pHost);
		static void CloseComponentEditor();

		/* viewports (offscreen windows) */
		static void AddViewport(HWND hWnd, const char *szCaption);
		static void RemoveViewport(HWND hWnd);

		/* modal helpers (synchronous like the Win32 originals) */
		static bool FileSelect(char *sFilename, int iSize, const char *szFilter, DWORD dwFlags, bool fSave);
		static bool ShowMessage(const char *szMessage, bool fQuery, bool fInfo = false);

	private:
		static bool EventFilter(const SDL_Event &rEvent);
		static void DrawUI();
		static void DrawMenuBar();
		static void DrawToolBar(float fTop, float &rHeight);
		static void DrawStatusBar();
		static void DrawLogWindow();
		static void DrawViewports();
		static void DrawViewport(C4Viewport *pViewport, int iIndex);
		static void DrawToolsWindow();
		static void DrawPropertyWindow();
		static void DrawDefinitionsWindow();
		static void DrawComponentEditor();
		static void DrawContextMenu();
		static void UpdateViewportTextures();
		static void UpdateToolPreview();
		static void SaveShot(const char *szName);
		static void ViewportMouse(C4Viewport *pViewport, float fImgX, float fImgY, float fZoom, bool fHovered, bool fActive);
	};
