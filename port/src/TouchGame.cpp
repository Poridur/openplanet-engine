/* OpenPlanet Engine - engine side of the touch controls (see TouchControls.h)
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE. */
#include <C4Include.h>
#include <PlatformInput.h>
#include <PlatformMessages.h>
#include <PlatformWindow.h>
#include <TouchControls.h>

static C4Player *FirstLocalPlayer() { return Game.Players.GetLocalByIndex(0); }

/* engine texts are cp1252; 0x80..0x9f are rare in names, shown as '?' */
static std::string Utf8(const char *sz)
	{
	std::string s;
	for (; *sz; sz++)
		{
		unsigned char c = (unsigned char) *sz;
		if (c < 0x80) s += (char) c;
		else if (c < 0xa0) s += '?';
		else { s += (char) (0xc0 | c >> 6); s += (char) (0x80 | (c & 0x3f)); }
		}
	return s;
	}

bool PortTouchGameGetState(PortTouchGameState &rState)
	{
	rState = PortTouchGameState();
	rState.English = SEqual(Config.General.Language, "US");
	if (!Application.Fullscreen || !FullScreen.Active) return false;
	rState.InGame = true;
	rState.HoldAbort = FullScreen.HoldAbort != FALSE;
	rState.HoldGameOver = FullScreen.HoldGameOver != FALSE;
	rState.TypeIn = Game.GraphicsSystem.MessageBoard.TypeIn != FALSE;
	if (Game.Network.Lobby || Game.Network.WaitingForLobby)
		{
		rState.Lobby = Game.Network.Lobby != FALSE;
		rState.LobbyWait = !rState.Lobby;
		rState.LobbyTitle = Utf8(Game.ScenarioTitle);
		if (rState.Lobby)
			{
			C4NameList Names;
			Game.Network.StoreClientNames(Names); /* host first */
			for (int cnt = 0; cnt < C4MaxNameList; cnt++)
				if (Names.Name[cnt][0]) rState.LobbyNames.push_back(Utf8(Names.Name[cnt]));
			}
		return true;
		}
	C4Player *pPlr = FirstLocalPlayer();
	rState.HasPlayer = pPlr != NULL;
	rState.Menu = FullScreen.Menu.IsActive() != FALSE;
	if (pPlr)
		{
		if (pPlr->Menu.IsActive()) rState.Menu = true;
		if (pPlr->Cursor && pPlr->Cursor->Menu && pPlr->Cursor->Menu->IsActive()) rState.Menu = true;
		}
	return true;
	}

void PortTouchGameControl(int iControl)
	{
	if (!FullScreen.Active || FullScreen.HoldAbort) return;
	/* fullscreen menu (e.g. player join): same mapping as the keyboard sets in a player menu */
	if (FullScreen.Menu.IsActive())
		{
		int iCom = Control2Com(iControl);
		switch (iCom)
			{
			case COM_Left: case COM_Right: case COM_Up: case COM_Down: case COM_Throw: case COM_Dig:
				FullScreen.Menu.Control(Com2MenuCom(iCom, FullScreen.Menu.IsMultiline()), 0);
				break;
			}
		return;
		}
	PortVirtualButtonPress((PortVButton) iControl);
	}

static void SendKey(WORD vk)
	{
	if (Application.hWindow) SendMessage(Application.hWindow, WM_KEYDOWN, vk, 1);
	}

void PortTouchGamePause()
	{
	if (FullScreen.Active && !FullScreen.HoldAbort && !FullScreen.HoldGameOver) SendKey(VK_ESCAPE);
	}

void PortTouchGameBack()
	{
	PortTouchGameState st;
	if (!PortTouchGameGetState(st)) return;
	if (st.Lobby || st.LobbyWait) PortTouchGameLobbyCancel();
	else if (st.HoldGameOver) PortTouchGameQuit();
	else if (st.HoldAbort) PortTouchGameResume();
	else if (st.TypeIn) PortTouchGameChat();
	else if (st.Menu) PortTouchGameControl(PVB_Dig);
	else PortTouchGamePause();
	}

void PortTouchGameResume()
	{
	if (FullScreen.HoldAbort) SendKey(VK_SPACE); /* anything but the "yes" key continues */
	}

void PortTouchGameChat()
	{
	if (FullScreen.Active && !FullScreen.HoldAbort && !FullScreen.HoldGameOver) SendKey(VK_F2);
	}

void PortTouchGameQuit()
	{
	if (FullScreen.HoldGameOver) { SendKey(VK_RETURN); return; }
	if (FullScreen.HoldAbort) SendKey(SEqual(Config.General.Language, "US") ? 'Y' : 'J');
	}

void PortTouchGameLobbyStart()
	{
	if (Game.Network.Lobby) SendKey(VK_RETURN);
	}

void PortTouchGameLobbyCancel()
	{
	if (Game.Network.Lobby || Game.Network.WaitingForLobby) SendKey(VK_ESCAPE);
	}

void PortLobbyTick()
	{
	static DWORD dwLast = 0;
	DWORD dwNow = time_msecs();
	if (dwNow - dwLast < 200) return;
	dwLast = dwNow;
	if (Application.Fullscreen && Application.hWindow) PortRedrawWindow(Application.hWindow);
	}

HWND PortTouchGameWindow() { return Application.hWindow; }
