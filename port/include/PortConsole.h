/* OpenPlanet Engine - developer mode (console/editor) on SDL3 + Dear ImGui
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * The original developer mode (C4Console, C4ToolsDlg, C4PropertyDlg,
 * C4EditCursor, viewport windows) is built from the original sources; only
 * their Win32 dialog parts are replaced (#ifdef PORT_CONSOLE_WINDOWS in the
 * engine files, port versions in port/src/console). This header holds what
 * the engine files need from the port side. */
#pragma once

#include <Platform.h>
#include <PlatformMessages.h>

/* Win32 dialog messages and button ids used by the original console code */
#ifndef WM_INITDIALOG
#define WM_INITDIALOG 0x0110
#endif
#ifndef WM_COMMAND
#define WM_COMMAND    0x0111
#endif
#ifndef IDOK
#define IDOK     1
#endif
#ifndef IDCANCEL
#define IDCANCEL 2
#endif

/* GetOpenFileName flags (C4Console::FileSelect, SDL file dialogs) */
#define OFN_OVERWRITEPROMPT  0x00000002
#define OFN_HIDEREADONLY     0x00000004
#define OFN_ALLOWMULTISELECT 0x00000200
#define OFN_FILEMUSTEXIST    0x00001000
#define OFN_EXPLORER         0x00080000

class C4ComponentHost;

/* WM_DROPFILES of a viewport: wParam points to this (one file at a viewport position) */
struct PortDropFile { const char *szFilename; int iX, iY; };

/* Text of an input line (IDC_COMBOINPUT of the console window), cp1252 */
void PortConsoleGetInput(int idCtrl, char *szBuffer, int iMaxLen);
/* Text of the property window (C4PropertyDlg::Update), cp1252 */
void PortPropertyDlgSetText(const char *szText);
/* Opens the text editor for a scenario component (Script, Title, Info) */
void PortConsoleEditComponent(C4ComponentHost *pHost);
