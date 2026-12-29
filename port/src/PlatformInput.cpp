/* OpenPlanet Engine - input layer (keyboard, mouse, gamepad, touch)
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * See port/include/PlatformInput.h for the contract. */

#include <Platform.h>
#include <PlatformInput.h>
#include <SDL3/SDL.h>

#include <deque>
#include <vector>
#include <math.h>

/* DInputX.cpp globals (fullscreen mouse) */
extern int MouseX, MouseY, MouseB0, MouseB1, MouseB2;
void ClipMouse2Range();

/* ===================================================================== */
/* Keys                                                                   */
/* ===================================================================== */

/* Scancode -> German-layout VK. Letters Y/Z are swapped: the engine default
 * "Y X C" row is the bottom-left row of a QWERTZ keyboard. */
WORD PortScancodeToVK(int sc)
	{
	if (sc >= SDL_SCANCODE_A && sc <= SDL_SCANCODE_Z)
		{
		if (sc == SDL_SCANCODE_Z) return 'Y';
		if (sc == SDL_SCANCODE_Y) return 'Z';
		return (WORD)('A' + (sc - SDL_SCANCODE_A));
		}
	if (sc >= SDL_SCANCODE_1 && sc <= SDL_SCANCODE_9) return (WORD)('1' + (sc - SDL_SCANCODE_1));
	if (sc == SDL_SCANCODE_0) return '0';
	if (sc >= SDL_SCANCODE_F1 && sc <= SDL_SCANCODE_F12) return (WORD)(VK_F1 + (sc - SDL_SCANCODE_F1));
	if (sc >= SDL_SCANCODE_KP_1 && sc <= SDL_SCANCODE_KP_9) return (WORD)(VK_NUMPAD1 + (sc - SDL_SCANCODE_KP_1));
	switch (sc)
		{
		case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: return VK_RETURN;
		case SDL_SCANCODE_ESCAPE: return VK_ESCAPE;
		case SDL_SCANCODE_BACKSPACE: return VK_BACK;
		case SDL_SCANCODE_TAB: return VK_TAB;
		case SDL_SCANCODE_SPACE: return VK_SPACE;
		case SDL_SCANCODE_MINUS: return VK_OEM_4;          /* sharp s */
		case SDL_SCANCODE_EQUALS: return VK_OEM_6;         /* acute */
		case SDL_SCANCODE_LEFTBRACKET: return VK_OEM_1;    /* U-umlaut */
		case SDL_SCANCODE_RIGHTBRACKET: return VK_OEM_PLUS;
		case SDL_SCANCODE_BACKSLASH: case SDL_SCANCODE_NONUSHASH: return VK_OEM_2; /* # */
		case SDL_SCANCODE_SEMICOLON: return VK_OEM_3;      /* O-umlaut */
		case SDL_SCANCODE_APOSTROPHE: return VK_OEM_7;     /* A-umlaut */
		case SDL_SCANCODE_GRAVE: return VK_OEM_5;          /* ^ */
		case SDL_SCANCODE_COMMA: return VK_OEM_COMMA;
		case SDL_SCANCODE_PERIOD: return VK_OEM_PERIOD;
		case SDL_SCANCODE_SLASH: return VK_OEM_MINUS;      /* '-' sits here on QWERTZ */
		case SDL_SCANCODE_NONUSBACKSLASH: return VK_OEM_102;
		case SDL_SCANCODE_CAPSLOCK: return VK_CAPITAL;
		case SDL_SCANCODE_PRINTSCREEN: return VK_SNAPSHOT;
		case SDL_SCANCODE_SCROLLLOCK: return VK_SCROLL;
		case SDL_SCANCODE_PAUSE: return VK_PAUSE;
		case SDL_SCANCODE_INSERT: return VK_INSERT;
		case SDL_SCANCODE_HOME: return VK_HOME;
		case SDL_SCANCODE_PAGEUP: return VK_PRIOR;
		case SDL_SCANCODE_DELETE: return VK_DELETE;
		case SDL_SCANCODE_END: return VK_END;
		case SDL_SCANCODE_PAGEDOWN: return VK_NEXT;
		case SDL_SCANCODE_RIGHT: return VK_RIGHT;
		case SDL_SCANCODE_LEFT: return VK_LEFT;
		case SDL_SCANCODE_DOWN: return VK_DOWN;
		case SDL_SCANCODE_UP: return VK_UP;
		case SDL_SCANCODE_NUMLOCKCLEAR: return VK_NUMLOCK;
		case SDL_SCANCODE_KP_DIVIDE: return VK_DIVIDE;
		case SDL_SCANCODE_KP_MULTIPLY: return VK_MULTIPLY;
		case SDL_SCANCODE_KP_MINUS: return VK_SUBTRACT;
		case SDL_SCANCODE_KP_PLUS: return VK_ADD;
		case SDL_SCANCODE_KP_0: return VK_NUMPAD0;
		case SDL_SCANCODE_KP_PERIOD: return VK_DECIMAL;
		case SDL_SCANCODE_LSHIFT: case SDL_SCANCODE_RSHIFT: return VK_SHIFT;
		case SDL_SCANCODE_LCTRL: case SDL_SCANCODE_RCTRL: return VK_CONTROL;
		case SDL_SCANCODE_LALT: case SDL_SCANCODE_RALT: return VK_MENU;
		case SDL_SCANCODE_LGUI: return VK_LWIN;
		case SDL_SCANCODE_RGUI: return VK_RWIN;
		case SDL_SCANCODE_APPLICATION: return VK_APPS;
		}
	return 0;
	}

WORD PortKeyToVK(const SDL_KeyboardEvent &ev)
	{
	return PortScancodeToVK((int)ev.scancode);
	}

int PortVKToScancode(WORD vk)
	{
	for (int sc = 1; sc < SDL_SCANCODE_COUNT; sc++)
		if (PortScancodeToVK(sc) == vk) return sc;
	return 0;
	}

char PortVKLabel(WORD vk)
	{
	int sc = PortVKToScancode(vk);
	if (!sc) return 0;
	SDL_Keycode key = SDL_GetKeyFromScancode((SDL_Scancode) sc, SDL_KMOD_NONE, false);
	if (key <= 0x20 || key == 0x7f || key >= 0x100 || (key > 0x7f && key < 0xa1)) return 0;
	if ((key >= 'a' && key <= 'z') || (key >= 0xe0 && key <= 0xfe && key != 0xf7)) key -= 0x20;
	return (char) key;
	}

/* Specific left/right VK (for GetKeyState bookkeeping only). */
static WORD SpecificVK(int sc)
	{
	switch (sc)
		{
		case SDL_SCANCODE_LSHIFT: return VK_LSHIFT;
		case SDL_SCANCODE_RSHIFT: return VK_RSHIFT;
		case SDL_SCANCODE_LCTRL: return VK_LCONTROL;
		case SDL_SCANCODE_RCTRL: return VK_RCONTROL;
		case SDL_SCANCODE_LALT: return VK_LMENU;
		case SDL_SCANCODE_RALT: return VK_RMENU;
		}
	return PortScancodeToVK(sc);
	}

static bool g_keyDown[256];

int16_t GetKeyState(int vk)
	{
	if (vk < 0 || vk > 255) return 0;
	bool down;
	switch (vk)
		{
		case VK_SHIFT: down = g_keyDown[VK_LSHIFT] || g_keyDown[VK_RSHIFT]; break;
		case VK_CONTROL: down = g_keyDown[VK_LCONTROL] || g_keyDown[VK_RCONTROL]; break;
		case VK_MENU: down = g_keyDown[VK_LMENU] || g_keyDown[VK_RMENU]; break;
		case VK_LBUTTON: down = MouseB0 != 0; break;
		case VK_RBUTTON: down = MouseB1 != 0; break;
		case VK_MBUTTON: down = MouseB2 != 0; break;
		default: down = g_keyDown[vk]; break;
		}
	return down ? (int16_t)-32768 : (int16_t)0;
	}

int16_t GetAsyncKeyState(int vk) { return GetKeyState(vk); }

int PortUtf8ToCp1252(const char *s, char *out, int iMax)
	{
	static const struct { unsigned cp; unsigned char c; } high[] =
		{ {0x20AC,0x80},{0x201A,0x82},{0x0192,0x83},{0x201E,0x84},{0x2026,0x85},{0x2020,0x86},{0x2021,0x87},
		  {0x02C6,0x88},{0x2030,0x89},{0x0160,0x8A},{0x2039,0x8B},{0x0152,0x8C},{0x017D,0x8E},{0x2018,0x91},
		  {0x2019,0x92},{0x201C,0x93},{0x201D,0x94},{0x2022,0x95},{0x2013,0x96},{0x2014,0x97},{0x02DC,0x98},
		  {0x2122,0x99},{0x0161,0x9A},{0x203A,0x9B},{0x0153,0x9C},{0x017E,0x9E},{0x0178,0x9F} };
	int n = 0;
	const unsigned char *p = (const unsigned char *)s;
	while (*p && n < iMax)
		{
		unsigned cp; int len;
		if (*p < 0x80) { cp = *p; len = 1; }
		else if ((*p & 0xE0) == 0xC0) { cp = *p & 0x1F; len = 2; }
		else if ((*p & 0xF0) == 0xE0) { cp = *p & 0x0F; len = 3; }
		else if ((*p & 0xF8) == 0xF0) { cp = *p & 0x07; len = 4; }
		else { p++; continue; }
		int i = 1;
		for (; i < len && (p[i] & 0xC0) == 0x80; i++) cp = (cp << 6) | (p[i] & 0x3F);
		if (i < len) { p += i; continue; } /* truncated sequence */
		p += len;
		int c = -1;
		if (cp < 0x80 || (cp >= 0xA0 && cp <= 0xFF)) c = (int)cp;
		else for (size_t k = 0; k < sizeof(high) / sizeof(high[0]); k++) if (high[k].cp == cp) c = high[k].c;
		if (c >= 0) out[n++] = (char)c;
		}
	return n;
	}

/* ===================================================================== */
/* Queue / mouse                                                          */
/* ===================================================================== */

static std::deque<PortInputMsg> g_queue;
static PortCoordFn g_coordFn = NULL;
static uint32_t g_mouseButtons = 0; /* MK_LBUTTON|MK_RBUTTON|MK_MBUTTON currently down */

static void Push(uint32_t msg, WPARAM w, LPARAM l, uint32_t wid)
	{
	if (g_queue.size() > 4096) g_queue.pop_front();
	PortInputMsg m; m.msg = msg; m.wParam = w; m.lParam = l; m.windowID = wid;
	g_queue.push_back(m);
	}

static LPARAM PackXY(int x, int y)
	{
	if (x < 0) x = 0; if (y < 0) y = 0;
	return (LPARAM)((uint32_t)(x & 0xFFFF) | ((uint32_t)(y & 0xFFFF) << 16));
	}

static void ToGame(uint32_t wid, float wx, float wy, int &gx, int &gy)
	{
	if (g_coordFn && g_coordFn(wid, wx, wy, &gx, &gy)) return;
	gx = (int)floorf(wx + 0.5f); gy = (int)floorf(wy + 0.5f);
	}

static WPARAM ModFlags()
	{
	WPARAM f = g_mouseButtons;
	if (GetKeyState(VK_SHIFT) < 0) f |= MK_SHIFT;
	if (GetKeyState(VK_CONTROL) < 0) f |= MK_CONTROL;
	return f;
	}

/* Central mouse message emitter: also feeds the DInputX globals. */
static void EmitMouse(uint32_t msg, int gx, int gy, uint32_t wid)
	{
	MouseX = gx; MouseY = gy; ClipMouse2Range();
	switch (msg)
		{
		case PIM_LBUTTONDOWN: case PIM_LBUTTONDBLCLK: g_mouseButtons |= MK_LBUTTON; MouseB0 = 0x80; break;
		case PIM_LBUTTONUP: g_mouseButtons &= ~(uint32_t)MK_LBUTTON; MouseB0 = 0; break;
		case PIM_RBUTTONDOWN: case PIM_RBUTTONDBLCLK: g_mouseButtons |= MK_RBUTTON; MouseB1 = 0x80; break;
		case PIM_RBUTTONUP: g_mouseButtons &= ~(uint32_t)MK_RBUTTON; MouseB1 = 0; break;
		case PIM_MBUTTONDOWN: g_mouseButtons |= MK_MBUTTON; MouseB2 = 0x80; break;
		case PIM_MBUTTONUP: g_mouseButtons &= ~(uint32_t)MK_MBUTTON; MouseB2 = 0; break;
		}
	Push(msg, ModFlags(), PackXY(gx, gy), wid);
	}

/* ===================================================================== */
/* Touch gestures                                                         */
/* ===================================================================== */

namespace
{
enum TState { T_Idle, T_Pending, T_Drag, T_LongPress, T_Scroll, T_Ignore };
struct Finger { SDL_FingerID id; float x, y; bool used; };

TState g_ts = T_Idle;
Finger g_f[2];
int g_fingers = 0;           /* fingers currently down (also beyond the 2 tracked) */
float g_startX, g_startY;    /* window px of first contact */
uint64_t g_startMs;
uint32_t g_touchWid = 0;
int g_surfW = 1280, g_surfH = 720;
uint64_t g_lastTapMs = 0; int g_lastTapX = 0, g_lastTapY = 0; bool g_haveTap = false;
float g_scrollCX, g_scrollCY; /* last centroid in window px */
PortScrollFn g_scrollFn = NULL; void *g_scrollUser = NULL;

void FingerPx(const SDL_TouchFingerEvent &f, float &x, float &y)
	{
	int w = g_surfW, h = g_surfH;
	if (f.windowID)
		{
		SDL_Window *win = SDL_GetWindowFromID(f.windowID);
		if (win) SDL_GetWindowSize(win, &w, &h);
		}
	if (w > 0 && h > 0) { g_surfW = w; g_surfH = h; }
	x = f.x * (float)g_surfW; y = f.y * (float)g_surfH;
	}

float Dist(float ax, float ay, float bx, float by) { return sqrtf((ax - bx) * (ax - bx) + (ay - by) * (ay - by)); }

void ResetTouch() { g_ts = T_Idle; g_fingers = 0; g_f[0].used = g_f[1].used = false; g_haveTap = false; }

void Centroid(float &cx, float &cy)
	{
	cx = (g_f[0].x + g_f[1].x) * 0.5f; cy = (g_f[0].y + g_f[1].y) * 0.5f;
	}

bool g_touchPush = true;

/* Touch output: either synthetic SDL mouse events (which = SDL_TOUCH_MOUSEID,
   window pixel coordinates; the app layer translates them exactly like real
   mouse events) or messages in our own queue (unit test / alternative path). */
void EmitAt(uint32_t msg, float wx, float wy)
	{
	int gx, gy; ToGame(g_touchWid, wx, wy, gx, gy);
	if (!g_touchPush) { EmitMouse(msg, gx, gy, g_touchWid); return; }
	/* keep the fullscreen globals current, but do not queue a message */
	size_t n = g_queue.size();
	EmitMouse(msg, gx, gy, g_touchWid);
	while (g_queue.size() > n) g_queue.pop_back();
	SDL_Event e; SDL_zero(e);
	uint32_t btn = 0; bool dn = false; int clicks = 1;
	switch (msg)
		{
		case PIM_LBUTTONDOWN: btn = SDL_BUTTON_LEFT; dn = true; break;
		case PIM_LBUTTONDBLCLK: btn = SDL_BUTTON_LEFT; dn = true; clicks = 2; break;
		case PIM_LBUTTONUP: btn = SDL_BUTTON_LEFT; break;
		case PIM_RBUTTONDOWN: btn = SDL_BUTTON_RIGHT; dn = true; break;
		case PIM_RBUTTONUP: btn = SDL_BUTTON_RIGHT; break;
		}
	if (btn)
		{
		e.type = dn ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
		e.button.timestamp = SDL_GetTicksNS(); e.button.windowID = g_touchWid; e.button.which = SDL_TOUCH_MOUSEID;
		e.button.button = (Uint8)btn; e.button.down = dn; e.button.clicks = (Uint8)clicks; e.button.x = wx; e.button.y = wy;
		}
	else
		{
		e.type = SDL_EVENT_MOUSE_MOTION;
		e.motion.timestamp = SDL_GetTicksNS(); e.motion.windowID = g_touchWid; e.motion.which = SDL_TOUCH_MOUSEID;
		e.motion.state = ((g_mouseButtons & MK_LBUTTON) ? SDL_BUTTON_LMASK : 0) | ((g_mouseButtons & MK_RBUTTON) ? SDL_BUTTON_RMASK : 0);
		e.motion.x = wx; e.motion.y = wy;
		}
	SDL_PushEvent(&e);
	}

void ReleaseButtons(float wx, float wy)
	{
	if (g_ts == T_Drag) EmitAt(PIM_LBUTTONUP, wx, wy);
	else if (g_ts == T_LongPress) EmitAt(PIM_RBUTTONUP, wx, wy);
	}

void TouchDown(const SDL_TouchFingerEvent &f, uint64_t ms)
	{
	float x, y; FingerPx(f, x, y);
	g_touchWid = f.windowID;
	g_fingers++;
	if (g_ts == T_Idle)
		{
		g_ts = T_Pending; g_f[0].id = f.fingerID; g_f[0].x = g_startX = x; g_f[0].y = g_startY = y; g_f[0].used = true;
		g_f[1].used = false; g_startMs = ms;
		EmitAt(PIM_MOUSEMOVE, x, y); /* hover/target update */
		}
	else if (g_fingers == 2 && g_f[0].used && g_ts != T_Scroll && g_ts != T_Ignore)
		{
		ReleaseButtons(g_f[0].x, g_f[0].y);
		g_f[1].id = f.fingerID; g_f[1].x = x; g_f[1].y = y; g_f[1].used = true;
		g_ts = T_Scroll; Centroid(g_scrollCX, g_scrollCY);
		}
	}

void TouchMotion(const SDL_TouchFingerEvent &f)
	{
	float x, y; FingerPx(f, x, y);
	int idx = -1;
	for (int i = 0; i < 2; i++) if (g_f[i].used && g_f[i].id == f.fingerID) idx = i;
	if (idx < 0) return;
	g_f[idx].x = x; g_f[idx].y = y;
	switch (g_ts)
		{
		case T_Pending:
			if (Dist(x, y, g_startX, g_startY) > PORT_TOUCH_SLOP_PX)
				{
				g_ts = T_Drag;
				EmitAt(PIM_MOUSEMOVE, g_startX, g_startY);
				EmitAt(PIM_LBUTTONDOWN, g_startX, g_startY);
				EmitAt(PIM_MOUSEMOVE, x, y);
				}
			break;
		case T_Drag: case T_LongPress:
			EmitAt(PIM_MOUSEMOVE, x, y);
			break;
		case T_Scroll:
			{
			float cx, cy; Centroid(cx, cy);
			int ax, ay, bx, by;
			ToGame(g_touchWid, g_scrollCX, g_scrollCY, ax, ay);
			ToGame(g_touchWid, cx, cy, bx, by);
			g_scrollCX = cx; g_scrollCY = cy;
			if ((bx != ax || by != ay) && g_scrollFn) g_scrollFn(bx - ax, by - ay, g_scrollUser);
			break;
			}
		default: break;
		}
	}

void TouchUp(const SDL_TouchFingerEvent &f, uint64_t ms, bool fCancel)
	{
	float x, y; FingerPx(f, x, y);
	int idx = -1;
	for (int i = 0; i < 2; i++) if (g_f[i].used && g_f[i].id == f.fingerID) idx = i;
	if (g_fingers > 0) g_fingers--;
	if (idx >= 0) { g_f[idx].x = x; g_f[idx].y = y; }
	if (idx == 0 && g_ts != T_Scroll && g_ts != T_Ignore)
		{
		switch (g_ts)
			{
			case T_Pending:
				if (!fCancel)
					{
					if (ms - g_startMs >= PORT_TOUCH_LONGPRESS_MS)
						{ EmitAt(PIM_RBUTTONDOWN, g_startX, g_startY); EmitAt(PIM_RBUTTONUP, g_startX, g_startY); g_haveTap = false; }
					else
						{
						int gx, gy; ToGame(g_touchWid, g_startX, g_startY, gx, gy);
						bool dbl = g_haveTap && (ms - g_lastTapMs <= PORT_TOUCH_DOUBLETAP_MS) &&
							Dist((float)gx, (float)gy, (float)g_lastTapX, (float)g_lastTapY) <= PORT_TOUCH_DOUBLETAP_PX;
						EmitAt(PIM_MOUSEMOVE, g_startX, g_startY);
						EmitAt(dbl ? PIM_LBUTTONDBLCLK : PIM_LBUTTONDOWN, g_startX, g_startY);
						EmitAt(PIM_LBUTTONUP, g_startX, g_startY);
						g_haveTap = !dbl; g_lastTapMs = ms; g_lastTapX = gx; g_lastTapY = gy;
						}
					}
				break;
			case T_Drag: EmitAt(PIM_MOUSEMOVE, x, y); EmitAt(PIM_LBUTTONUP, x, y); g_haveTap = false; break;
			case T_LongPress: EmitAt(PIM_RBUTTONUP, x, y); break;
			default: break;
			}
		}
	else if (g_ts == T_Scroll) g_ts = T_Ignore; /* remaining finger must not click */
	if (idx >= 0) g_f[idx].used = false;
	if (g_fingers == 0) { g_ts = T_Idle; g_f[0].used = g_f[1].used = false; }
	}
}

void PortTouchSetOutput(bool fPushSdlMouseEvents) { g_touchPush = fPushSdlMouseEvents; }
void PortTouchSetScrollHook(PortScrollFn fn, void *pUser) { g_scrollFn = fn; g_scrollUser = pUser; }
void PortTouchSetSurfaceSize(int w, int h) { if (w > 0 && h > 0) { g_surfW = w; g_surfH = h; } }
bool PortTouchActive() { return g_fingers > 0; }

bool PortTouchIsDirect(SDL_TouchID idTouch)
	{
	if (!SDL_WasInit(SDL_INIT_VIDEO)) return true; /* touch devices live in the video subsystem (unit test) */
	SDL_TouchDeviceType t = SDL_GetTouchDeviceType(idTouch);
	return t != SDL_TOUCH_DEVICE_INDIRECT_ABSOLUTE && t != SDL_TOUCH_DEVICE_INDIRECT_RELATIVE;
	}

void PortInputUpdate(uint64_t nowMs)
	{
	if (g_ts == T_Pending && nowMs - g_startMs >= PORT_TOUCH_LONGPRESS_MS)
		{
		g_ts = T_LongPress;
		EmitAt(PIM_RBUTTONDOWN, g_startX, g_startY);
		g_haveTap = false;
		}
	}

/* ===================================================================== */
/* Gamepad                                                                */
/* ===================================================================== */

static std::vector<SDL_Gamepad *> g_pads;
static bool g_injConnected = false; static DWORD g_injX = 32768, g_injY = 32768, g_injB = 0;

static void AddPad(SDL_JoystickID id)
	{
	for (size_t i = 0; i < g_pads.size(); i++)
		if (SDL_GetGamepadID(g_pads[i]) == id) return;
	SDL_Gamepad *p = SDL_OpenGamepad(id);
	if (p) g_pads.push_back(p);
	}

static void RemovePad(SDL_JoystickID id)
	{
	for (size_t i = 0; i < g_pads.size(); i++)
		if (SDL_GetGamepadID(g_pads[i]) == id)
			{ SDL_CloseGamepad(g_pads[i]); g_pads.erase(g_pads.begin() + i); return; }
	}

int PortGamepadCount() { return (int)g_pads.size() + (g_injConnected ? 1 : 0); }

void PortGamepadInject(bool fConnected, DWORD x, DWORD y, DWORD buttons)
	{ g_injConnected = fConnected; g_injX = x; g_injY = y; g_injB = buttons; }

bool PortGamepadGetState(int id, DWORD *pX, DWORD *pY, DWORD *pButtons)
	{
	if (id < 0) id = 0;
	if (g_injConnected)
		{
		if (id == 0) { *pX = g_injX; *pY = g_injY; *pButtons = g_injB; return true; }
		id--;
		}
	if (id >= (int)g_pads.size()) return false;
	SDL_Gamepad *p = g_pads[id];
	int x = SDL_GetGamepadAxis(p, SDL_GAMEPAD_AXIS_LEFTX) + 32768;
	int y = SDL_GetGamepadAxis(p, SDL_GAMEPAD_AXIS_LEFTY) + 32768;
	if (SDL_GetGamepadButton(p, SDL_GAMEPAD_BUTTON_DPAD_LEFT)) x = 0;
	if (SDL_GetGamepadButton(p, SDL_GAMEPAD_BUTTON_DPAD_RIGHT)) x = 65535;
	if (SDL_GetGamepadButton(p, SDL_GAMEPAD_BUTTON_DPAD_UP)) y = 0;
	if (SDL_GetGamepadButton(p, SDL_GAMEPAD_BUTTON_DPAD_DOWN)) y = 65535;
	static const SDL_GamepadButton map[10] =
		{ SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_NORTH,
		  SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, SDL_GAMEPAD_BUTTON_BACK,
		  SDL_GAMEPAD_BUTTON_START, SDL_GAMEPAD_BUTTON_LEFT_STICK, SDL_GAMEPAD_BUTTON_RIGHT_STICK };
	DWORD b = 0;
	for (int i = 0; i < 10; i++) if (SDL_GetGamepadButton(p, map[i])) b |= (DWORD)1 << i;
	*pX = (DWORD)x; *pY = (DWORD)y; *pButtons = b;
	return true;
	}

/* ===================================================================== */
/* Event entry                                                            */
/* ===================================================================== */

void PortInputInit()
	{
	SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0"); /* we recognise gestures ourselves */
	SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0");
	SDL_InitSubSystem(SDL_INIT_GAMEPAD);
	int n = 0;
	SDL_JoystickID *ids = SDL_GetGamepads(&n);
	if (ids) { for (int i = 0; i < n; i++) AddPad(ids[i]); SDL_free(ids); }
	}

void PortInputShutdown()
	{
	for (size_t i = 0; i < g_pads.size(); i++) SDL_CloseGamepad(g_pads[i]);
	g_pads.clear();
	}

void PortInputReset()
	{
	g_queue.clear(); memset(g_keyDown, 0, sizeof(g_keyDown)); g_mouseButtons = 0;
	MouseB0 = MouseB1 = MouseB2 = 0; ResetTouch(); g_injConnected = false;
	}

void PortInputSetCoordConverter(PortCoordFn fn) { g_coordFn = fn; }

bool PortInputPollMessage(PortInputMsg *pMsg)
	{
	if (g_queue.empty()) return false;
	*pMsg = g_queue.front(); g_queue.pop_front();
	return true;
	}

static void KeyEvent(const SDL_KeyboardEvent &k)
	{
	int sc = (int)k.scancode;
	WORD vk = PortScancodeToVK(sc);
	if (!vk) return;
	WORD spec = SpecificVK(sc);
	bool fDown = k.down;
	if (spec < 256) g_keyDown[spec] = fDown;
	bool fAlt = (GetKeyState(VK_MENU) < 0);
	LPARAM lp = (LPARAM)(1u | ((uint32_t)sc << 16) | (k.repeat ? (1u << 30) : 0u) | (fDown ? 0u : (3u << 30)));
	uint32_t msg = fDown ? (fAlt ? PIM_SYSKEYDOWN : PIM_KEYDOWN) : (fAlt ? PIM_SYSKEYUP : PIM_KEYUP);
	Push(msg, vk, lp, k.windowID);
	if (fDown && !fAlt && GetKeyState(VK_CONTROL) >= 0)
		{
		if (vk == VK_BACK) Push(PIM_CHAR, 8, lp, k.windowID);
		else if (vk == VK_RETURN) Push(PIM_CHAR, 13, lp, k.windowID);
		}
	}

void PortInputProcessEvent(const SDL_Event *ev)
	{
	if (!ev) return;
	uint64_t ms = ev->common.timestamp / 1000000ull;
	switch (ev->type)
		{
		case SDL_EVENT_KEY_DOWN: case SDL_EVENT_KEY_UP:
			KeyEvent(ev->key);
			break;
		case SDL_EVENT_TEXT_INPUT:
			{
			char buf[64];
			int n = PortUtf8ToCp1252(ev->text.text, buf, (int)sizeof(buf));
			for (int i = 0; i < n; i++)
				if ((unsigned char)buf[i] >= 32) Push(PIM_CHAR, (unsigned char)buf[i], 1, ev->text.windowID);
			break;
			}
		case SDL_EVENT_MOUSE_MOTION:
			{
			if (ev->motion.which == SDL_TOUCH_MOUSEID) break;
			int gx, gy; ToGame(ev->motion.windowID, ev->motion.x, ev->motion.y, gx, gy);
			EmitMouse(PIM_MOUSEMOVE, gx, gy, ev->motion.windowID);
			break;
			}
		case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_MOUSE_BUTTON_UP:
			{
			const SDL_MouseButtonEvent &b = ev->button;
			if (b.which == SDL_TOUCH_MOUSEID) break;
			bool dn = b.down, dbl = dn && b.clicks == 2;
			uint32_t msg = 0;
			if (b.button == SDL_BUTTON_LEFT) msg = dn ? (dbl ? PIM_LBUTTONDBLCLK : PIM_LBUTTONDOWN) : PIM_LBUTTONUP;
			else if (b.button == SDL_BUTTON_RIGHT) msg = dn ? (dbl ? PIM_RBUTTONDBLCLK : PIM_RBUTTONDOWN) : PIM_RBUTTONUP;
			else if (b.button == SDL_BUTTON_MIDDLE) msg = dn ? PIM_MBUTTONDOWN : PIM_MBUTTONUP;
			if (!msg) break;
			int gx, gy; ToGame(b.windowID, b.x, b.y, gx, gy);
			EmitMouse(msg, gx, gy, b.windowID);
			break;
			}
		case SDL_EVENT_MOUSE_WHEEL:
			{
			int gx, gy; ToGame(ev->wheel.windowID, ev->wheel.mouse_x, ev->wheel.mouse_y, gx, gy);
			int delta = (int)(ev->wheel.y * 120.0f);
			Push(PIM_MOUSEWHEEL, (WPARAM)(((uint32_t)(delta & 0xFFFF) << 16) | (uint32_t)(ModFlags() & 0xFFFF)),
				PackXY(gx, gy), ev->wheel.windowID);
			break;
			}
		case SDL_EVENT_FINGER_DOWN: case SDL_EVENT_FINGER_MOTION: case SDL_EVENT_FINGER_UP: case SDL_EVENT_FINGER_CANCELED:
			if (!PortTouchIsDirect(ev->tfinger.touchID)) break; /* trackpads also send real mouse events */
			if (ev->type == SDL_EVENT_FINGER_DOWN) TouchDown(ev->tfinger, ms);
			else if (ev->type == SDL_EVENT_FINGER_MOTION) TouchMotion(ev->tfinger);
			else TouchUp(ev->tfinger, ms, ev->type == SDL_EVENT_FINGER_CANCELED);
			break;
		case SDL_EVENT_GAMEPAD_ADDED: AddPad(ev->gdevice.which); break;
		case SDL_EVENT_GAMEPAD_REMOVED: RemovePad(ev->gdevice.which); break;
		case SDL_EVENT_WINDOW_FOCUS_LOST:
			memset(g_keyDown, 0, sizeof(g_keyDown)); /* no stuck modifiers */
			break;
		}
	}

/* ===================================================================== */
/* Virtual buttons                                                        */
/* ===================================================================== */

int PortVButtonToControl(PortVButton b)
	{
	/* Same order as CON_* in C4Constants.h (checked by static_assert in C4GamePadCon.cpp). */
	static const int con[PVB_Count] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 };
	return (b >= 0 && b < PVB_Count) ? con[b] : -1;
	}
