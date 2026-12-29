/* OpenPlanet Engine - scripted input for automated tests of menu and game
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE. */

#include "FeScript.h"

#include <atomic>
#include <deque>
#include <fstream>
#include <mutex>
#include <sstream>
#include <vector>

static std::atomic<bool> ScriptRunning(false);
static std::atomic<Uint32> ScriptWindowID(0);
static std::atomic<int> ScriptWindowW(1280), ScriptWindowH(720);
static Uint32 ShotEventType = 0;

Uint32 FeScriptShotEvent()
	{
	if (!ShotEventType) ShotEventType = SDL_RegisterEvents(1);
	return ShotEventType;
	}

bool FeScriptActive() { return ScriptRunning; }

static Uint32 ResizeEventType = 0;

bool FeScriptHandleEvent(const SDL_Event &ev)
	{
	if (!ResizeEventType || ev.type != ResizeEventType) return false;
	if (SDL_Window *pWin = SDL_GetWindowFromID(ScriptWindowID))
		{
		if (SDL_GetWindowFlags(pWin) & SDL_WINDOW_FULLSCREEN) SDL_SetWindowFullscreen(pWin, false);
		SDL_SetWindowSize(pWin, ev.user.code, (int) (intptr_t) ev.user.data1);
		SDL_SyncWindow(pWin);
		}
	return true;
	}

static std::mutex FileAnswerMutex;
static std::deque<std::string> FileAnswers;

bool FeScriptTakeFileAnswer(std::string &rPath)
	{
	std::lock_guard<std::mutex> lock(FileAnswerMutex);
	if (FileAnswers.empty()) return false;
	rPath = FileAnswers.front(); FileAnswers.pop_front();
	return true;
	}

void FeScriptSetWindow(Uint32 idWindow, int iWdt, int iHgt)
	{
	ScriptWindowID = idWindow;
	if (iWdt > 0 && iHgt > 0) { ScriptWindowW = iWdt; ScriptWindowH = iHgt; }
	}

static void Push(SDL_Event &ev)
	{
	ev.common.timestamp = SDL_GetTicksNS();
	SDL_PushEvent(&ev);
	}

static void Mouse(Uint32 type, float x, float y, Uint8 button)
	{
	SDL_Event ev; SDL_zero(ev);
	ev.type = type;
	if (type == SDL_EVENT_MOUSE_MOTION)
		{
		ev.motion.windowID = ScriptWindowID; ev.motion.which = 1;
		ev.motion.x = x; ev.motion.y = y;
		}
	else
		{
		ev.button.windowID = ScriptWindowID; ev.button.which = 1;
		ev.button.button = button; ev.button.down = type == SDL_EVENT_MOUSE_BUTTON_DOWN;
		ev.button.clicks = 1; ev.button.x = x; ev.button.y = y;
		}
	Push(ev);
	}

static void Finger(Uint32 type, float x, float y, SDL_FingerID id = 1)
	{
	SDL_Event ev; SDL_zero(ev);
	ev.type = type;
	ev.tfinger.touchID = 1; ev.tfinger.fingerID = id;
	ev.tfinger.x = x / SDL_max(1, (int) ScriptWindowW); ev.tfinger.y = y / SDL_max(1, (int) ScriptWindowH);
	ev.tfinger.pressure = type == SDL_EVENT_FINGER_UP ? 0.0f : 1.0f;
	ev.tfinger.windowID = ScriptWindowID;
	Push(ev);
	}

static void Key(const std::string &sName, bool fDown)
	{
	SDL_Keycode key = SDL_GetKeyFromName(sName.c_str());
	if (key == SDLK_UNKNOWN) { SDL_Log("script: unknown key '%s'", sName.c_str()); return; }
	SDL_Event ev; SDL_zero(ev);
	ev.type = fDown ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
	ev.key.windowID = ScriptWindowID;
	ev.key.key = key;
	ev.key.scancode = SDL_GetScancodeFromKey(key, nullptr);
	ev.key.down = fDown;
	Push(ev);
	}

static void Pad(const std::string &sName)
	{
	SDL_GamepadButton b = SDL_GetGamepadButtonFromString(sName.c_str());
	if (sName == "a") b = SDL_GAMEPAD_BUTTON_SOUTH;
	else if (sName == "b") b = SDL_GAMEPAD_BUTTON_EAST;
	else if (sName == "x") b = SDL_GAMEPAD_BUTTON_WEST;
	else if (sName == "y") b = SDL_GAMEPAD_BUTTON_NORTH;
	if (b == SDL_GAMEPAD_BUTTON_INVALID) { SDL_Log("script: unknown pad button '%s'", sName.c_str()); return; }
	for (int i = 0; i < 2; i++)
		{
		SDL_Event ev; SDL_zero(ev);
		ev.type = i ? SDL_EVENT_GAMEPAD_BUTTON_UP : SDL_EVENT_GAMEPAD_BUTTON_DOWN;
		ev.gbutton.which = 0; ev.gbutton.button = (Uint8) b; ev.gbutton.down = !i;
		Push(ev);
		SDL_Delay(50);
		}
	}

static int SDLCALL ScriptThread(void *pData)
	{
	std::vector<std::string> *pCmds = (std::vector<std::string> *) pData;
	for (const std::string &sCmd : *pCmds)
		{
		std::istringstream is(sCmd);
		std::string op; is >> op;
		if (op.empty()) continue;
		float a = 0, b = 0, c = 0, d = 0;
		if (op == "wait") { int ms = 0; is >> ms; SDL_Delay(ms); }
		else if (op == "click" || op == "rclick")
			{
			is >> a >> b;
			Uint8 btn = op == "click" ? SDL_BUTTON_LEFT : SDL_BUTTON_RIGHT;
			Mouse(SDL_EVENT_MOUSE_MOTION, a, b, 0); SDL_Delay(40);
			Mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, a, b, btn); SDL_Delay(60);
			Mouse(SDL_EVENT_MOUSE_BUTTON_UP, a, b, btn); SDL_Delay(40);
			}
		else if (op == "move") { is >> a >> b; Mouse(SDL_EVENT_MOUSE_MOTION, a, b, 0); }
		else if (op == "mdown" || op == "mup")
			{
			std::string r; is >> a >> b >> r;
			Uint8 btn = r == "r" ? SDL_BUTTON_RIGHT : SDL_BUTTON_LEFT;
			Mouse(SDL_EVENT_MOUSE_MOTION, a, b, 0); SDL_Delay(40);
			Mouse(op == "mdown" ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP, a, b, btn); SDL_Delay(40);
			}
		else if (op == "drag")
			{
			int ms = 400; is >> a >> b >> c >> d >> ms;
			int n = SDL_max(2, ms / 30);
			Mouse(SDL_EVENT_MOUSE_MOTION, a, b, 0); SDL_Delay(60);
			Mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, a, b, SDL_BUTTON_LEFT); SDL_Delay(60);
			for (int i = 1; i <= n; i++)
				{
				float t = (float) i / n;
				Mouse(SDL_EVENT_MOUSE_MOTION, a + (c - a) * t, b + (d - b) * t, 0);
				SDL_Delay(30);
				}
			SDL_Delay(60);
			Mouse(SDL_EVENT_MOUSE_BUTTON_UP, c, d, SDL_BUTTON_LEFT); SDL_Delay(40);
			}
		else if (op == "fileanswer")
			{
			std::string s; std::getline(is, s);
			if (!s.empty() && s[0] == ' ') s.erase(0, 1);
			if (s == "none") s.clear();
			std::lock_guard<std::mutex> lock(FileAnswerMutex);
			FileAnswers.push_back(s);
			}
		else if (op == "tap")
			{
			is >> a >> b;
			Finger(SDL_EVENT_FINGER_DOWN, a, b); SDL_Delay(70);
			Finger(SDL_EVENT_FINGER_UP, a, b); SDL_Delay(40);
			}
		else if (op == "hold")
			{
			int ms = 800; is >> a >> b >> ms;
			Finger(SDL_EVENT_FINGER_DOWN, a, b); SDL_Delay(ms);
			Finger(SDL_EVENT_FINGER_UP, a, b); SDL_Delay(40);
			}
		else if (op == "fdown" || op == "fmove" || op == "fup")
			{
			int id = 1; is >> id >> a >> b;
			Finger(op == "fdown" ? SDL_EVENT_FINGER_DOWN : op == "fmove" ? SDL_EVENT_FINGER_MOTION : SDL_EVENT_FINGER_UP,
			       a, b, (SDL_FingerID) id);
			SDL_Delay(20);
			}
		else if (op == "swipe")
			{
			int ms = 300; is >> a >> b >> c >> d >> ms;
			int n = SDL_max(2, ms / 16);
			Finger(SDL_EVENT_FINGER_DOWN, a, b); SDL_Delay(16);
			for (int i = 1; i <= n; i++)
				{
				float t = (float) i / n;
				Finger(SDL_EVENT_FINGER_MOTION, a + (c - a) * t, b + (d - b) * t);
				SDL_Delay(16);
				}
			Finger(SDL_EVENT_FINGER_UP, c, d); SDL_Delay(40);
			}
		else if (op == "wheel")
			{
			is >> a >> b >> c;
			Mouse(SDL_EVENT_MOUSE_MOTION, a, b, 0); SDL_Delay(20);
			SDL_Event ev; SDL_zero(ev);
			ev.type = SDL_EVENT_MOUSE_WHEEL;
			ev.wheel.windowID = ScriptWindowID; ev.wheel.which = 1;
			ev.wheel.y = c; ev.wheel.mouse_x = a; ev.wheel.mouse_y = b;
			Push(ev);
			SDL_Delay(40);
			}
		else if (op == "key")
			{
			std::string k; std::getline(is >> std::ws, k); /* names with spaces: "AC Back", "Left Shift" */
			while (!k.empty() && k.back() == ' ') k.pop_back();
			Key(k, true); SDL_Delay(60); Key(k, false); SDL_Delay(40);
			}
		else if (op == "keydown" || op == "keyup")
			{
			std::string k; std::getline(is >> std::ws, k);
			while (!k.empty() && k.back() == ' ') k.pop_back();
			Key(k, op == "keydown"); SDL_Delay(40);
			}
		else if (op == "text")
			{
			std::string s; std::getline(is, s);
			if (!s.empty() && s[0] == ' ') s.erase(0, 1);
			SDL_Event ev; SDL_zero(ev);
			ev.type = SDL_EVENT_TEXT_INPUT;
			ev.text.windowID = ScriptWindowID;
			ev.text.text = SDL_strdup(s.c_str()); /* intentionally kept: events may be read late */
			Push(ev);
			SDL_Delay(40);
			}
		else if (op == "pad") { std::string s; is >> s; Pad(s); }
		else if (op == "shot")
			{
			std::string s; is >> s;
			SDL_Event ev; SDL_zero(ev);
			ev.type = FeScriptShotEvent();
			ev.user.data1 = SDL_strdup(s.c_str());
			Push(ev);
			SDL_Delay(50);
			}
		else if (op == "resize")
			{
			int w = 0, h = 0; is >> w >> h;
			if (w > 0 && h > 0)
				{
				SDL_Event ev; SDL_zero(ev);
				ev.type = ResizeEventType;
				ev.user.code = w; ev.user.data1 = (void *) (intptr_t) h;
				Push(ev);
				ScriptWindowW = w; ScriptWindowH = h;
				}
			SDL_Delay(100);
			}
		else if (op == "log") { std::string s; std::getline(is, s); SDL_Log("script:%s", s.c_str()); }
		else if (op == "quit") { SDL_Event ev; SDL_zero(ev); ev.type = SDL_EVENT_QUIT; Push(ev); }
		else SDL_Log("script: unknown command '%s'", op.c_str());
		}
	ScriptRunning = false;
	return 0;
	}

void FeScriptStart()
	{
	static bool fStarted = false;
	if (fStarted) return;
	fStarted = true;
	const char *szScript = SDL_getenv("OPENPLANET_MENU_SCRIPT");
	if (!szScript || !*szScript) return;
	std::string sText;
	if (szScript[0] == '@')
		{
		std::ifstream f(szScript + 1);
		std::stringstream ss; ss << f.rdbuf();
		sText = ss.str();
		for (char &ch : sText) if (ch == '\n' || ch == '\r') ch = ';';
		}
	else sText = szScript;
	static std::vector<std::string> *pCmds = new std::vector<std::string>; /* used by the thread until the program ends */
	std::string sCur;
	for (char ch : sText)
		{
		if (ch == ';') { pCmds->push_back(sCur); sCur.clear(); }
		else sCur += ch;
		}
	pCmds->push_back(sCur);
	FeScriptShotEvent();
	if (!ResizeEventType) ResizeEventType = SDL_RegisterEvents(1);
	ScriptRunning = true;
	SDL_Thread *pThread = SDL_CreateThread(ScriptThread, "MenuScript", pCmds);
	if (pThread) SDL_DetachThread(pThread);
	else ScriptRunning = false;
	}
