/* OpenPlanet Engine - unit test for the input layer (key mapping, touch gestures, gamepad).
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE. */
#include <Platform.h>
#include <PlatformInput.h>
#include <StdJoystick.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <vector>

/* Standard.cpp is not linked: the two helpers StdJoystick.cpp needs */
int Max(int a, int b) { return a > b ? a : b; }
int Min(int a, int b) { return a < b ? a : b; }
extern int MouseX, MouseY, MouseB0, MouseB1, MouseB2;

static int g_fail = 0, g_checks = 0;
#define CHECK(c) do { g_checks++; if (!(c)) { g_fail++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static uint64_t g_ms = 1000;
static void Key(SDL_Scancode sc, bool down, bool repeat = false)
	{
	SDL_Event e; SDL_zero(e);
	e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
	e.key.timestamp = g_ms * 1000000ull; e.key.scancode = sc; e.key.down = down; e.key.repeat = repeat;
	PortInputProcessEvent(&e);
	}
static void Finger(int type, int id, float x, float y, uint64_t ms)
	{
	SDL_Event e; SDL_zero(e);
	e.type = type; g_ms = ms;
	e.tfinger.timestamp = ms * 1000000ull; e.tfinger.fingerID = id; e.tfinger.x = x; e.tfinger.y = y;
	PortInputProcessEvent(&e);
	}
static std::vector<PortInputMsg> Drain()
	{
	std::vector<PortInputMsg> v; PortInputMsg m;
	while (PortInputPollMessage(&m)) v.push_back(m);
	return v;
	}
static int Count(const std::vector<PortInputMsg> &v, uint32_t t)
	{ int n = 0; for (auto &m : v) if (m.msg == t) n++; return n; }

static int g_scrollDx, g_scrollDy, g_scrollCalls;
static void ScrollHook(int dx, int dy, void *) { g_scrollDx += dx; g_scrollDy += dy; g_scrollCalls++; }

int main()
	{
	/* --- key mapping: engine default config (C4Config.cpp) in German positions --- */
	CHECK(PortScancodeToVK(SDL_SCANCODE_Q) == 'Q' && PortScancodeToVK(SDL_SCANCODE_W) == 'W' && PortScancodeToVK(SDL_SCANCODE_E) == 'E');
	CHECK(PortScancodeToVK(SDL_SCANCODE_A) == 'A' && PortScancodeToVK(SDL_SCANCODE_S) == 'S' && PortScancodeToVK(SDL_SCANCODE_D) == 'D');
	/* bottom row Y X C: the physical Z key of a US keyboard is where QWERTZ has Y */
	CHECK(PortScancodeToVK(SDL_SCANCODE_Z) == 'Y' && PortScancodeToVK(SDL_SCANCODE_X) == 'X' && PortScancodeToVK(SDL_SCANCODE_C) == 'C');
	CHECK(PortScancodeToVK(SDL_SCANCODE_Y) == 'Z');
	CHECK(PortScancodeToVK(SDL_SCANCODE_V) == 'V' && PortScancodeToVK(SDL_SCANCODE_F) == 'F');
	CHECK(PortScancodeToVK(SDL_SCANCODE_NONUSBACKSLASH) == 226);            /* Kbd1Key10 */
	/* set 2: numpad = 103..105, 100..102, 97..99, 96, 110, 107 */
	CHECK(PortScancodeToVK(SDL_SCANCODE_KP_7) == 103 && PortScancodeToVK(SDL_SCANCODE_KP_9) == 105);
	CHECK(PortScancodeToVK(SDL_SCANCODE_KP_4) == 100 && PortScancodeToVK(SDL_SCANCODE_KP_6) == 102);
	CHECK(PortScancodeToVK(SDL_SCANCODE_KP_1) == 97 && PortScancodeToVK(SDL_SCANCODE_KP_3) == 99);
	CHECK(PortScancodeToVK(SDL_SCANCODE_KP_0) == 96 && PortScancodeToVK(SDL_SCANCODE_KP_PERIOD) == 110 && PortScancodeToVK(SDL_SCANCODE_KP_PLUS) == 107);
	/* set 3: I O P / K L Ouml(192) / , . - / M Auml(222) Uuml(186) */
	CHECK(PortScancodeToVK(SDL_SCANCODE_SEMICOLON) == 192 && PortScancodeToVK(SDL_SCANCODE_COMMA) == 188);
	CHECK(PortScancodeToVK(SDL_SCANCODE_PERIOD) == 190 && PortScancodeToVK(SDL_SCANCODE_SLASH) == 189);
	CHECK(PortScancodeToVK(SDL_SCANCODE_APOSTROPHE) == 222 && PortScancodeToVK(SDL_SCANCODE_LEFTBRACKET) == 186);
	CHECK(PortScancodeToVK(SDL_SCANCODE_M) == 'M' && PortScancodeToVK(SDL_SCANCODE_I) == 'I');
	/* set 4 and function keys */
	CHECK(PortScancodeToVK(SDL_SCANCODE_INSERT) == VK_INSERT && PortScancodeToVK(SDL_SCANCODE_PAGEUP) == VK_PRIOR);
	CHECK(PortScancodeToVK(SDL_SCANCODE_PAGEDOWN) == VK_NEXT && PortScancodeToVK(SDL_SCANCODE_RETURN) == VK_RETURN);
	CHECK(PortScancodeToVK(SDL_SCANCODE_BACKSPACE) == VK_BACK && PortScancodeToVK(SDL_SCANCODE_LEFT) == VK_LEFT);
	CHECK(PortScancodeToVK(SDL_SCANCODE_F1) == VK_F1 && PortScancodeToVK(SDL_SCANCODE_F12) == VK_F12);
	CHECK(PortScancodeToVK(SDL_SCANCODE_SCROLLLOCK) == VK_SCROLL && PortScancodeToVK(SDL_SCANCODE_PAUSE) == VK_PAUSE);
	CHECK(PortVKToScancode('Y') == SDL_SCANCODE_Z);
	CHECK(PortScancodeToVK(SDL_SCANCODE_UNKNOWN) == 0);
	{ SDL_KeyboardEvent ke; SDL_zero(ke); ke.scancode = SDL_SCANCODE_ESCAPE; CHECK(PortKeyToVK(ke) == VK_ESCAPE); }

	/* --- keyboard events, GetKeyState, Alt = SYSKEYDOWN --- */
	PortInputReset();
	Key(SDL_SCANCODE_LCTRL, true);
	CHECK(GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_SHIFT) >= 0);
	Key(SDL_SCANCODE_Z, true);
	auto v = Drain();
	CHECK(v.size() == 2 && v[1].msg == PIM_KEYDOWN && v[1].wParam == 'Y');
	Key(SDL_SCANCODE_LCTRL, false);
	CHECK(GetKeyState(VK_CONTROL) >= 0);
	Key(SDL_SCANCODE_LALT, true); Drain();
	Key(SDL_SCANCODE_F1, true);
	v = Drain();
	CHECK(v.size() == 1 && v[0].msg == PIM_SYSKEYDOWN && v[0].wParam == VK_F1);
	Key(SDL_SCANCODE_LALT, false); Drain();
	Key(SDL_SCANCODE_BACKSPACE, true);
	v = Drain();
	CHECK(Count(v, PIM_KEYDOWN) == 1 && Count(v, PIM_CHAR) == 1 && v[1].wParam == 8);
	{ char o[8]; int n = PortUtf8ToCp1252("a\xC3\xA4\xC3\x9F\xE2\x82\xAC", o, 8);
	  CHECK(n == 4 && o[0] == 'a' && (unsigned char)o[1] == 0xE4 && (unsigned char)o[2] == 0xDF && (unsigned char)o[3] == 0x80); }

	/* --- mouse: globals and messages --- */
	PortInputReset();
	{ SDL_Event e; SDL_zero(e); e.type = SDL_EVENT_MOUSE_MOTION; e.motion.x = 100.4f; e.motion.y = 50.6f; PortInputProcessEvent(&e);
	  SDL_zero(e); e.type = SDL_EVENT_MOUSE_BUTTON_DOWN; e.button.button = SDL_BUTTON_LEFT; e.button.down = true; e.button.clicks = 2;
	  e.button.x = 100.4f; e.button.y = 50.6f; PortInputProcessEvent(&e); }
	v = Drain();
	CHECK(v.size() == 2 && v[0].msg == PIM_MOUSEMOVE && LOWORD(v[0].lParam) == 100 && HIWORD(v[0].lParam) == 51);
	CHECK(v[1].msg == PIM_LBUTTONDBLCLK && (v[1].wParam & MK_LBUTTON));
	CHECK(MouseB0 == 0x80);
	/* touch-synthesised mouse events are ignored by the queue (no double handling) */
	{ SDL_Event e; SDL_zero(e); e.type = SDL_EVENT_MOUSE_MOTION; e.motion.which = SDL_TOUCH_MOUSEID; PortInputProcessEvent(&e); }
	CHECK(Drain().empty());

	/* --- touch gestures, queue mode (surface 1000x500 px, normalised coordinates) --- */
	PortInputReset(); PortTouchSetOutput(false); PortTouchSetSurfaceSize(1000, 500); PortTouchSetScrollHook(ScrollHook, NULL);
	/* tap */
	Finger(SDL_EVENT_FINGER_DOWN, 1, 0.5f, 0.5f, 10000);
	Finger(SDL_EVENT_FINGER_UP, 1, 0.5f, 0.5f, 10080);
	v = Drain();
	CHECK(Count(v, PIM_LBUTTONDOWN) == 1 && Count(v, PIM_LBUTTONUP) == 1 && Count(v, PIM_RBUTTONDOWN) == 0);
	CHECK(LOWORD(v.back().lParam) == 500 && HIWORD(v.back().lParam) == 250);
	/* second tap soon after at the same spot: double click, then up */
	Finger(SDL_EVENT_FINGER_DOWN, 1, 0.5f, 0.5f, 10200);
	Finger(SDL_EVENT_FINGER_UP, 1, 0.5f, 0.5f, 10260);
	v = Drain();
	CHECK(Count(v, PIM_LBUTTONDBLCLK) == 1 && Count(v, PIM_LBUTTONDOWN) == 0 && Count(v, PIM_LBUTTONUP) == 1);
	/* late third tap is a normal click again */
	Finger(SDL_EVENT_FINGER_DOWN, 1, 0.5f, 0.5f, 12000);
	Finger(SDL_EVENT_FINGER_UP, 1, 0.5f, 0.5f, 12050);
	v = Drain();
	CHECK(Count(v, PIM_LBUTTONDOWN) == 1 && Count(v, PIM_LBUTTONDBLCLK) == 0);
	/* long press: right button fires from the timer, up on release, no left click */
	Finger(SDL_EVENT_FINGER_DOWN, 1, 0.2f, 0.2f, 20000);
	Drain();
	PortInputUpdate(20300); CHECK(Count(Drain(), PIM_RBUTTONDOWN) == 0);
	PortInputUpdate(20500);
	v = Drain(); CHECK(Count(v, PIM_RBUTTONDOWN) == 1 && MouseB1 == 0x80);
	Finger(SDL_EVENT_FINGER_UP, 1, 0.2f, 0.2f, 20700);
	v = Drain(); CHECK(Count(v, PIM_RBUTTONUP) == 1 && Count(v, PIM_LBUTTONDOWN) == 0 && MouseB1 == 0);
	/* one finger drag = left button drag */
	Finger(SDL_EVENT_FINGER_DOWN, 1, 0.1f, 0.1f, 30000);
	Finger(SDL_EVENT_FINGER_MOTION, 1, 0.12f, 0.1f, 30030);  /* 20 px > slop */
	Finger(SDL_EVENT_FINGER_MOTION, 1, 0.3f, 0.3f, 30060);
	Finger(SDL_EVENT_FINGER_UP, 1, 0.3f, 0.3f, 30090);
	v = Drain();
	CHECK(Count(v, PIM_LBUTTONDOWN) == 1 && Count(v, PIM_LBUTTONUP) == 1 && Count(v, PIM_MOUSEMOVE) >= 3);
	CHECK(v.back().msg == PIM_LBUTTONUP && LOWORD(v.back().lParam) == 300 && HIWORD(v.back().lParam) == 150);
	/* two finger scroll: no clicks, hook gets the centre movement */
	g_scrollDx = g_scrollDy = g_scrollCalls = 0;
	Finger(SDL_EVENT_FINGER_DOWN, 1, 0.4f, 0.4f, 40000);
	Finger(SDL_EVENT_FINGER_DOWN, 2, 0.6f, 0.4f, 40010);
	Drain();
	Finger(SDL_EVENT_FINGER_MOTION, 1, 0.5f, 0.5f, 40040);   /* centre +50/+25 */
	Finger(SDL_EVENT_FINGER_MOTION, 2, 0.7f, 0.5f, 40050);   /* centre +50/+25 more */
	Finger(SDL_EVENT_FINGER_UP, 2, 0.7f, 0.5f, 40080);
	Finger(SDL_EVENT_FINGER_UP, 1, 0.5f, 0.5f, 40090);       /* remaining finger must not click */
	v = Drain();
	CHECK(Count(v, PIM_LBUTTONDOWN) == 0 && Count(v, PIM_LBUTTONUP) == 0 && Count(v, PIM_RBUTTONDOWN) == 0);
	CHECK(g_scrollCalls == 2 && g_scrollDx == 100 && g_scrollDy == 50);
	CHECK(!PortTouchActive());
	/* second finger after a drag started releases the left button */
	Finger(SDL_EVENT_FINGER_DOWN, 1, 0.1f, 0.1f, 50000);
	Finger(SDL_EVENT_FINGER_MOTION, 1, 0.3f, 0.1f, 50020);
	Finger(SDL_EVENT_FINGER_DOWN, 2, 0.6f, 0.6f, 50030);
	v = Drain(); CHECK(Count(v, PIM_LBUTTONDOWN) == 1 && Count(v, PIM_LBUTTONUP) == 1 && MouseB0 == 0);
	Finger(SDL_EVENT_FINGER_UP, 2, 0.6f, 0.6f, 50100); Finger(SDL_EVENT_FINGER_UP, 1, 0.3f, 0.1f, 50110);
	CHECK(Drain().empty() && !PortTouchActive());

	/* --- push mode: synthetic SDL mouse events for the app layer --- */
	SDL_Init(SDL_INIT_EVENTS);
	PortInputReset(); PortTouchSetOutput(true);
	Finger(SDL_EVENT_FINGER_DOWN, 1, 0.5f, 0.5f, 60000);
	Finger(SDL_EVENT_FINGER_UP, 1, 0.5f, 0.5f, 60050);
	{ SDL_Event e; int nd = 0, nu = 0, nm = 0; bool allTouch = true;
	  SDL_PumpEvents();
	  while (SDL_PollEvent(&e))
		{
		if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN) { nd++; allTouch = allTouch && e.button.which == SDL_TOUCH_MOUSEID && e.button.x == 500.0f && e.button.y == 250.0f; }
		if (e.type == SDL_EVENT_MOUSE_BUTTON_UP) nu++;
		if (e.type == SDL_EVENT_MOUSE_MOTION) nm++;
		}
	  CHECK(nd == 1 && nu == 1 && nm >= 1 && allTouch); }
	CHECK(Drain().empty()); /* nothing in the own queue in push mode */

	/* --- gamepad: StdGetGamepad via injected virtual pad, original calibration logic --- */
	PortInputReset();
	DWORD pos = 99, btn = 0;
	CHECK(!StdGetGamepad(0, TRUE, pos, btn));
	StdSetGamepadCalibration(0, 0, 0, 0);
	PortGamepadInject(true, 32768, 32768, 0);
	CHECK(StdGetGamepad(0, TRUE, pos, btn) && pos == PAD_None && btn == 0);
	PortGamepadInject(true, 0, 32768, 0x1);
	CHECK(StdGetGamepad(0, TRUE, pos, btn) && pos == PAD_Left && (btn & 1));
	PortGamepadInject(true, 65535, 0, 0x2);
	CHECK(StdGetGamepad(0, TRUE, pos, btn) && pos == (PAD_Right | PAD_Up) && (btn & 2));
	PortGamepadInject(true, 32768, 65535, 0);
	CHECK(StdGetGamepad(0, TRUE, pos, btn) && pos == PAD_Down);

	/* --- virtual button -> control index (CON_*) --- */
	CHECK(PortVButtonToControl(PVB_Left) == 6 && PortVButtonToControl(PVB_Dig) == 5 && PortVButtonToControl(PVB_Special2) == 11);
	CHECK(PortVButtonToControl(PVB_Count) == -1);

	printf("%d checks, %d failed\n", g_checks, g_fail);
	return g_fail ? 1 : 0;
	}
