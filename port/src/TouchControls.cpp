/* OpenPlanet Engine - on-screen touch controls for the running game
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * Layout (window points, inside the safe area):
 *
 *   [II] [Menu]                          [<] [Clonk] [>]
 *                                                    [S2]
 *
 *                                              (Dig)
 *      ( d-pad )                        (Sp)
 *   up = jump, down = stop              (Throw)  (Jump)
 *
 * Everything is edge triggered like the original keyboard controls: a press
 * sends one command (Clonk keeps walking after "left" until "stop"), pressing
 * a button twice quickly gives the double command (engine timing). Sliding a
 * finger over the d-pad sends the direction it enters, so walk -> jump works
 * with one thumb; several fingers work at the same time. */
#include <TouchControls.h>
#include <PlatformInput.h>
#include <PlatformMessages.h>
#include <PlatformSocket.h>
#include <PlatformWindow.h>
#include <AppLifecycle.h>
#include <SDL3/SDL.h>

#include "frontend/FeGfx.h"
#include "frontend/FeScript.h"

#include <map>
#include <string>
#include <vector>

namespace
{

enum Ctl
	{
	C_NONE = 0, C_DPAD, C_JUMP, C_THROW, C_DIG, C_SPECIAL, C_SPECIAL2,
	C_CURL, C_CURT, C_CURR, C_PMENU, C_PAUSE, C_CHAT, C_RESUME, C_QUIT, C_LOBBYSTART, C_LOBBYCANCEL, C_COUNT
	};

enum Icon
	{
	I_NONE = 0, I_ARROW_UP, I_ARROW_DOWN, I_ARROW_LEFT, I_ARROW_RIGHT, I_STOP, I_JUMP, I_THROW, I_DIG,
	I_STAR, I_PAUSE, I_MENU, I_CHEV_L, I_CHEV_R, I_CHECK, I_BACK
	};

enum Mode { M_AUTO = 0, M_ON, M_OFF, M_MOUSE };

/* d-pad sectors, value = control sent when the finger enters it */
enum { SEC_NONE = -1, SEC_RIGHT = 0, SEC_UP, SEC_LEFT, SEC_DOWN };
const int SectorControl[4] = { PVB_Right, PVB_Up, PVB_Left, PVB_Down };

struct Control
	{
	int Id = C_NONE;
	bool Round = true;
	float CX = 0, CY = 0, R = 0;   /* round controls */
	FeRect Rect;                   /* pills */
	};

struct Finger
	{
	int Ctl = C_NONE;
	int Sector = SEC_NONE;
	float X = 0, Y = 0;
	};

const FeColor ColCream = FeRGB(0xF7ECD7), ColGold = FeRGB(0xF4BE52), ColGold2 = FeRGB(0xDD8130), ColInk = FeRGB(0x2A1608);

int TouchMode = M_AUTO;
bool Visible = false;
std::map<SDL_FingerID, Finger> Fingers;
int Pressed[C_COUNT];
Uint64 FlashUntil[C_COUNT];
int DpadSector = SEC_NONE;
Uint64 DpadFlashUntil = 0; int DpadFlashSector = SEC_NONE;
std::vector<Control> Controls;
float LayoutW = 0, LayoutH = 0;
FeGfx G;
std::string ShotName;
bool MouseFinger = false;
const SDL_FingerID MouseFingerID = 0x6d6f757365; /* "mouse" */

/* ------------------------------------------------------------- layout --- */

const Control *Find(int iId)
	{
	for (const Control &c : Controls) if (c.Id == iId) return &c;
	return nullptr;
	}

void AddRound(int iId, float cx, float cy, float r)
	{
	Control c; c.Id = iId; c.Round = true; c.CX = cx; c.CY = cy; c.R = r;
	c.Rect = FeRect(cx - r, cy - r, 2 * r, 2 * r);
	Controls.push_back(c);
	}

void AddPill(int iId, const FeRect &r)
	{
	Control c; c.Id = iId; c.Round = false; c.Rect = r; c.CX = r.CX(); c.CY = r.CY(); c.R = SDL_min(r.w, r.h) / 2;
	Controls.push_back(c);
	}

float Unit(float W, float H) { return SDL_clamp(SDL_min(W, H) / 390.0f, 0.85f, 1.6f); }

/* window size in points, safe area, game state -> Controls */
void Layout(SDL_Window *pWin, const PortTouchGameState &st)
	{
	int iW = 0, iH = 0;
	if (pWin) SDL_GetWindowSize(pWin, &iW, &iH);
	float W = (float) iW, H = (float) iH;
	Controls.clear();
	LayoutW = W; LayoutH = H;
	if (W <= 0 || H <= 0) return;
	SDL_Rect safe = { 0, 0, iW, iH };
	if (pWin && !SDL_GetWindowSafeArea(pWin, &safe)) safe = { 0, 0, iW, iH };
	float sl = (float) safe.x, st_ = (float) safe.y;
	float sr = W - (float) (safe.x + safe.w), sb = H - (float) (safe.y + safe.h);
	float u = Unit(W, H), m = 12 * u, g = 10 * u;

	if (st.Lobby || st.LobbyWait)
		{
		float pw = SDL_min(460 * u, W - 2 * m), bh = 46 * u;
		float px = (W - pw) / 2, py = H - sb - m - 16 * u - bh;
		float bw = (pw - 3 * 16 * u) / 2;
		AddPill(C_LOBBYCANCEL, FeRect(px + 16 * u, py, st.Lobby ? bw : pw - 32 * u, bh));
		if (st.Lobby) AddPill(C_LOBBYSTART, FeRect(px + 32 * u + bw, py, bw, bh));
		return;
		}
	if (st.HoldAbort)
		{
		float pw = SDL_min(380 * u, W - 2 * m), bh = 46 * u;
		float px = (W - pw) / 2, py = H / 2 + 6 * u;
		float bw = (pw - 3 * 16 * u) / 2;
		AddPill(C_RESUME, FeRect(px + 16 * u, py, bw, bh));
		AddPill(C_QUIT, FeRect(px + 32 * u + bw, py, bw, bh));
		return;
		}
	if (st.HoldGameOver)
		{
		float bw = 200 * u, bh = 46 * u;
		AddPill(C_QUIT, FeRect((W - bw) / 2, H - sb - m - bh, bw, bh));
		return;
		}
	if (st.TypeIn)
		{
		/* message line is open (on-screen keyboard): only a button to close it */
		/* bottom right: stays visible when the system shifts the view above the keyboard */
		AddPill(C_CHAT, FeRect(W - sr - m - 96 * u, H - sb - 38 * u - 4 * u, 96 * u, 38 * u));
		return;
		}

	/* d-pad */
	float dr = 70 * u;
	float dx = sl + m + dr, dy = H - sb - m - dr;
	/* action cluster around the jump button */
	float br = 29 * u, jr = br * 1.2f;
	float jx = W - sr - m - jr, jy = H - sb - m - jr, d = jr + br + g;
	/* small buttons: in the top corners if the letterbox bars are wide enough
	   (phones), else above the clusters, so the game's own top bar stays free */
	float ph = 38 * u, pw = 46 * u, mw = 70 * u;
	float cw = 40 * u, tw = 62 * u, cluster = 2 * cw + tw + 10 * u;
	float bar = 0;
	if (HWND hGame = PortTouchGameWindow())
		if (hGame->LogicalWdt > 0 && hGame->LogicalHgt > 0)
			{
			float sc = SDL_min(W / hGame->LogicalWdt, H / hGame->LogicalHgt);
			bar = (W - hGame->LogicalWdt * sc) / 2;
			}
	bool fTop = bar - SDL_max(sl, sr) >= cluster + m * 0.5f;
	float lty = fTop ? st_ + m : dy - dr - 14 * u - ph;
	float rty = fTop ? st_ + m : jy - d - br - 14 * u - ph;

	AddPill(C_PAUSE, FeRect(sl + m, lty, pw, ph));
	if (st.HasPlayer) AddPill(C_PMENU, FeRect(sl + m + pw + 8 * u, lty, mw, ph));
	/* message line / script command (on-screen keyboard) */
	if (PortTextInputIsOnScreenKeyboard()) AddPill(C_CHAT, FeRect(sl + m + pw + mw + 16 * u, lty, pw, ph));
	if (!st.HasPlayer && !st.Menu) return;
	AddRound(C_DPAD, dx, dy, dr);
	AddRound(C_JUMP, jx, jy, jr);
	AddRound(C_THROW, jx - d, jy, br);
	AddRound(C_DIG, jx, jy - d, br);
	if (st.HasPlayer)
		{
		float sd = d * 0.80f;
		AddRound(C_SPECIAL, jx - sd, jy - sd, br * 0.62f);
		/* clonk selection */
		float x = W - sr - m - cluster;
		AddPill(C_CURL, FeRect(x, rty, cw, ph));
		AddPill(C_CURT, FeRect(x + cw + 5 * u, rty, tw, ph));
		AddPill(C_CURR, FeRect(x + cw + tw + 10 * u, rty, cw, ph));
		if (fTop) AddPill(C_SPECIAL2, FeRect(W - sr - m - cw, rty + ph + 6 * u, cw, ph * 0.8f));
		else AddPill(C_SPECIAL2, FeRect(x - 6 * u - cw, rty, cw, ph));
		}
	}

/* control under a point; round controls get a generous margin */
int HitTest(float x, float y)
	{
	int iBest = C_NONE; float fBest = 1e9f;
	for (const Control &c : Controls)
		{
		if (c.Round)
			{
			float d = SDL_sqrtf((x - c.CX) * (x - c.CX) + (y - c.CY) * (y - c.CY));
			float lim = c.R * (c.Id == C_DPAD ? 1.3f : 1.18f);
			if (d <= lim && d / c.R < fBest) { fBest = d / c.R; iBest = c.Id; }
			}
		else if (c.Rect.Inset(-6, -6).Contains(x, y)) return c.Id;
		}
	return iBest;
	}

/* ------------------------------------------------------------ actions --- */

void Flash(int iCtl) { FlashUntil[iCtl] = SDL_GetTicks() + 140; }

void PressControl(int iCtl)
	{
	switch (iCtl)
		{
		case C_JUMP: PortTouchGameControl(PVB_Up); break;
		case C_THROW: PortTouchGameControl(PVB_Throw); break;
		case C_DIG: PortTouchGameControl(PVB_Dig); break;
		case C_SPECIAL: PortTouchGameControl(PVB_Special); break;
		case C_SPECIAL2: PortTouchGameControl(PVB_Special2); break;
		case C_CURL: PortTouchGameControl(PVB_CursorLeft); break;
		case C_CURT: PortTouchGameControl(PVB_CursorToggle); break;
		case C_CURR: PortTouchGameControl(PVB_CursorRight); break;
		case C_PMENU: PortTouchGameControl(PVB_Menu); break;
		case C_PAUSE: PortTouchGamePause(); break;
		case C_CHAT: PortTouchGameChat(); break;
		default: break;
		}
	Flash(iCtl);
	}

/* release inside the control: confirm buttons act on release */
void ReleaseControl(int iCtl, float x, float y)
	{
	const Control *c = Find(iCtl);
	bool fInside = c && c->Rect.Inset(-10, -10).Contains(x, y);
	if (!fInside) return;
	if (iCtl == C_RESUME) PortTouchGameResume();
	else if (iCtl == C_QUIT) PortTouchGameQuit();
	else if (iCtl == C_LOBBYSTART) PortTouchGameLobbyStart();
	else if (iCtl == C_LOBBYCANCEL) PortTouchGameLobbyCancel();
	}

int SectorAt(const Control &c, float x, float y, int iCur)
	{
	float dx = x - c.CX, dy = c.CY - y;
	float d = SDL_sqrtf(dx * dx + dy * dy);
	if (d < c.R * 0.20f) return SEC_NONE;
	if (d < c.R * 0.30f) return iCur; /* hysteresis around the dead zone */
	float a = SDL_atan2f(dy, dx) * 180.0f / SDL_PI_F; if (a < 0) a += 360;
	if (iCur != SEC_NONE)
		{
		float diff = SDL_fabsf(SDL_fmodf(a - iCur * 90.0f + 540.0f, 360.0f) - 180.0f);
		if (diff < 45.0f + 10.0f) return iCur; /* stay unless clearly in the next sector */
		}
	return ((int) ((a + 45.0f) / 90.0f)) % 4;
	}

void DpadMove(Finger &f)
	{
	const Control *c = Find(C_DPAD);
	if (!c) return;
	int iSec = SectorAt(*c, f.X, f.Y, f.Sector);
	if (iSec != f.Sector)
		{
		f.Sector = iSec;
		if (iSec != SEC_NONE)
			{
			PortTouchGameControl(SectorControl[iSec]);
			DpadFlashSector = iSec; DpadFlashUntil = SDL_GetTicks() + 140;
			}
		}
	DpadSector = iSec;
	}

void Redraw()
	{
	PortTouchGameState st;
	if (PortTouchGameGetState(st) && (st.Lobby || st.LobbyWait || st.HoldAbort || st.HoldGameOver)) PortRedrawWindow(PortTouchGameWindow());
	}

/* x, y in window points. Returns true if the finger belongs to the overlay. */
bool HandleFinger(Uint32 type, SDL_FingerID id, float x, float y, SDL_Window *pWin)
	{
	if (type == SDL_EVENT_FINGER_DOWN)
		{
		PortTouchGameState st;
		if (!PortTouchGameGetState(st)) return false;
		if (TouchMode == M_OFF) return false;
		bool fWasVisible = Visible;
		if (id != MouseFingerID || TouchMode == M_MOUSE) Visible = true;
		if (!fWasVisible) { Layout(pWin, st); Redraw(); }
		else Layout(pWin, st);
		int iCtl = HitTest(x, y);
		if (iCtl == C_NONE) return false;
		Finger f; f.Ctl = iCtl; f.X = x; f.Y = y;
		Pressed[iCtl]++;
		if (iCtl == C_DPAD) DpadMove(f);
		else PressControl(iCtl);
		Fingers[id] = f;
		Redraw();
		return true;
		}
	auto it = Fingers.find(id);
	if (it == Fingers.end()) return false;
	Finger &f = it->second;
	f.X = x; f.Y = y;
	if (type == SDL_EVENT_FINGER_MOTION)
		{
		if (f.Ctl == C_DPAD) DpadMove(f);
		return true;
		}
	/* up / canceled */
	if (Pressed[f.Ctl] > 0) Pressed[f.Ctl]--;
	if (f.Ctl == C_DPAD) DpadSector = SEC_NONE;
	int iCtl = f.Ctl;
	Fingers.erase(it);
	if (type == SDL_EVENT_FINGER_UP) ReleaseControl(iCtl, x, y);
	Redraw();
	return true;
	}

bool FingerToPoints(const SDL_TouchFingerEvent &tf, float &x, float &y, SDL_Window *&pWin)
	{
	pWin = SDL_GetWindowFromID(tf.windowID);
	if (!pWin) pWin = PortGetSDLWindow(PortTouchGameWindow());
	int iW = 0, iH = 0;
	if (pWin) SDL_GetWindowSize(pWin, &iW, &iH);
	if (iW <= 0 || iH <= 0) return false;
	x = tf.x * iW; y = tf.y * iH;
	return true;
	}

/* M_MOUSE: the left mouse button acts as one finger */
bool SimulateFinger(const SDL_Event &ev)
	{
	Uint32 type; float x, y; SDL_WindowID wid;
	if (ev.type == SDL_EVENT_MOUSE_MOTION)
		{
		if (!MouseFinger) return true;
		type = SDL_EVENT_FINGER_MOTION; x = ev.motion.x; y = ev.motion.y; wid = ev.motion.windowID;
		}
	else if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN || ev.type == SDL_EVENT_MOUSE_BUTTON_UP)
		{
		if (ev.button.button != SDL_BUTTON_LEFT) return true;
		if ((ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN) == MouseFinger) return true;
		MouseFinger = ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
		type = MouseFinger ? SDL_EVENT_FINGER_DOWN : SDL_EVENT_FINGER_UP;
		x = ev.button.x; y = ev.button.y; wid = ev.button.windowID;
		}
	else return false;
	SDL_Window *pWin = SDL_GetWindowFromID(wid);
	int iW = 0, iH = 0;
	if (pWin) SDL_GetWindowSize(pWin, &iW, &iH);
	if (iW <= 0 || iH <= 0) return true;
	if (HandleFinger(type, MouseFingerID, x, y, pWin)) return true;
	SDL_Event fe; SDL_zero(fe);
	fe.type = type;
	fe.common.timestamp = ev.common.timestamp;
	fe.tfinger.touchID = SDL_MOUSE_TOUCHID; fe.tfinger.fingerID = MouseFingerID;
	fe.tfinger.x = x / iW; fe.tfinger.y = y / iH;
	fe.tfinger.pressure = type == SDL_EVENT_FINGER_UP ? 0.0f : 1.0f;
	fe.tfinger.windowID = wid;
	PortInputProcessEvent(&fe); /* gesture recogniser: tap = click etc. */
	return true;
	}

bool InLobby()
	{
	PortTouchGameState st;
	return PortTouchGameGetState(st) && (st.Lobby || st.LobbyWait);
	}

bool EventFilter(const SDL_Event &ev)
	{
	if (FeScriptHandleEvent(ev)) return true;
	if (ev.type == FeScriptShotEvent())
		{
		char *sz = (char *) ev.user.data1;
		if (sz) { ShotName = sz; SDL_free(sz); }
		PortRedrawWindow(PortTouchGameWindow());
		return true;
		}
	switch (ev.type)
		{
		case SDL_EVENT_KEY_DOWN:
			if (ev.key.key == SDLK_AC_BACK) { if (!ev.key.repeat) PortTouchGameBack(); return true; }
			if (!PortKeyToVK(ev.key)) return false; /* volume keys etc. */
			if (TouchMode == M_AUTO && Visible && !ev.key.repeat) Visible = false;
			return false;
		case SDL_EVENT_MOUSE_MOTION: case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_MOUSE_BUTTON_UP:
			{
			SDL_MouseID which = ev.type == SDL_EVENT_MOUSE_MOTION ? ev.motion.which : ev.button.which;
			if (which == SDL_TOUCH_MOUSEID) return false; /* from the gesture recogniser */
			if (TouchMode == M_MOUSE) return SimulateFinger(ev);
			if (TouchMode != M_OFF && (InLobby() || MouseFinger)) return SimulateFinger(ev); /* buttons of the lobby panel */
			if (TouchMode == M_AUTO && Visible && ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN && Fingers.empty()) Visible = false;
			return false;
			}
		case SDL_EVENT_FINGER_DOWN: case SDL_EVENT_FINGER_MOTION: case SDL_EVENT_FINGER_UP: case SDL_EVENT_FINGER_CANCELED:
			{
			if (!PortTouchIsDirect(ev.tfinger.touchID)) return false;
			float x, y; SDL_Window *pWin;
			if (!FingerToPoints(ev.tfinger, x, y, pWin)) return false;
			return HandleFinger(ev.type, ev.tfinger.fingerID, x, y, pWin);
			}
		case SDL_EVENT_GAMEPAD_ADDED: case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
			/* a game controller is in use: hide the overlay until the next touch */
			if (TouchMode == M_AUTO && Visible && Fingers.empty()) Visible = false;
			return false;
		case SDL_EVENT_WINDOW_FOCUS_LOST:
			Fingers.clear(); SDL_zeroa(Pressed); DpadSector = SEC_NONE; MouseFinger = false;
			return false;
		}
	return false;
	}

/* ------------------------------------------------------------ drawing --- */

void DrawIcon(int iIcon, float cx, float cy, float sz, FeColor c)
	{
	float h = sz / 2, lw = SDL_max(2.0f, sz * 0.14f);
	switch (iIcon)
		{
		case I_ARROW_UP: G.FillPolygon({ { cx, cy - h }, { cx + h, cy + h * 0.6f }, { cx - h, cy + h * 0.6f } }, { c }); break;
		case I_ARROW_DOWN: G.FillPolygon({ { cx, cy + h }, { cx - h, cy - h * 0.6f }, { cx + h, cy - h * 0.6f } }, { c }); break;
		case I_ARROW_LEFT: G.FillPolygon({ { cx - h, cy }, { cx + h * 0.6f, cy - h }, { cx + h * 0.6f, cy + h } }, { c }); break;
		case I_ARROW_RIGHT: G.FillPolygon({ { cx + h, cy }, { cx - h * 0.6f, cy + h }, { cx - h * 0.6f, cy - h } }, { c }); break;
		case I_STOP: G.FillRound(FeRect(cx - h * 0.62f, cy - h * 0.62f, h * 1.24f, h * 1.24f), h * 0.18f, c); break;
		case I_JUMP:
			G.FillPolygon({ { cx, cy - h }, { cx + h * 0.85f, cy - h * 0.05f }, { cx - h * 0.85f, cy - h * 0.05f } }, { c });
			G.FillRound(FeRect(cx - lw * 0.75f, cy - h * 0.2f, lw * 1.5f, h * 1.15f), lw * 0.5f, c);
			break;
		case I_THROW:
			/* rising curve with arrow head (top right) */
			G.Line(cx - h * 0.85f, cy + h * 0.75f, cx - h * 0.35f, cy - h * 0.05f, lw, c);
			G.Line(cx - h * 0.35f, cy - h * 0.05f, cx + h * 0.35f, cy - h * 0.45f, lw, c);
			G.FillPolygon({ { cx + h * 0.95f, cy - h * 0.7f }, { cx + h * 0.15f, cy - h * 0.85f }, { cx + h * 0.5f, cy - h * 0.05f } }, { c });
			break;
		case I_DIG:
			/* shovel: handle, blade, ground */
			G.Line(cx, cy - h, cx, cy - h * 0.05f, lw, c);
			G.Line(cx - h * 0.35f, cy - h, cx + h * 0.35f, cy - h, lw, c);
			G.FillPolygon({ { cx, cy + h * 0.75f }, { cx - h * 0.5f, cy + h * 0.15f }, { cx - h * 0.5f, cy - h * 0.15f },
			                { cx + h * 0.5f, cy - h * 0.15f }, { cx + h * 0.5f, cy + h * 0.15f } }, { c });
			break;
		case I_STAR:
			G.FillPolygon({ { cx, cy }, { cx, cy - h }, { cx + h * 0.28f, cy - h * 0.28f }, { cx + h, cy }, { cx + h * 0.28f, cy + h * 0.28f },
			                { cx, cy + h }, { cx - h * 0.28f, cy + h * 0.28f }, { cx - h, cy }, { cx - h * 0.28f, cy - h * 0.28f }, { cx, cy - h } }, { c });
			break;
		case I_PAUSE:
			G.FillRound(FeRect(cx - h * 0.55f, cy - h * 0.7f, h * 0.38f, h * 1.4f), h * 0.12f, c);
			G.FillRound(FeRect(cx + h * 0.17f, cy - h * 0.7f, h * 0.38f, h * 1.4f), h * 0.12f, c);
			break;
		case I_MENU:
			for (int i = -1; i <= 1; i++) G.FillRound(FeRect(cx - h * 0.75f, cy + i * h * 0.5f - lw / 2, h * 1.5f, lw), lw / 2, c);
			break;
		case I_CHEV_L:
			G.Line(cx + h * 0.3f, cy - h * 0.65f, cx - h * 0.35f, cy, lw, c);
			G.Line(cx - h * 0.35f, cy, cx + h * 0.3f, cy + h * 0.65f, lw, c);
			break;
		case I_CHEV_R:
			G.Line(cx - h * 0.3f, cy - h * 0.65f, cx + h * 0.35f, cy, lw, c);
			G.Line(cx + h * 0.35f, cy, cx - h * 0.3f, cy + h * 0.65f, lw, c);
			break;
		case I_CHECK:
			G.Line(cx - h * 0.6f, cy + h * 0.05f, cx - h * 0.15f, cy + h * 0.5f, lw, c);
			G.Line(cx - h * 0.15f, cy + h * 0.5f, cx + h * 0.65f, cy - h * 0.5f, lw, c);
			break;
		case I_BACK:
			G.Line(cx - h * 0.6f, cy - h * 0.6f, cx + h * 0.6f, cy + h * 0.6f, lw, c);
			G.Line(cx + h * 0.6f, cy - h * 0.6f, cx - h * 0.6f, cy + h * 0.6f, lw, c);
			break;
		}
	}

bool IsDown(int iCtl) { return Pressed[iCtl] > 0 || SDL_GetTicks() < FlashUntil[iCtl]; }

void DrawRound(const Control &c, int iIcon, const std::string &sLabel)
	{
	bool fDown = IsDown(c.Id);
	FeRect r = c.Rect;
	FeColor cIcon;
	if (fDown)
		{
		G.FillRound(r, c.R, FeAlpha(ColGold, 0.92f), FeAlpha(ColGold2, 0.92f));
		cIcon = ColInk;
		}
	else
		{
		G.FillRound(r, c.R, FeRGB(0x2C1D14, 0.46f), FeRGB(0x1A110C, 0.58f));
		G.StrokeRound(r, c.R, 1.5f, FeRGB(0xF4BE52, 0.55f));
		cIcon = FeAlpha(ColCream, 0.92f);
		}
	float fFont = SDL_max(10.0f, c.R * 0.30f);
	bool fLabel = !sLabel.empty() && c.R >= 22;
	float iy = fLabel ? c.CY - c.R * 0.16f : c.CY;
	DrawIcon(iIcon, c.CX, iy, c.R * (fLabel ? 0.66f : 0.85f), cIcon);
	if (fLabel) G.Text(fFont, c.CX, c.CY + c.R * 0.30f, sLabel, cIcon, FE_CENTER);
	}

void DrawPill(const Control &c, int iIcon, const std::string &sLabel, bool fPrimary = false)
	{
	bool fDown = IsDown(c.Id);
	const FeRect &r = c.Rect;
	float rad = SDL_min(r.h / 2, 14.0f);
	FeColor cText;
	if (fPrimary || fDown)
		{
		FeColor a = ColGold, b = ColGold2;
		if (fDown) { a = FeMix(a, b, 0.6f); b = FeMix(b, FeRGB(0x000000), 0.2f); }
		G.FillRound(r, rad, a, b);
		cText = ColInk;
		}
	else
		{
		G.FillRound(r, rad, FeRGB(0x2C1D14, 0.55f), FeRGB(0x1A110C, 0.66f));
		G.StrokeRound(r, rad, 1.2f, FeRGB(0xF4BE52, 0.5f));
		cText = FeAlpha(ColCream, 0.95f);
		}
	float fFont = SDL_max(12.0f, r.h * 0.40f);
	float isz = r.h * 0.5f;
	float tw = sLabel.empty() ? 0 : G.TextWidth(fFont, sLabel);
	float gap = (iIcon && !sLabel.empty()) ? r.h * 0.18f : 0;
	float total = tw + (iIcon ? isz + gap : 0);
	float x = r.CX() - total / 2;
	if (iIcon) { DrawIcon(iIcon, x + isz / 2, r.CY(), isz, cText); x += isz + gap; }
	if (!sLabel.empty()) G.Text(fFont, x, r.CY() - G.LineHeight(fFont) / 2, sLabel, cText, FE_LEFT, r.w);
	}

void DrawDpad(const Control &c)
	{
	FeRect r = c.Rect;
	G.FillRound(r, c.R, FeRGB(0x2C1D14, 0.40f), FeRGB(0x1A110C, 0.52f));
	G.StrokeRound(r, c.R, 1.5f, FeRGB(0xF4BE52, 0.50f));
	int iSec = DpadSector;
	if (iSec == SEC_NONE && SDL_GetTicks() < DpadFlashUntil) iSec = DpadFlashSector;
	if (iSec != SEC_NONE)
		{
		/* highlighted wedge */
		std::vector<SDL_FPoint> pts;
		pts.push_back({ c.CX, c.CY });
		float a0 = iSec * 90.0f - 45.0f;
		for (int i = 0; i <= 12; i++)
			{
			float a = (a0 + i * 90.0f / 12) * SDL_PI_F / 180.0f;
			pts.push_back({ c.CX + SDL_cosf(a) * c.R * 0.97f, c.CY - SDL_sinf(a) * c.R * 0.97f });
			}
		G.FillPolygon(pts, { FeAlpha(ColGold, 0.55f) });
		}
	/* centre */
	G.FillCircle(c.CX, c.CY, c.R * 0.22f, FeRGB(0x000000, 0.22f));
	G.StrokeRound(FeRect(c.CX - c.R * 0.22f, c.CY - c.R * 0.22f, c.R * 0.44f, c.R * 0.44f), c.R * 0.22f, 1.0f, FeRGB(0xF4BE52, 0.30f));
	static const int icons[4] = { I_ARROW_RIGHT, I_JUMP, I_ARROW_LEFT, I_STOP };
	for (int s = 0; s < 4; s++)
		{
		float a = s * 90.0f * SDL_PI_F / 180.0f;
		float x = c.CX + SDL_cosf(a) * c.R * 0.62f, y = c.CY - SDL_sinf(a) * c.R * 0.62f;
		FeColor col = (s == iSec) ? ColInk : FeAlpha(ColCream, 0.9f);
		DrawIcon(icons[s], x, y, c.R * (s == SEC_DOWN ? 0.24f : 0.30f), col);
		}
	}

void DrawPanel(const PortTouchGameState &st)
	{
	const Control *pRes = Find(C_RESUME), *pQuit = Find(C_QUIT);
	if (!pRes || !pQuit) return;
	float u = Unit(LayoutW, LayoutH);
	G.FillRect(FeRect(0, 0, G.W, G.H), FeRGB(0x000000, 0.45f));
	FeRect pr(pRes->Rect.x - 16 * u, pRes->Rect.y - 96 * u, pQuit->Rect.Right() - pRes->Rect.x + 32 * u, pRes->Rect.h + 96 * u + 18 * u);
	G.Shadow(FeRect(pr.x, pr.y + 8 * u, pr.w, pr.h), 18 * u, 26 * u, FeRGB(0x000000, 0.45f));
	G.FillRound(pr, 18 * u, FeRGB(0x34231A), FeRGB(0x1F150F));
	G.StrokeRound(pr, 18 * u, 1.0f, FeRGB(0xF4BE52, 0.25f));
	float ty = pr.y + 18 * u;
	G.Text(24 * u, pr.CX(), ty, st.English ? "Game paused" : "Spiel angehalten", ColGold, FE_CENTER);
	G.Text(15 * u, pr.CX(), ty + 36 * u, st.English ? "Continue or end this round?" : "Weiterspielen oder Runde beenden?", FeAlpha(ColCream, 0.85f), FE_CENTER);
	DrawPill(*pRes, I_NONE, st.English ? "Continue" : "Weiter");
	DrawPill(*pQuit, I_NONE, st.English ? "End round" : "Beenden", true);
	}

/* network lobby: scenario, participants, own addresses, start/cancel */
void DrawLobby(const PortTouchGameState &st)
	{
	const Control *pCancel = Find(C_LOBBYCANCEL), *pStart = Find(C_LOBBYSTART);
	if (!pCancel) return;
	bool fEn = st.English;
	float u = Unit(LayoutW, LayoutH);
	float fRight = (pStart ? pStart : pCancel)->Rect.Right(), fHead = (st.Lobby ? 112 : 74) * u;
	FeRect pr(pCancel->Rect.x - 16 * u, pCancel->Rect.y - fHead, fRight - pCancel->Rect.x + 32 * u, pCancel->Rect.h + fHead + 16 * u);
	G.Shadow(FeRect(pr.x, pr.y + 8 * u, pr.w, pr.h), 18 * u, 26 * u, FeRGB(0x000000, 0.45f));
	G.FillRound(pr, 18 * u, FeRGB(0x34231A), FeRGB(0x1F150F));
	G.StrokeRound(pr, 18 * u, 1.0f, FeRGB(0xF4BE52, 0.25f));
	float x = pr.CX(), y = pr.y + 14 * u, w = pr.w - 32 * u;
	G.Text(20 * u, x, y, st.LobbyTitle.empty() ? "Lobby" : st.LobbyTitle, ColGold, FE_CENTER, w);
	y += 30 * u;
	if (st.LobbyWait)
		G.Text(14 * u, x, y, fEn ? "Joined. Waiting for the host to start the round." : "Beigetreten. Warten, bis der Host die Runde startet.", FeAlpha(ColCream, 0.9f), FE_CENTER, w);
	else
		{
		std::string s = fEn ? "Participants (" : "Teilnehmer (";
		s += std::to_string(st.LobbyNames.size()) + "): ";
		for (size_t i = 0; i < st.LobbyNames.size(); i++) s += (i ? ", " : "") + st.LobbyNames[i];
		G.Text(14 * u, x, y, s, FeAlpha(ColCream, 0.95f), FE_CENTER, w);
		static std::string sAddr; static Uint64 iNext = 0;
		if (SDL_GetTicks() >= iNext)
			{
			char sz[4][64]; int n = PortLocalAddresses(sz, 4);
			sAddr.clear();
			for (int i = 0; i < n; i++) sAddr += (i ? ", " : "") + std::string(sz[i]);
			iNext = SDL_GetTicks() + 5000;
			}
		y += 22 * u;
		G.Text(13 * u, x, y, sAddr.empty() ? std::string(fEn ? "No network connection found" : "Keine Netzwerkverbindung gefunden")
			: (fEn ? "Address of this game: " : "Adresse dieses Spiels: ") + sAddr, FeAlpha(ColCream, 0.65f), FE_CENTER, w);
		}
	DrawPill(*pCancel, I_NONE, fEn ? "Cancel" : "Abbrechen");
	if (pStart) DrawPill(*pStart, I_NONE, fEn ? "Start round" : "Runde starten", true);
	}

void DrawControls(SDL_Window *pWin, const PortTouchGameState &st)
	{
	Layout(pWin, st);
	if (st.Lobby || st.LobbyWait) { DrawLobby(st); return; }
	if (st.HoldAbort) { DrawPanel(st); return; }
	bool fEn = st.English, fMenu = st.Menu;
	for (const Control &c : Controls)
		switch (c.Id)
			{
			case C_DPAD: DrawDpad(c); break;
			case C_JUMP: DrawRound(c, fMenu ? I_ARROW_UP : I_JUMP, fMenu ? "" : (fEn ? "Jump" : "Springen")); break;
			case C_THROW: DrawRound(c, fMenu ? I_CHECK : I_THROW, fMenu ? "OK" : (fEn ? "Throw" : "Werfen")); break;
			case C_DIG: DrawRound(c, fMenu ? I_BACK : I_DIG, fMenu ? (fEn ? "Back" : "Zur\xc3\xbc" "ck") : (fEn ? "Dig" : "Graben")); break;
			case C_SPECIAL: DrawRound(c, I_STAR, ""); break;
			case C_SPECIAL2: DrawPill(c, I_STAR, "2"); break;
			case C_CURL: DrawPill(c, I_CHEV_L, ""); break;
			case C_CURT: DrawPill(c, I_NONE, "Clonk"); break;
			case C_CURR: DrawPill(c, I_CHEV_R, ""); break;
			case C_PMENU: DrawPill(c, I_NONE, fEn ? "Menu" : "Men\xc3\xbc"); break;
			case C_PAUSE: DrawPill(c, I_PAUSE, ""); break;
			case C_CHAT: DrawPill(c, I_NONE, st.TypeIn ? (fEn ? "Cancel" : "Abbruch") : "Chat"); break;
			case C_QUIT: DrawPill(c, I_NONE, fEn ? "Continue" : "Weiter", true); break;
			}
	}

void OverlayHook(HWND hWnd, SDL_Renderer *pRenderer)
	{
	SDL_Window *pWin = PortGetSDLWindow(hWnd);
	if (!pWin || hWnd != PortTouchGameWindow()) return;
	/* scripted tests also drive the game (started without the menu) */
	int iW = 0, iH = 0; SDL_GetWindowSize(pWin, &iW, &iH);
	FeScriptSetWindow(SDL_GetWindowID(pWin), iW, iH);
	FeScriptStart();
	PortTouchGameState st;
	bool fGame = PortTouchGameGetState(st);
	/* on-screen keyboard for the message line (TypeIn) of the running round */
	if (PortTextInputIsOnScreenKeyboard())
		{
		bool fTyping = fGame && st.TypeIn && !st.HoldAbort && !st.HoldGameOver;
		if (fTyping != SDL_TextInputActive(pWin))
			{
			SDL_Rect ra = { 0, iH - iH / 10, iW, iH / 10 }; /* message line sits at the bottom of the game image */
			PortTextInputSet(pWin, fTyping, &ra);
			}
		}
	bool fDraw = fGame && (Visible || st.Lobby || st.LobbyWait) && TouchMode != M_OFF;
	if (!fDraw && ShotName.empty()) return;
	if (G.R != pRenderer || G.Win != pWin) { G.Clear(); if (!G.Init(pWin, pRenderer)) return; }
	/* like FeGfx::BeginFrame, but keep the game image */
	SDL_SetRenderLogicalPresentation(pRenderer, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
	SDL_SetRenderViewport(pRenderer, nullptr);
	SDL_SetRenderScale(pRenderer, 1, 1);
	SDL_SetRenderClipRect(pRenderer, nullptr);
	SDL_SetRenderDrawBlendMode(pRenderer, SDL_BLENDMODE_BLEND);
	int iPW = 0, iPH = 0;
	SDL_GetRenderOutputSize(pRenderer, &iPW, &iPH);
	G.D = (iW > 0 && iPW > 0) ? (float) iPW / iW : 1.0f;
	G.W = iPW / G.D; G.H = iPH / G.D;
	if (fDraw) DrawControls(pWin, st);
	if (!ShotName.empty())
		{
		const char *szDir = SDL_getenv("OPENPLANET_SHOT_DIR");
		std::string sPath = std::string(szDir && *szDir ? szDir : ".") + "/" + ShotName + ".png";
		if (!G.SaveShot(sPath.c_str())) SDL_Log("touch: screenshot %s failed: %s", sPath.c_str(), SDL_GetError());
		ShotName.clear();
		}
	}

} // namespace

void PortTouchHudInsets(int iViewX, int iViewWdt, bool fMenu, int &rLeft, int &rRight)
	{
	rLeft = rRight = 0;
	HWND hGame = PortTouchGameWindow();
	const Control *pPad = Find(C_DPAD), *pThrow = Find(C_THROW);
	if (!Visible || TouchMode == M_OFF || !hGame || !pPad || !pThrow) return;
	float fRight = pThrow->Rect.x;
	if (fMenu) for (int id : { C_CURL, C_SPECIAL2 }) if (const Control *c = Find(id)) fRight = SDL_min(fRight, c->Rect.x);
	int l = 0, r = 0, y = 0;
	if (!PortWindowToGame(hGame, pPad->Rect.Right(), pPad->CY, l, y) || !PortWindowToGame(hGame, fRight, pThrow->CY, r, y)) return;
	/* only the part inside this viewport; keep room for a menu */
	rLeft = SDL_max(0, l + 4 - iViewX); rRight = SDL_max(0, iViewX + iViewWdt - r + 4);
	if (rLeft + rRight > iViewWdt - 100) rLeft = rRight = 0;
	}

void PortTouchControlsInit()
	{
	static bool fInit = false;
	if (fInit) return;
	fInit = true;
	const char *sz = SDL_getenv("OPENPLANET_TOUCH_UI");
	std::string s = sz ? sz : "";
	if (s == "1" || s == "on") TouchMode = M_ON;
	else if (s == "0" || s == "off") TouchMode = M_OFF;
	else if (s == "mouse") TouchMode = M_MOUSE;
	else TouchMode = M_AUTO;
#if defined(SDL_PLATFORM_IOS) || defined(SDL_PLATFORM_ANDROID)
	Visible = TouchMode != M_OFF;
#else
	Visible = TouchMode == M_ON || TouchMode == M_MOUSE;
#endif
	SDL_zeroa(Pressed); SDL_zeroa(FlashUntil);
	PortSetEventFilter(EventFilter);
	PortSetOverlayHook(OverlayHook);
	}
