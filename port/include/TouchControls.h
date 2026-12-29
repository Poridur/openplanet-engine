/* OpenPlanet Engine - on-screen touch controls for the running game
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * port/src/TouchControls.cpp draws a translucent overlay (d-pad, action
 * buttons, clonk selection, pause) with SDL_Renderer on top of the presented
 * 8-bit game image and turns finger events on it into player commands.
 * Fingers that do not hit a control go on to the gesture recogniser in
 * PlatformInput.cpp (tap = click, hold = right click, two fingers = scroll),
 * so mouse controlled players keep working.
 *
 * Visibility (env OPENPLANET_TOUCH_UI):
 *   unset   auto: shown after the first touch on a touch screen (always on
 *           iOS/Android), hidden again by keyboard or real mouse input
 *   1       always shown
 *   0       never shown (touch still clicks/scrolls as before)
 *   The panel of the network lobby (participants, start, cancel) is shown in every
 *   mode but 0, its buttons also work with the mouse.
 *   mouse   always shown, the mouse simulates one finger (desktop tests)
 *
 * port/src/TouchGame.cpp is the engine side (needs C4Include.h); the overlay
 * itself only talks to it through the functions below. */
#pragma once

#include <Platform.h>
#include <string>
#include <vector>

/* Space the overlay covers at the left and right end of a viewport (game pixels, 0 if hidden): the
   inventory, the command symbols and menus move beside the buttons. fMenu: also the small buttons
   above the action cluster. Display only. */
void PortTouchHudInsets(int iViewX, int iViewWdt, bool fMenu, int &rLeft, int &rRight);

/* installs the event filter and present hook; call once before the first round */
void PortTouchControlsInit();

/* --- engine side (TouchGame.cpp) --- */
struct PortTouchGameState
	{
	bool InGame = false;        /* fullscreen game is open */
	bool HasPlayer = false;     /* a local player exists */
	bool Menu = false;          /* a menu reads the controls (OK/back labels) */
	bool HoldAbort = false;     /* "abort game?" question is shown (game halted) */
	bool HoldGameOver = false;  /* round is over, any input returns to the menu */
	bool TypeIn = false;        /* message board text input is open */
	bool English = false;       /* Config.General.Language == "US" */
	bool Lobby = false;         /* network lobby of the host: waits for the start */
	bool LobbyWait = false;     /* joined, waits until the host starts */
	std::string LobbyTitle;     /* scenario (UTF-8) */
	std::vector<std::string> LobbyNames; /* host and joined clients (UTF-8, host only) */
	};
bool PortTouchGameGetState(PortTouchGameState &rState);
/* iControl: CON_* (0..11) for the first local player, or the fullscreen menu */
void PortTouchGameControl(int iControl);
void PortTouchGamePause();      /* like Esc: halt and ask */
void PortTouchGameBack();       /* Android back button: one step back (menu, message line, pause question, lobby), else pause */
void PortTouchGameResume();     /* answer "no" */
void PortTouchGameChat();       /* open/close the message line (like F2) */
void PortTouchGameQuit();       /* answer "yes" / leave the game over screen */
void PortTouchGameLobbyStart(); /* like Return in the lobby */
void PortTouchGameLobbyCancel();/* like Esc in the lobby */
HWND PortTouchGameWindow();

/* call in the waiting loops of the lobby: keeps the lobby panel up to date */
void PortLobbyTick();
