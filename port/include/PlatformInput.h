/* OpenPlanet Engine - input layer (keyboard, mouse, gamepad, touch)
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * Contract between the SDL3 event loop (app layer) and the original engine:
 *
 *  - The engine keeps storing Win32 virtual-key codes (VK_*) in its config
 *    (C4Config Keyboard[set][key]). PortScancodeToVK() maps SDL *scancodes*
 *    (physical key positions) to the VK code the key has on a German QWERTZ
 *    keyboard, because the original defaults (Q W E / A S D / Y X C, OEM keys
 *    186..226) were chosen for that layout. Positions stay identical on any
 *    host layout.
 *  - SDL events are fed to PortInputProcessEvent(); the result is a queue of
 *    Win32-shaped messages (PortInputMsg) that the app layer dispatches to
 *    the original FullScreenWinProc/ViewportWinProc code.
 *  - Touch input is turned into the same mouse messages (see PortTouch*).
 *
 * This header does not include SDL; SDL types are forward declared. */
#pragma once

#include <stdint.h>

#include <Platform.h>

union SDL_Event;
struct SDL_KeyboardEvent;

/* --- Win32 virtual-key codes used by the engine/config --- */
#ifndef VK_RETURN
#define VK_LBUTTON 0x01
#define VK_RBUTTON 0x02
#define VK_MBUTTON 0x04
#define VK_BACK 0x08
#define VK_TAB 0x09
#define VK_RETURN 0x0D
#define VK_SHIFT 0x10
#define VK_CONTROL 0x11
#define VK_MENU 0x12
#define VK_PAUSE 0x13
#define VK_CAPITAL 0x14
#define VK_ESCAPE 0x1B
#define VK_SPACE 0x20
#define VK_PRIOR 0x21
#define VK_NEXT 0x22
#define VK_END 0x23
#define VK_HOME 0x24
#define VK_LEFT 0x25
#define VK_UP 0x26
#define VK_RIGHT 0x27
#define VK_DOWN 0x28
#define VK_SNAPSHOT 0x2C
#define VK_INSERT 0x2D
#define VK_DELETE 0x2E
#define VK_LWIN 0x5B
#define VK_RWIN 0x5C
#define VK_APPS 0x5D
#define VK_NUMPAD0 0x60
#define VK_NUMPAD1 0x61
#define VK_NUMPAD2 0x62
#define VK_NUMPAD3 0x63
#define VK_NUMPAD4 0x64
#define VK_NUMPAD5 0x65
#define VK_NUMPAD6 0x66
#define VK_NUMPAD7 0x67
#define VK_NUMPAD8 0x68
#define VK_NUMPAD9 0x69
#define VK_MULTIPLY 0x6A
#define VK_ADD 0x6B
#define VK_SEPARATOR 0x6C
#define VK_SUBTRACT 0x6D
#define VK_DECIMAL 0x6E
#define VK_DIVIDE 0x6F
#define VK_F1 0x70
#define VK_F2 0x71
#define VK_F3 0x72
#define VK_F4 0x73
#define VK_F5 0x74
#define VK_F6 0x75
#define VK_F7 0x76
#define VK_F8 0x77
#define VK_F9 0x78
#define VK_F10 0x79
#define VK_F11 0x7A
#define VK_F12 0x7B
#define VK_NUMLOCK 0x90
#define VK_SCROLL 0x91
#define VK_LSHIFT 0xA0
#define VK_RSHIFT 0xA1
#define VK_LCONTROL 0xA2
#define VK_RCONTROL 0xA3
#define VK_LMENU 0xA4
#define VK_RMENU 0xA5
#define VK_OEM_1 0xBA      /* German: U-umlaut */
#define VK_OEM_PLUS 0xBB   /* + */
#define VK_OEM_COMMA 0xBC
#define VK_OEM_MINUS 0xBD
#define VK_OEM_PERIOD 0xBE
#define VK_OEM_2 0xBF      /* German: # */
#define VK_OEM_3 0xC0      /* German: O-umlaut */
#define VK_OEM_4 0xDB      /* German: sharp s */
#define VK_OEM_5 0xDC      /* German: ^ */
#define VK_OEM_6 0xDD      /* German: acute accent */
#define VK_OEM_7 0xDE      /* German: A-umlaut */
#define VK_OEM_102 0xE2    /* German: < > | (left of Y) */
#endif

/* --- mouse key flags in wParam of mouse messages --- */
#ifndef MK_LBUTTON
#define MK_LBUTTON 0x0001
#define MK_RBUTTON 0x0002
#define MK_SHIFT   0x0004
#define MK_CONTROL 0x0008
#define MK_MBUTTON 0x0010
#endif

/* ===================================================================== */
/* Keyboard                                                               */
/* ===================================================================== */

/* Layout independent: SDL scancode -> VK as on a German keyboard.
 * Modifier keys map to the generic VK_SHIFT/VK_CONTROL/VK_MENU (as in
 * WM_KEYDOWN). Returns 0 for unmapped keys. */
WORD PortScancodeToVK(int iSdlScancode);
WORD PortKeyToVK(const SDL_KeyboardEvent &rEvent); /* 0 = ignore */
/* Reverse lookup (first scancode that maps to the VK), 0 if none. */
int PortVKToScancode(WORD vk);
char PortVKLabel(WORD vk); /* letter or sign printed on that key in the current keyboard layout (cp1252), 0 = none */

/* Win32 replacements. Return value < 0 (bit 15 set) while the key is down.
 * VK_SHIFT/VK_CONTROL/VK_MENU test both sides. */
int16_t GetKeyState(int vk);
int16_t GetAsyncKeyState(int vk);

/* UTF-8 text (SDL_EVENT_TEXT_INPUT) to Windows-1252 as WM_CHAR delivers;
 * returns number of bytes written (unmappable code points are skipped). */
int PortUtf8ToCp1252(const char *szUtf8, char *pOut, int iMax);

/* ===================================================================== */
/* Message queue: SDL events -> Win32 shaped messages                     */
/* ===================================================================== */

/* Values equal the Win32 WM_* numbers, so the app layer may cast to UINT. */
enum PortMsgType
	{
	PIM_KEYDOWN = 0x0100,      /* wParam VK, lParam repeat|scancode<<16|prev<<30 */
	PIM_KEYUP = 0x0101,
	PIM_CHAR = 0x0102,         /* wParam Windows-1252 char */
	PIM_SYSKEYDOWN = 0x0104,   /* key pressed while Alt is held */
	PIM_SYSKEYUP = 0x0105,
	PIM_MOUSEMOVE = 0x0200,    /* wParam MK_* flags, lParam MAKELONG(x,y) game coords */
	PIM_LBUTTONDOWN = 0x0201,
	PIM_LBUTTONUP = 0x0202,
	PIM_LBUTTONDBLCLK = 0x0203,
	PIM_RBUTTONDOWN = 0x0204,
	PIM_RBUTTONUP = 0x0205,
	PIM_RBUTTONDBLCLK = 0x0206,
	PIM_MBUTTONDOWN = 0x0207,
	PIM_MBUTTONUP = 0x0208,
	PIM_MOUSEWHEEL = 0x020A    /* wParam HIWORD = delta (120 per notch), lParam as MOUSEMOVE */
	};

struct PortInputMsg
	{
	uint32_t msg;        /* PortMsgType */
	WPARAM wParam;
	LPARAM lParam;
	uint32_t windowID;   /* SDL_WindowID the event belongs to (0 = none/unknown) */
	};

/* One-time setup: disables SDL's own touch->mouse synthesis (we do gestures),
 * enables the gamepad subsystem and opens already connected pads. Optional:
 * PortInputProcessEvent works without it (used by the unit test). */
void PortInputInit();
void PortInputShutdown();
/* Clears queue, key state, gesture state (not the hooks). */
void PortInputReset();

/* Window pixel -> game coordinates. App layer wraps PortWindowToGame() here.
 * Default (nullptr): rounds to int, identity. */
typedef bool (*PortCoordFn)(uint32_t windowID, float wx, float wy, int *pGameX, int *pGameY);
void PortInputSetCoordConverter(PortCoordFn fn);

/* Feed every SDL event of the main loop here. Handles SDL_EVENT_KEY_*,
 * TEXT_INPUT, MOUSE_*, FINGER_*, GAMEPAD_ADDED/REMOVED. Updates the
 * DInputX globals (MouseX/MouseY/MouseB0..2) as a side effect. */
void PortInputProcessEvent(const SDL_Event *pEvent);
/* Call it for EVERY SDL event before the app layer translates it. The queue
 * (PortInputPollMessage) is optional: the app layer may translate keyboard and
 * mouse itself (PortKeyToVK + own WM_* mapping) and ignore the queue. */

/* Call once per frame (nowMs = SDL_GetTicks()): fires long-press timers. */
void PortInputUpdate(uint64_t nowMs);

/* Pop the next message; false if the queue is empty. */
bool PortInputPollMessage(PortInputMsg *pMsg);

/* ===================================================================== */
/* Gamepad (DirectInput/joyGetPos replacement, see StdJoystick.h)         */
/* ===================================================================== */

/* Raw joyGetPos shaped state: X/Y 0..65535 (centre 32768), buttons bit0=A,
 * bit1=B, bit2=X, bit3=Y, bit4=LB, bit5=RB, bit6=Back, bit7=Start,
 * bit8=left stick, bit9=right stick. D-pad overrides the stick. */
bool PortGamepadGetState(int id, DWORD *pX, DWORD *pY, DWORD *pButtons);
int PortGamepadCount();
/* Inject a virtual pad (virtual on-screen pad, tests). While connected it is
 * pad 0 and takes precedence over physical pads. */
void PortGamepadInject(bool fConnected, DWORD x, DWORD y, DWORD buttons);

/* ===================================================================== */
/* Touch: gesture recogniser (events -> mouse messages)                   */
/* ===================================================================== */
/* - tap                 -> LBUTTONDOWN+UP (second tap within 400 ms/32 px: DBLCLK+UP)
 * - hold >= 500 ms      -> RBUTTONDOWN (UP on release)
 * - one finger drag     -> left button drag
 * - two finger drag     -> view scroll via PortTouchSetScrollHook
 * Thresholds below are public so the test and the UI can use them. */
#define PORT_TOUCH_LONGPRESS_MS 500
#define PORT_TOUCH_DOUBLETAP_MS 400
#define PORT_TOUCH_DOUBLETAP_PX 32
#define PORT_TOUCH_SLOP_PX      16

/* dx/dy: movement of the two-finger centre in game pixels since the last call
 * (drag the world with the fingers: view -= delta). */
typedef void (*PortScrollFn)(int dx, int dy, void *pUser);
/* Output mode of the gesture recogniser. true (default): synthetic SDL mouse
 * events are pushed with SDL_PushEvent (which = SDL_TOUCH_MOUSEID, window pixel
 * coordinates, clicks==2 for the double tap); the app layer translates them to
 * WM_LBUTTONDOWN/UP/DBLCLK, WM_RBUTTON*, WM_MOUSEMOVE exactly like real mouse
 * events (it must NOT drop events with which==SDL_TOUCH_MOUSEID).
 * false: messages go to the PortInputPollMessage queue instead. */
void PortTouchSetOutput(bool fPushSdlMouseEvents);
void PortTouchSetScrollHook(PortScrollFn fn, void *pUser);
/* Window size for normalised finger coordinates when the SDL window can not
 * be queried (default 1280x720; refreshed from the event's window if found). */
void PortTouchSetSurfaceSize(int w, int h);
bool PortTouchActive(); /* a finger is down */
/* false for trackpads (indirect touch devices): their fingers are ignored, the
   system sends real mouse events for them. Unknown ids (scripts) count as direct. */
bool PortTouchIsDirect(uint64_t idTouch);

/* ===================================================================== */
/* Virtual controller buttons -> player commands                          */
/* ===================================================================== */

enum PortVButton
	{
	PVB_CursorLeft = 0, PVB_CursorToggle, PVB_CursorRight,
	PVB_Throw, PVB_Up, PVB_Dig,
	PVB_Left, PVB_Down, PVB_Right,
	PVB_Menu, PVB_Special, PVB_Special2,
	PVB_Count
	};

/* Returns the engine control index (CON_* from C4Constants.h; same order as
 * Config.Keyboard[set][...]), -1 for invalid. Control2Com() then yields the COM_*. */
int PortVButtonToControl(PortVButton b);

/* Engine side (engine/src/C4GamePadCon.cpp): triggers the command for the
 * local player; iPlayer < 0 = first local player. Same path as keyboard
 * input: Game.LocalPlayerControl(plr, Control2Com(CON_*)). Edge triggered
 * (one call per press), like the keyboard/gamepad paths. */
bool PortVirtualButtonPress(PortVButton b, int iPlayer = -1);
