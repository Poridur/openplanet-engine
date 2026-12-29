/* OpenPlanet Engine - Win32 message emulation on top of SDL3.
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE. */
#include <PlatformMessages.h>
#include <PortContracts.h>
#include <PlatformInput.h>
#include <AppLifecycle.h>
#include <PlatformThread.h>
#include <PlatformSocket.h>
#include <SDL3/SDL.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace
	{
	/* SendMessage from another thread (network host thread): like Win32 the
	   message is handled by the main thread while the sender waits. */
	struct SyncCall
		{
		enum { Pending, Running, Done, Abandoned };
		std::atomic<int> State{Pending};
		LRESULT Result = 0;
		std::mutex Mutex;
		std::condition_variable Cond;
		void Finish(int iState) { { std::lock_guard<std::mutex> l(Mutex); State = iState; } Cond.notify_all(); }
		};
	struct QueuedMessage { HWND hWnd; UINT uMsg; WPARAM wParam; LPARAM lParam; std::shared_ptr<SyncCall> pSync; };
	const std::thread::id MainThreadId = std::this_thread::get_id(); /* static init runs on the main thread */

	/* port: never destroyed - used from static destructors and threads during exit */
std::mutex &QueueMutex_() { static std::mutex *p = new std::mutex; return *p; }
	/* port: never destroyed - used from static destructors and threads during exit */
std::deque<QueuedMessage> &Queue_() { static std::deque<QueuedMessage> *p = new std::deque<QueuedMessage>; return *p; }
	/* port: never destroyed - used from static destructors and threads during exit */
std::map<HWND, WNDPROC> &WndProcs_() { static std::map<HWND, WNDPROC> *p = new std::map<HWND, WNDPROC>; return *p; }
	HWND InputWindow = nullptr;
	bool QuitPosted = false;
	bool SystemQuit = false;
	int KeyLetter = 0;
	bool KeyRepeat = false;
	Uint32 WakeEventType = 0;
	PortEventFilterFn EventFilter = nullptr;

	typedef std::pair<HWND, UINT_PTR> TimerKey;
	struct TimerEntry { SDL_TimerID id; TimerKey *pKey; };
	std::map<TimerKey, TimerEntry> Timers;

	LRESULT Dispatch(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
		{
		auto it = WndProcs_().find(hWnd);
		if (it == WndProcs_().end() || !it->second) return 0;
		return it->second(hWnd, uMsg, wParam, lParam);
		}

	void WakeMainThread()
		{
		if (!WakeEventType) return;
		SDL_Event ev; SDL_zero(ev);
		ev.type = WakeEventType;
		SDL_PushEvent(&ev);
		}

	WPARAM MouseKeyState()
		{
		WPARAM w = 0;
		SDL_MouseButtonFlags b = SDL_GetMouseState(nullptr, nullptr);
		if (b & SDL_BUTTON_LMASK) w |= MK_LBUTTON;
		if (b & SDL_BUTTON_RMASK) w |= MK_RBUTTON;
		SDL_Keymod m = SDL_GetModState();
		if (m & SDL_KMOD_SHIFT) w |= MK_SHIFT;
		if (m & SDL_KMOD_CTRL) w |= MK_CONTROL;
		return w;
		}

	LPARAM MousePos(float fX, float fY)
		{
		int gx = 0, gy = 0;
		if (!PortWindowToGame(InputWindow, fX, fY, gx, gy)) { gx = (int)fX; gy = (int)fY; }
		return (LPARAM)MAKELONG(gx, gy);
		}

	/* UTF-8 text input -> cp1252 bytes (the engine and its fonts are cp1252) */
	int Utf8ToCp1252(Uint32 cp)
		{
		if (cp < 0x80 || (cp >= 0xA0 && cp <= 0xFF)) return (int)cp;
		static const struct { Uint32 u; unsigned char c; } map[] = {
			{0x20AC,0x80},{0x201A,0x82},{0x0192,0x83},{0x201E,0x84},{0x2026,0x85},{0x2020,0x86},
			{0x2021,0x87},{0x02C6,0x88},{0x2030,0x89},{0x0160,0x8A},{0x2039,0x8B},{0x0152,0x8C},
			{0x017D,0x8E},{0x2018,0x91},{0x2019,0x92},{0x201C,0x93},{0x201D,0x94},{0x2022,0x95},
			{0x2013,0x96},{0x2014,0x97},{0x02DC,0x98},{0x2122,0x99},{0x0161,0x9A},{0x203A,0x9B},
			{0x0153,0x9C},{0x017E,0x9E},{0x0178,0x9F} };
		for (auto &m : map) if (m.u == cp) return m.c;
		return -1;
		}

	void TranslateText(const char *szUtf8)
		{
		const Uint8 *p = (const Uint8 *)szUtf8;
		while (*p)
			{
			Uint32 cp; int n;
			if (*p < 0x80) { cp = *p; n = 1; }
			else if ((*p & 0xE0) == 0xC0) { cp = *p & 0x1F; n = 2; }
			else if ((*p & 0xF0) == 0xE0) { cp = *p & 0x0F; n = 3; }
			else { cp = *p & 0x07; n = 4; }
			for (int i = 1; i < n; i++) { if (!p[i]) return; cp = (cp << 6) | (p[i] & 0x3F); }
			p += n;
			int c = Utf8ToCp1252(cp);
			if (c > 0) Dispatch(InputWindow, WM_CHAR, (WPARAM)c, 1);
			}
		}

	bool TranslateEvent(const SDL_Event &ev)
		{
		if (EventFilter && ev.type != SDL_EVENT_QUIT && EventFilter(ev)) return true;
		PortInputProcessEvent(&ev);
		HWND w = InputWindow;
		switch (ev.type)
			{
			case SDL_EVENT_QUIT:
				SystemQuit = true;
				Dispatch(w, WM_CLOSE, 0, 0);
				return true;
			case SDL_EVENT_WINDOW_FOCUS_GAINED:
				Dispatch(w, WM_ACTIVATEAPP, TRUE, 0);
				return true;
			case SDL_EVENT_WINDOW_FOCUS_LOST:
				Dispatch(w, WM_ACTIVATEAPP, FALSE, 0);
				return true;
			case SDL_EVENT_KEY_DOWN:
				{
				WORD vk = PortKeyToVK(ev.key);
				if (!vk) return true;
				bool fAlt = (ev.key.mod & SDL_KMOD_ALT) != 0;
				KeyLetter = (ev.key.key >= 'a' && ev.key.key <= 'z') ? (int) ev.key.key - 'a' + 'A' : 0;
				KeyRepeat = ev.key.repeat;
				Dispatch(w, fAlt ? WM_SYSKEYDOWN : WM_KEYDOWN, vk, ev.key.repeat ? 0x40000001 : 1);
				KeyLetter = 0; KeyRepeat = false;
				/* Win32 TranslateMessage also generates WM_CHAR for these keys */
				switch (ev.key.key)
					{
					case SDLK_RETURN: case SDLK_KP_ENTER: Dispatch(w, WM_CHAR, 13, 1); break;
					case SDLK_BACKSPACE: Dispatch(w, WM_CHAR, 8, 1); break;
					case SDLK_TAB: Dispatch(w, WM_CHAR, 9, 1); break;
					case SDLK_ESCAPE: Dispatch(w, WM_CHAR, 27, 1); break;
					default: break;
					}
				return true;
				}
			case SDL_EVENT_KEY_UP:
				{
				WORD vk = PortKeyToVK(ev.key);
				if (vk) Dispatch(w, (ev.key.mod & SDL_KMOD_ALT) ? WM_SYSKEYUP : WM_KEYUP, vk, 0xC0000001);
				return true;
				}
			case SDL_EVENT_TEXT_INPUT:
				TranslateText(ev.text.text);
				return true;
			case SDL_EVENT_MOUSE_MOTION:
				Dispatch(w, WM_MOUSEMOVE, MouseKeyState(), MousePos(ev.motion.x, ev.motion.y));
				return true;
			case SDL_EVENT_MOUSE_BUTTON_DOWN:
			case SDL_EVENT_MOUSE_BUTTON_UP:
				{
				bool fDown = ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
				LPARAM pos = MousePos(ev.button.x, ev.button.y);
				UINT msg = 0;
				if (ev.button.button == SDL_BUTTON_LEFT)
					msg = fDown ? (ev.button.clicks == 2 ? WM_LBUTTONDBLCLK : WM_LBUTTONDOWN) : WM_LBUTTONUP;
				else if (ev.button.button == SDL_BUTTON_RIGHT)
					msg = fDown ? (ev.button.clicks == 2 ? WM_RBUTTONDBLCLK : WM_RBUTTONDOWN) : WM_RBUTTONUP;
				if (msg) Dispatch(w, msg, MouseKeyState(), pos);
				return true;
				}
			default:
				return ev.type == WakeEventType;
			}
		}

	Uint32 SDLCALL TimerCallback(void *pUser, SDL_TimerID, Uint32 iInterval)
		{
		auto *pInfo = (TimerKey *)pUser;
		PostMessage(pInfo->first, WM_TIMER, pInfo->second, 0);
		return iInterval;
		}

	struct MMTimer { LPTIMECALLBACK pProc; DWORD dwUser; UINT id; bool fPeriodic; };
	std::map<UINT, MMTimer *> MMTimers;

	Uint32 SDLCALL MMTimerCallback(void *pUser, SDL_TimerID, Uint32 iInterval)
		{
		auto *t = (MMTimer *)pUser;
		t->pProc(t->id, 0, t->dwUser, 0, 0);
		return t->fPeriodic ? iInterval : 0;
		}
	}

void PortSetEventFilter(PortEventFilterFn fn) { EventFilter = fn; }
PortEventFilterFn PortGetEventFilter() { return EventFilter; }

void PortSetWndProc(HWND hWnd, WNDPROC pProc) { if (pProc) WndProcs_()[hWnd] = pProc; else WndProcs_().erase(hWnd); }
static bool InputCoordConverter(uint32_t, float fX, float fY, int *pX, int *pY)
	{
	return PortWindowToGame(InputWindow, fX, fY, *pX, *pY);
	}

/* the main thread waits for a network peer: keep the window alive, notice a quit (the event stays queued) */
static bool NetAbortCheck()
	{
	if (std::this_thread::get_id() != MainThreadId) return false;
	SDL_PumpEvents();
	return SDL_HasEvent(SDL_EVENT_QUIT);
	}

void PortSetInputWindow(HWND hWnd)
	{
	static bool fInputInit = false;
	if (!fInputInit) PortNetSetAbortCheck(NetAbortCheck);
	if (!fInputInit) { PortInputInit(); PortInputSetCoordConverter(InputCoordConverter); fInputInit = true; }
	InputWindow = hWnd;
	if (!WakeEventType) WakeEventType = SDL_RegisterEvents(1);
	/* port: on touch platforms the on-screen keyboard is shown on demand (AppLifecycle.cpp) */
	if (!PortTextInputIsOnScreenKeyboard())
		if (SDL_Window *pWin = PortGetSDLWindow(hWnd)) SDL_StartTextInput(pWin);
	}

BOOL PostMessage(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
	{
		{
		std::lock_guard<std::mutex> lock(QueueMutex_());
		Queue_().push_back({hWnd, uMsg, wParam, lParam, nullptr});
		}
	WakeMainThread();
	return TRUE;
	}

LRESULT SendMessage(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
	{
	if (std::this_thread::get_id() == MainThreadId) return Dispatch(hWnd, uMsg, wParam, lParam);
	/* port: other thread (C4Network::HostThread passes accepted streams and log
	   lines): queue for the main thread and wait like Win32 does. Gives up only
	   if the sending thread is asked to stop (TerminateThread) before the main
	   thread picked the message up, so a shutdown cannot dead-lock. */
	auto pSync = std::make_shared<SyncCall>();
		{
		std::lock_guard<std::mutex> lock(QueueMutex_());
		Queue_().push_back({hWnd, uMsg, wParam, lParam, pSync});
		}
	WakeMainThread();
	std::unique_lock<std::mutex> lock(pSync->Mutex);
	for (;;)
		{
		int iState = pSync->State;
		if (iState == SyncCall::Done) return pSync->Result;
		if (iState == SyncCall::Abandoned) return 0;
		if (PlatformThreadStopRequested())
			{
			int iExpect = SyncCall::Pending;
			if (pSync->State.compare_exchange_strong(iExpect, SyncCall::Abandoned)) return 0;
			}
		pSync->Cond.wait_for(lock, std::chrono::milliseconds(100));
		}
	}

LRESULT DefWindowProc(HWND, UINT, WPARAM, LPARAM) { return 0; }

void PostQuitMessage(int) { QuitPosted = true; WakeMainThread(); }

int PortKeyLetter() { return KeyLetter; }
bool PortKeyRepeat() { return KeyRepeat; }

bool PortSystemQuitRequested() { return SystemQuit; }

void PortResetMessageLoop()
	{
	QuitPosted = false;
		{
		std::lock_guard<std::mutex> lock(QueueMutex_());
		for (auto &m : Queue_()) if (m.pSync) m.pSync->Finish(SyncCall::Abandoned); /* port: release waiting senders */
		Queue_().clear();
		}
	}

BOOL DestroyWindow(HWND hWnd)
	{
	if (!hWnd) return FALSE;
	Dispatch(hWnd, WM_DESTROY, 0, 0);
	WndProcs_().erase(hWnd);
	for (auto it = Timers.begin(); it != Timers.end();)
		if (it->first.first == hWnd) { SDL_RemoveTimer(it->second.id); delete it->second.pKey; it = Timers.erase(it); } else ++it;
	if (InputWindow == hWnd) InputWindow = nullptr;
	PortDestroyMainWindow(hWnd);
	return TRUE;
	}

int ShowCursor(BOOL fShow)
	{
	if (fShow) SDL_ShowCursor(); else SDL_HideCursor();
	return fShow ? 0 : -1;
	}

HWND SetFocus(HWND hWnd)
	{
	HWND hOld = InputWindow;
	if (SDL_Window *pWin = PortGetSDLWindow(hWnd)) SDL_RaiseWindow(pWin);
	return hOld;
	}

int PortHandleMessage()
	{
	/* 1. posted messages (timers, network threads) */
	QueuedMessage msg;
	bool fHave = false;
		{
		std::lock_guard<std::mutex> lock(QueueMutex_());
		if (!Queue_().empty()) { msg = Queue_().front(); Queue_().pop_front(); fHave = true; }
		}
	if (fHave)
		{
		if (!msg.pSync) { Dispatch(msg.hWnd, msg.uMsg, msg.wParam, msg.lParam); return 1; }
		int iExpect = SyncCall::Pending;
		if (!msg.pSync->State.compare_exchange_strong(iExpect, SyncCall::Running)) return 1; /* sender gave up */
		msg.pSync->Result = Dispatch(msg.hWnd, msg.uMsg, msg.wParam, msg.lParam);
		msg.pSync->Finish(SyncCall::Done);
		return 1;
		}
	if (QuitPosted) return 2;
	/* 2. SDL events */
	SDL_Event ev;
	if (!SDL_PollEvent(&ev)) { PortInputUpdate(SDL_GetTicks()); return 0; } /* long-press timers */
	TranslateEvent(ev);
	return QuitPosted ? 2 : 1;
	}

UINT_PTR SetTimer(HWND hWnd, UINT_PTR nIDEvent, UINT uElapse, void *)
	{
	KillTimer(hWnd, nIDEvent);
	auto *pKey = new TimerKey(hWnd, nIDEvent); /* owned by Timers, freed in KillTimer */
	SDL_TimerID id = SDL_AddTimer(uElapse, TimerCallback, pKey);
	if (!id) { delete pKey; return 0; }
	Timers[*pKey] = {id, pKey};
	return nIDEvent;
	}

BOOL KillTimer(HWND hWnd, UINT_PTR nIDEvent)
	{
	auto it = Timers.find({hWnd, nIDEvent});
	if (it == Timers.end()) return FALSE;
	SDL_RemoveTimer(it->second.id);
	delete it->second.pKey;
	Timers.erase(it);
	return TRUE;
	}

UINT timeBeginPeriod(UINT) { return TIMERR_NOERROR; }
UINT timeEndPeriod(UINT) { return TIMERR_NOERROR; }

UINT timeSetEvent(UINT uDelay, UINT, LPTIMECALLBACK pProc, DWORD dwUser, UINT fuEvent)
	{
	auto *t = new MMTimer{pProc, dwUser, 0, (fuEvent & TIME_PERIODIC) != 0};
	SDL_TimerID id = SDL_AddTimer(uDelay, MMTimerCallback, t);
	if (!id) { delete t; return 0; }
	t->id = (UINT)id;
	MMTimers[t->id] = t;
	return t->id;
	}

UINT timeKillEvent(UINT uTimerID)
	{
	auto it = MMTimers.find(uTimerID);
	if (it == MMTimers.end()) return 1;
	SDL_RemoveTimer((SDL_TimerID)uTimerID);
	delete it->second;
	MMTimers.erase(it);
	return TIMERR_NOERROR;
	}
