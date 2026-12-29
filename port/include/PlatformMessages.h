/* OpenPlanet Engine - Win32 message emulation on top of SDL3.
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * The original engine is driven by window procedures (FullScreenWinProc,
 * ViewportWinProc, ...). Instead of rewriting them, SDL events are translated
 * into the corresponding WM_* messages and dispatched to the registered
 * procedure of the target window. PostMessage is thread safe, like on Win32
 * (the network threads use it to hand data to the main thread). */
#pragma once
#include <Platform.h>

typedef uintptr_t UINT_PTR;

/* --- window messages (Win32 values) --- */
#define WM_DESTROY        0x0002
#define WM_SIZE           0x0005
#define WM_SETFOCUS       0x0007
#define WM_KILLFOCUS      0x0008
#define WM_PAINT          0x000F
#define WM_CLOSE          0x0010
#define WM_QUIT           0x0012
#define WM_ACTIVATEAPP    0x001C
#define WM_KEYDOWN        0x0100
#define WM_KEYUP          0x0101
#define WM_CHAR           0x0102
#define WM_SYSKEYDOWN     0x0104
#define WM_SYSKEYUP       0x0105
#define WM_TIMER          0x0113
#define WM_HSCROLL        0x0114
#define WM_VSCROLL        0x0115
#define WM_MOUSEMOVE      0x0200
#define WM_LBUTTONDOWN    0x0201
#define WM_LBUTTONUP      0x0202
#define WM_LBUTTONDBLCLK  0x0203
#define WM_RBUTTONDOWN    0x0204
#define WM_RBUTTONUP      0x0205
#define WM_RBUTTONDBLCLK  0x0206
#define WM_MOUSEWHEEL     0x020A
#define WM_DROPFILES      0x0233
#define WM_USER           0x0400
#define MM_MCINOTIFY      0x03B9
#define MCI_NOTIFY_SUCCESSFUL 0x0001

#define MK_LBUTTON 0x0001
#define MK_RBUTTON 0x0002
#define MK_SHIFT   0x0004
#define MK_CONTROL 0x0008
#define MK_MBUTTON 0x0010

typedef LRESULT (*WNDPROC)(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

/* Register the message handler of a window created by the port layer. */
void PortSetWndProc(HWND hWnd, WNDPROC pProc);
/* Window receiving keyboard/mouse input (the fullscreen carrier window). */
void PortSetInputWindow(HWND hWnd);

BOOL PostMessage(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
LRESULT SendMessage(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
LRESULT DefWindowProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
void PostQuitMessage(int iExitCode);
BOOL DestroyWindow(HWND hWnd);
int ShowCursor(BOOL fShow);
HWND SetFocus(HWND hWnd);

/* Processes at most one pending event/message.
 * Returns 0 if idle, 1 if a message was handled, 2 on quit (like the
 * original C4Application::HandleMessage). */
int PortHandleMessage();

/* Sees every SDL event PortHandleMessage takes from the queue before it is
   translated (touch controls); returning true drops the event. NULL removes it. */
union SDL_Event;
typedef bool (*PortEventFilterFn)(const SDL_Event &rEvent);
void PortSetEventFilter(PortEventFilterFn fn);
PortEventFilterFn PortGetEventFilter();

/* Start menu loop (main): true after SDL_EVENT_QUIT (window closed, Cmd+Q,
   SIGTERM) - the whole program ends instead of returning to the menu. */
bool PortSystemQuitRequested();
/* During WM_KEYDOWN of a real key: the letter printed on it (current keyboard layout, 'A'..'Z'), else 0.
   wParam names keys by position (German layout), which is wrong for questions like "(Y/N)". */
int PortKeyLetter();
/* During WM_KEYDOWN: true if it is an automatic repeat of a held key. */
bool PortKeyRepeat();
/* Before the next game in the same process: forget the quit request and
   messages still queued for the closed game window. */
void PortResetMessageLoop();

/* --- timers --- */
UINT_PTR SetTimer(HWND hWnd, UINT_PTR nIDEvent, UINT uElapse, void *pTimerFunc);
BOOL KillTimer(HWND hWnd, UINT_PTR nIDEvent);

/* multimedia timer: callback runs on a timer thread, like timeSetEvent */
typedef void (*LPTIMECALLBACK)(UINT uTimerID, UINT uMsg, DWORD dwUser, DWORD dw1, DWORD dw2);
#define TIMERR_NOERROR 0
#define TIME_PERIODIC 0x0001
UINT timeBeginPeriod(UINT uPeriod);
UINT timeEndPeriod(UINT uPeriod);
UINT timeSetEvent(UINT uDelay, UINT uResolution, LPTIMECALLBACK pProc, DWORD dwUser, UINT fuEvent);
UINT timeKillEvent(UINT uTimerID);
