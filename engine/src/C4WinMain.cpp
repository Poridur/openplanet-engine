/* Copyright (C) 1998-2000  Matthes Bender  RedWolf Design */

/* Main program entry point */

#include <C4Include.h>

C4Application Application;
C4Engine			Engine; 
C4Console			Console;
C4FullScreen	FullScreen;
C4Game				Game;

#ifdef C4SHAREWARE
C4ConfigShareware Config;
#else
C4Config	Config;
#endif

/* port: WinMain replaced by a portable main(). The arguments are joined
   back into the original Win32 command line (each one quoted) so that
   C4Game::ParseCommandLine and the /Fullscreen switch work unchanged.
   Port options: --data <dir> changes to the game data directory.
   Without a scenario (or direct join) argument the own start menu
   (port/src/frontend, replaces Planet.exe) runs first; after each round the
   menu comes back in the same process. OPENPLANET_NO_MENU=1 disables it. */
#ifdef _WIN32
#define SDL_MAIN_HANDLED /* port: SDL_main would pull in <windows.h>, which clashes with Platform.h */
#endif
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <string>
#include <PlatformMessages.h>
#include <Frontend.h>
#include <DataDir.h> /* port: game data search */
#include <TouchControls.h> /* port */
#include <AppLifecycle.h> /* port */

extern char *C4LogBuf;
void ClearC4Log();

/* port: true if the command line names something to play */
static bool HasGameArgument(int argc, char *argv[])
	{
	for (int i = 1; i < argc; i++)
		{
		if (SEqual(argv[i], "--data")) { i++; continue; }
		if (SEqualNoCase(GetExtension(argv[i]), "c4s")) return true;
		if (SSearchNoCase(argv[i], "/Join:") || SSearchNoCase(argv[i], "clonk:")) return true;
		}
	return false;
	}

/* port: last log line of a failed start, for the menu */
static std::string LastLogLine()
	{
	std::string sLine;
	if (!C4LogBuf) return sLine;
	char szBuf[512];
	for (int i = 0; SCopySegment(C4LogBuf, i, szBuf, '|', 511); i++)
		{
		/* the shutdown messages that follow the actual error */
		if (SEqual(szBuf, LoadResStr(IDS_PRC_FAIL))) break;
		if (SEqual(szBuf, LoadResStr(IDS_CNS_GAMECLOSED)) || SEqual(szBuf, LoadResStr(IDS_PRC_DEINIT))) continue;
		if (szBuf[0]) sLine = szBuf;
		}
	return sLine;
	}

/* port: bring the global engine objects back to their constructed state
   (C4FullScreen::Restart does the same for Game) for the next round */
static void ResetForNextRound()
	{
	Config.Save(); /* mission access etc. of the last round, before the menu reloads it */
	ClearC4Log();
	Game.Default();
	FullScreen.Default();
	Engine.Default();
	Application.Active = FALSE;
	Application.Fullscreen = FALSE;
	Application.hWindow = NULL;
	PortResetMessageLoop();
	}

int main(int argc, char *argv[])
	{
#ifdef _WIN32
	SDL_SetMainReady();
#endif
	/* port: window system identity (Linux app id for the .desktop file, about dialogs) */
	SDL_SetAppMetadata("OpenPlanet Engine", "4.90.0", "org.openplanet.engine");
	std::string CmdLine;
	bool fDataArg = false;
	bool fEditor = false; /* port: --editor starts the developer mode (console), also without a scenario */
	for (int i = 1; i < argc; i++)
		{
		if (SEqual(argv[i], "--data") && i + 1 < argc) { _chdir(argv[++i]); fDataArg = true; continue; }
		if (SEqual(argv[i], "--editor")) { fEditor = true; continue; }
		if (!CmdLine.empty()) CmdLine += ' ';
		CmdLine += '"'; CmdLine += argv[i]; CmdLine += '"';
		}
	PortEnterDataDir(); /* port: iOS/Android data in the app documents */
	bool fMenu = !fEditor && !HasGameArgument(argc, argv) && !SDL_getenv("OPENPLANET_NO_MENU");
	/* port: find the game data (OPENPLANET_DATA, working directory, remembered folder, next to the program,
	   per-user folder); without data the menu offers to set it up (Config.General.DeterminePaths follows PortGetDataPath) */
	if (!fDataArg) PortInitDataDir();
	/* port: SDL minimizes fullscreen windows on focus loss by default - not wanted */
	SDL_SetHint(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "0");
#ifdef __ANDROID__
	SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight"); /* port: landscape only */
	SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1"); /* port: arrives as SDLK_AC_BACK instead of closing the app */
#endif
	/* port: OPENPLANET_AUDIO_DRIVER / OPENPLANET_VIDEO_DRIVER select SDL drivers like SDL_AUDIO_DRIVER /
	   SDL_VIDEO_DRIVER; Wine does not pass SDL_* variables on to Windows programs (tests use "dummy") */
	if (const char *szDrv = getenv("OPENPLANET_AUDIO_DRIVER")) SDL_SetHint(SDL_HINT_AUDIO_DRIVER, szDrv);
	if (const char *szDrv = getenv("OPENPLANET_VIDEO_DRIVER")) SDL_SetHint(SDL_HINT_VIDEO_DRIVER, szDrv);
	if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD | SDL_INIT_EVENTS))
		{ fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError()); return C4XRV_Failure; }
	PortAppLifecycleInit(); /* port: background/foreground, audio session */
	PortTouchControlsInit(); /* port: on-screen controls for touch screens */
	int iResult = C4XRV_Aborted;
	for (;;)
		{
		std::string GameCmd = CmdLine;
		if (fMenu && !PortFrontendRun(GameCmd)) break;
		/* port: developer mode (console, port/src/console) with --editor or the menu's editor
		   button ("/Editor"), otherwise fullscreen (carrier window) */
		bool fConsole = fEditor || SSearchNoCase(GameCmd.c_str(), "\"/Editor\"");
		if (!fConsole && !SSearchNoCase(GameCmd.c_str(), "/Fullscreen")) GameCmd += " \"/Fullscreen\"";
		// Init application
		if (!Application.Init(NULL, 0, (char *) GameCmd.c_str()))
			{
			iResult = C4XRV_Failure;
			if (fMenu) PortFrontendSetMessage(LastLogLine().c_str());
			/* port: scenario could not be opened in the developer mode - close its window like FileQuit */
			if (Console.Active && Console.hDialog) SendMessage(Console.hDialog, WM_CLOSE, 0, 0);
			}
		else
			{
			// Execute application
			Application.Run();
			// Return exit code
			iResult = Game.GameOver ? C4XRV_Completed : C4XRV_Aborted;
			}
		if (!fMenu || PortSystemQuitRequested()) break;
		ResetForNextRound();
		}
	if (fMenu) PortFrontendShutdown();
	SDL_Quit();
	return iResult;
	}
