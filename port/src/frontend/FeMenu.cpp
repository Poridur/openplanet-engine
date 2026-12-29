/* OpenPlanet Engine - start menu
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * Immediate mode UI on SDL_Renderer: every frame lays out and draws the
 * widgets; a widget reports a click when pointer press and release (mouse or
 * finger) both happen on it without a scroll drag in between, or when it has
 * the keyboard/gamepad focus and is activated. The widgets of the previous
 * frame are kept for focus navigation with arrow keys / D-pad.
 * Input events are read directly from SDL; PlatformMessages/PlatformInput
 * (the game's input path) are not involved while the menu runs. */

#include <C4Include.h>
#include <PlatformWindow.h>
#include <PlatformMessages.h>
#include <Frontend.h>

#include "FeGfx.h"
#include "FeData.h"
#include "FeScript.h"
#include "FeSetup.h"
#include "FeNetwork.h"
#include <DataDir.h>
#include <PlatformAudio.h>
#include <Midi.h>
#include <AppLifecycle.h>

#include <deque>
#include <map>

/* ============================================================ strings === */

enum FeStr
	{
	S_PLAY, S_PLAYERS, S_OPTIONS, S_ALL, S_N_SCENARIOS, S_ONE_SCENARIO, S_UPTO_N, S_ONE_PLAYER, S_LOCKED, S_LOCKED_HINT,
	S_START, S_OPEN, S_CHOOSE_PLAYERS, S_NO_PLAYER, S_TOO_MANY, S_PLAYERS_HINT, S_NEW_PLAYER, S_EDIT_PLAYER,
	S_NAME, S_COLOR, S_CONTROL, S_CREATE, S_SAVE, S_CANCEL, S_QUIT_Q, S_QUIT, S_LANGUAGE, S_DISPLAY,
	S_FULLSCREEN, S_WINDOW, S_MUSIC, S_SOUND, S_ON, S_OFF, S_RESOLUTION, S_ROUNDS, S_ERR_NAME, S_ERR_EXISTS,
	S_ERR_WRITE, S_LOADING, S_DATA, S_CTRL_QWE, S_CTRL_NUM, S_CTRL_IOP, S_CTRL_ARROWS, S_CTRL_PAD,
	S_EMPTY, S_BACK, S_SUBTITLE, S_FOLDER, S_SCENARIO, S_OPTIONS_HINT, S_QUIT_HINT, S_NO_DESC, S_ADD,
	S_STARTING, S_GAME_FAILED,
	S_SETUP, S_SETUP_INTRO, S_SETUP_INTRO_HAVE, S_SETUP_PICK_INSTALLER, S_SETUP_PICK_FOLDER, S_SETUP_UNPACKING,
	S_SETUP_DONE, S_SETUP_ERR_FOLDER, S_SETUP_ERR_INSTALL, S_SETUP_ERR_DIALOG, S_SETUP_TARGET, S_SETUP_BTN, S_NO_SOUNDFONT,
	S_SETUP_DOWNLOAD, S_SETUP_DOWNLOAD_NOTE, S_SETUP_DOWNLOADING, S_SETUP_ERR_DOWNLOAD,
	S_KEYBOARD, S_KBD_CLASSIC, S_KBD_WASD, S_KBD_HELP_CLASSIC, S_KBD_HELP_WASD, S_CTRL_WASD,
	S_SETUP_WITH_MUSIC, S_MUSIC_TITLE, S_MUSIC_INTRO, S_MUSIC_DOWNLOAD, S_MUSIC_TARGET, S_MUSIC_LOADING, S_MUSIC_DONE,
	S_MUSIC_ERR, S_MUSIC_BTN, S_DATA_MUSIC_DONE, S_COUNT
	};

static const char *const StrDE[S_COUNT] = {
	"Spielen", "Spieler", "Optionen", "Alle Szenarien", "%d Einträge", "1 Eintrag", "für 1 bis %d Spieler", "für 1 Spieler",
	"Gesperrt", "Diese Mission wird freigeschaltet, sobald du die vorherigen Missionen gewonnen hast.",
	"Los geht's", "Öffnen", "Spieler wählen", "Noch kein Spieler gewählt", "Hier können nur %d Spieler mitspielen",
	"Tippe Spieler an, die mitspielen sollen. Mehrere Spieler teilen sich den Bildschirm.",
	"Neuer Spieler", "Spieler bearbeiten", "Name", "Farbe", "Steuerung", "Anlegen", "Speichern", "Abbrechen",
	"OpenPlanet beenden?", "Beenden", "Sprache", "Anzeige", "Vollbild", "Fenster", "Musik", "Soundeffekte",
	"An", "Aus", "Spielauflösung", "%d Runden, %d gewonnen", "Bitte gib einen Namen ein.",
	"Diesen Spieler gibt es schon.", "Die Spielerdatei konnte nicht geschrieben werden.", "Lade Szenarien...",
	"Spieldaten", "Q W E", "Ziffernblock", "I O P", "Pfeiltasten", "Gamepad",
	"Keine Szenarien gefunden. Es fehlen die Spieldaten oder der Ordner ist falsch.",
	"Zurück", "Ein Port der Clonk Planet Engine", "Ordner", "Szenario",
	"Änderungen gelten ab der nächsten Runde.", "Im Spiel: Esc und dann J kehrt hierher zurück.",
	"Keine Beschreibung vorhanden.", "Neu", "Starte...", "Das Spiel konnte nicht gestartet werden.",
	"Spieldaten einrichten",
	"OpenPlanet Engine bringt keine Spieldaten mit. Die Spieldaten von Clonk Planet sind kostenlos und können hier direkt von www.clonkx.de geladen werden. Oder wähle einen bereits heruntergeladenen Installer (cp465_free.exe deutsch, cp465us_free.exe englisch) oder einen Ordner mit entpackten Spieldaten. Windows ist nicht nötig.",
	"Wähle den Freeware-Installer, um die Spieldaten neu zu entpacken, oder einen Ordner mit bereits entpackten Spieldaten.",
	"Installer auswählen...", "Ordner mit Spieldaten wählen...", "Entpacke Spieldaten...",
	"Die Spieldaten sind eingerichtet.", "In diesem Ordner liegen keine Spieldaten (Objects.c4d fehlt).",
	"Der Installer konnte nicht entpackt werden", "Der Auswahldialog ist nicht verfügbar",
	"Entpackt nach", "Einrichten...",
	"Die Musik bleibt stumm: Es fehlen die Instrumentenklänge (SoundFont, .sf2). Lade sie mit dem Knopf unten herunter oder lege eine .sf2-Datei als soundfont.sf2 in diesen Ordner: %s",
	"Spieldaten herunterladen (11 MB)",
	"Lädt den offiziellen Installer cp465_free.exe (deutsche Version) von www.clonkx.de und entpackt ihn. Clonk Planet ist Freeware von RedWolf Design.",
	"Lade Spieldaten herunter...", "Der Download hat nicht geklappt",
	"Tastatur", "Klassisch", "WASD + Maus",
	"Klassisch (Spieler mit Q W E): Y / C laufen los, X hält an (antippen, nicht halten) · S springen · A werfen · D graben · Q / E Clonk wechseln, W auswählen (doppelt: alle) · V / F Spezial · < Menü (dort A bestätigen, D schließen). Doppelt tippen löst Sonderaktionen aus. Maus: Klick läuft hin, Doppelklick nimmt / fasst an / betritt, Ziehen wirft, Rechtsklick Kontextmenü.",
	"WASD + Maus (der erste Spieler mit Tastatur, auch mit Maus): A / D laufen, solange gedrückt · W oder Leertaste springen · S anhalten / runter · Q werfen · E graben · 1 / 3 Clonk wechseln, 2 auswählen (doppelt: alle) · R / F Spezial · Tab Menü (dort Leertaste oder Q bestätigen, E schließen). Doppelt tippen löst Sonderaktionen aus. Maus: Klick läuft hin, Doppelklick nimmt / fasst an / betritt, Ziehen wirft, Rechtsklick Kontextmenü.",
	"W A S D",
	"Musik-Klänge mitladen (weitere 32 MB, ohne sie bleibt die Musik stumm)",
	"Musik einrichten",
	"Die Musik von Clonk Planet besteht aus MIDI-Liedern: nur Noten, die Instrumentenklänge fehlen noch. OpenPlanet kann die freie SoundFont \u201eGeneralUser GS\u201c (S. Christian Collins, darf weitergegeben werden) von GitHub laden, etwa 32 MB. Danach spielt die Musik ab der nächsten Runde.",
	"Musik-Klänge herunterladen (32 MB)",
	"Gespeichert in",
	"Lade Musik-Klänge...",
	"Die Musik ist eingerichtet. Sie spielt ab der nächsten Runde.",
	"Die Musik-Klänge konnten nicht geladen werden",
	"Musik-Klänge laden...",
	"Spieldaten und Musik sind eingerichtet." };

static const char *const StrUS[S_COUNT] = {
	"Play", "Players", "Options", "All scenarios", "%d entries", "1 entry", "for 1 to %d players", "for 1 player",
	"Locked", "This mission unlocks as soon as you have won the previous missions.",
	"Let's go", "Open", "Choose players", "No player selected yet", "Only %d players can join here",
	"Tap the players who should join. Several players share the screen.",
	"New player", "Edit player", "Name", "Color", "Controls", "Create", "Save", "Cancel",
	"Quit OpenPlanet?", "Quit", "Language", "Display", "Fullscreen", "Window", "Music", "Sound effects",
	"On", "Off", "Game resolution", "%d rounds, %d won", "Please enter a name.",
	"This player already exists.", "Could not write the player file.", "Loading scenarios...",
	"Game data", "Q W E", "Numpad", "I O P", "Arrow keys", "Gamepad",
	"No scenarios found. The game data is missing or the folder is wrong.",
	"Back", "A port of the Clonk Planet engine", "Folder", "Scenario",
	"Changes apply from the next round on.", "In game: Esc and then Y returns here.",
	"No description available.", "New", "Starting...", "The game could not be started.",
	"Set up game data",
	"OpenPlanet Engine comes without game data. The Clonk Planet game data is free and can be downloaded here directly from www.clonkx.de. Or choose an installer you already downloaded (cp465_free.exe German, cp465us_free.exe English) or a folder with unpacked game data. Windows is not needed.",
	"Choose the freeware installer to unpack the game data again, or a folder with already unpacked game data.",
	"Choose installer...", "Choose game data folder...", "Unpacking game data...",
	"The game data is set up.", "This folder contains no game data (Objects.c4d is missing).",
	"The installer could not be unpacked", "The file dialog is not available",
	"Unpacked to", "Set up...",
	"The music stays silent: the instrument sounds (SoundFont, .sf2) are missing. Download them with the button below or put an .sf2 file named soundfont.sf2 into this folder: %s",
	"Download game data (11 MB)",
	"Downloads the official installer cp465us_free.exe (English version) from www.clonkx.de and unpacks it. Clonk Planet is freeware by RedWolf Design.",
	"Downloading game data...", "The download failed",
	"Keyboard", "Classic", "WASD + mouse",
	"Classic (player on Q W E): Z / C start walking, X stops (tap, don't hold) · S jump · A throw · D dig · Q / E switch clonk, W select (twice: all) · V / F special · < menu (there A confirms, D closes). Double taps trigger special actions. Mouse: click walks there, double click takes / grabs / enters, drag throws, right click context menu.",
	"WASD + mouse (the first player on the keyboard, also with the mouse): A / D walk while held · W or Space jump · S stop / down · Q throw · E dig · 1 / 3 switch clonk, 2 select (twice: all) · R / F special · Tab menu (there Space or Q confirms, E closes). Double taps trigger special actions. Mouse: click walks there, double click takes / grabs / enters, drag throws, right click context menu.",
	"W A S D",
	"Also download the music sounds (another 32 MB; without them the music stays silent)",
	"Set up music",
	"The Clonk Planet music consists of MIDI songs: only notes, the instrument sounds are still missing. OpenPlanet can download the free SoundFont \u201cGeneralUser GS\u201d (S. Christian Collins, may be redistributed) from GitHub, about 32 MB. Then the music plays from the next round on.",
	"Download music sounds (32 MB)",
	"Saved in",
	"Downloading music sounds...",
	"The music is set up. It plays from the next round on.",
	"The music sounds could not be downloaded",
	"Get music sounds...",
	"Game data and music are set up." };

/* phones/tablets: no command line, data comes in through the Files app */
static const char *MobileText(bool fUS, int id)
	{
#if defined(SDL_PLATFORM_IOS)
	if (id == S_EMPTY)
		return fUS ? "No game data found. Download it under \u201cSet up game data\u201d, or copy the contents of an unpacked "
		             "ClonkPlanet folder to \u201cOn My iPhone/iPad \u203a OpenPlanet\u201d with the Files app and restart OpenPlanet."
		           : "Keine Spieldaten gefunden. Lade sie unter \u201eSpieldaten einrichten\u201c herunter, oder kopiere den Inhalt eines "
		             "entpackten ClonkPlanet-Ordners mit der Dateien-App nach \u201eAuf meinem iPhone/iPad \u203a OpenPlanet\u201c und starte OpenPlanet neu.";
#endif
#if defined(SDL_PLATFORM_IOS) || defined(SDL_PLATFORM_ANDROID)
	if (id == S_QUIT_HINT)
		return fUS ? "In game: the pause button (top left), then \u201cEnd round\u201d returns here."
		           : "Im Spiel: Pause-Knopf (oben links) und dann \u201eBeenden\u201c kehrt hierher zur\u00fcck.";
#endif
	(void) fUS; (void) id;
	return nullptr;
	}

/* ============================================================== colors === */

static const FeColor ColCream = FeRGB(0xF7ECD7), ColMuted = FeRGB(0xC9B79C), ColDim = FeRGB(0x8F7D66);
static const FeColor ColGold = FeRGB(0xF4BE52), ColGold2 = FeRGB(0xDD8130), ColInk = FeRGB(0x2A1608);
static const FeColor ColRed = FeRGB(0xE56B55);

/* ================================================================ menu === */

static uint32_t Hash(const char *sz, int i = 0)
	{
	uint32_t h = 2166136261u;
	for (; *sz; sz++) { h ^= (uint8_t) *sz; h *= 16777619u; }
	h ^= (uint32_t) i * 2654435761u;
	return h ? h : 1;
	}

struct FeWidget { uint32_t id; FeRect r; int layer; uint32_t scroll; };

enum { TAB_PLAY = 0, TAB_PLAYERS, TAB_OPTIONS, TAB_COUNT };
enum { DLG_NONE = 0, DLG_PLAYER, DLG_QUIT, DLG_SETUP, DLG_NETWORK };
enum { NAV_NONE = 0, NAV_LEFT, NAV_RIGHT, NAV_UP, NAV_DOWN };

struct FeScroll { float pos = 0, vel = 0, max = 0; FeRect area; };

class FeMenu
	{
	public:
		bool Run(std::string &rCmdLine);
		void Shutdown();
		std::string PendingMessage;
		bool PendingFailure = false;

	private:
		/* --- environment --- */
		HWND hWnd = nullptr;
		FeGfx G;
		FeCatalog Cat;
		bool Scanned = false;
		bool Quit = false, Start = false;
		std::string CmdLine;
		std::string Lang = "DE";
		const char *T(int id) const
			{
			if (const char *sz = MobileText(Lang == "US", id)) return sz;
			return (Lang == "US" ? StrUS : StrDE)[id];
			}
		float S = 1;           /* layout scale */
		float Time = 0;        /* seconds since menu start */

		/* --- textures --- */
		std::map<std::string, SDL_Texture *> Tex;
		SDL_Texture *GetTex(const std::string &sKey, const std::vector<uint8_t> &rBmp, float fRound = 0, bool fKey = false);
		SDL_Texture *Graphic(const char *szEntry, bool fKey = false);
		void ClearTextures();

		/* --- pointer --- */
		float PX = -1, PY = -1;
		bool PDown = false, PPressed = false, PReleased = false, PDouble = false;
		bool PTouch = false;
		SDL_FingerID Finger = 0; bool FingerDown = false;
		float PressX = 0, PressY = 0;
		bool Dragging = false;
		uint32_t Active = 0;           /* widget the pointer went down on */
		uint32_t ScrollGrab = 0;       /* scroll area under the press */
		float ScrollGrabStart = 0, LastDragY = 0; Uint64 LastDragT = 0;
		float Wheel = 0;
		/* --- keyboard / gamepad focus --- */
		uint32_t Focus = 0, Activate = 0;
		bool KeyNav = false;
		bool EnsureFocusVisible = false;
		int NavPending = NAV_NONE;
		float AxisX = 0, AxisY = 0; Uint64 AxisNext = 0; int AxisDir = NAV_NONE;
		std::vector<FeWidget> Widgets, PrevWidgets;
		int Layer = 0, TopLayer = 0;
		uint32_t CurScroll = 0;
		std::map<uint32_t, FeScroll> Scrolls;

		/* --- state --- */
		int Tab = TAB_PLAY;
		std::vector<int> FolderPath;    /* indices from Cat.Root down */
		int SelItem = -1;               /* in the current list */
		std::vector<std::string> SelPlayers; /* file names, in join order */
		int Dialog = DLG_NONE;
		uint32_t FocusBeforeDialog = 0;
		void OpenDialog(int iDialog, uint32_t idFocus) { if (!Dialog) FocusBeforeDialog = Focus; Dialog = iDialog; Focus = idFocus; }
		void CloseDialog() { Dialog = DLG_NONE; Focus = FocusBeforeDialog; UpdateTextInput(); }
		int EditPlayer = -1;            /* -1 = new player */
		std::string EditName; int EditColor = 0, EditControl = 0;
		std::string DialogError;
		std::string Toast; float ToastUntil = 0;
		float TabAnim = 0;              /* animated tab underline position */
		bool TextInputOn = false;
		std::string ShotName;
		/* --- game data setup (FeSetup.h) --- */
		FeSetup Setup;
		bool NoData = false, SetupShown = false, SetupMsgErr = false;
		bool SetupMusicOnly = false; /* the setup dialog only offers the SoundFont (music) */
		/* --- music of the start menu: Frontend.mid from Music.c4g, looped --- */
		std::vector<uint8_t> MenuSong;
		bool MenuSongLoaded = false, MenuMusicOn = false, MenuAudioOwn = false;
		int MenuMusicCheck = 0;
		void UpdateMenuMusic();
		void StopMenuMusic();
		void OpenSetup(bool fMusicOnly) { SetupMusicOnly = fMusicOnly; SetupMsg.clear(); OpenDialog(DLG_SETUP, Hash("setup_download")); }
		std::string SetupMsg;
		void PollSetup();
		void ApplyDataChange();
		/* --- network game dialog (FeNetwork.h) --- */
		FeNet Net;
		int NetMode = 0;                /* 0 host, 1 join */
		bool NetLobby = true;
		std::string NetAddr;            /* UTF-8 as typed */
		const char *NT(int id) const { return FeNet::Text(Lang == "US", id); }
		bool NetTyping() const { return Dialog == DLG_NETWORK && NetMode == 1; }
		std::string PlayerArgs(int iMax);
		void StartNetwork();
		void DrawNetworkDialog();

		/* --- flow --- */
		void LoadConfig();
		void SaveConfig();
		void Rescan();
		void HandleEvent(const SDL_Event &ev);
		void HandleKey(SDL_Keycode key, bool fRepeat);
		void Back();
		void SwitchTab(int iTab);
		void Nav(int iDir);
		std::vector<FeItem> *CurrentList(FeItem **ppFolder = nullptr);
		FeItem *SelectedItem();
		void OpenFolder(int iIndex);
		void TryStart(bool fEditor = false);
		void OpenPlayerDialog(int iPlayer);
		void ConfirmPlayerDialog();
		void ShowToast(const std::string &s, float fSecs = 4) { Toast = s; ToastUntil = Time + fSecs; }
		void UpdateTextInput();

		/* --- immediate mode widgets --- */
		void BeginUi();
		void EndUi();
		bool Clickable(uint32_t id, const FeRect &r, bool *pHot = nullptr, bool *pDown = nullptr);
		bool IsFocus(uint32_t id) const { return KeyNav && Focus == id; }
		void FocusRing(uint32_t id, const FeRect &r, float rad);
		void BeginScroll(uint32_t id, const FeRect &area, float fContentH);
		void EndScroll();
		float ScrollPos(uint32_t id) { return Scrolls[id].pos; }
		bool Button(uint32_t id, const FeRect &r, const std::string &sLabel, int iStyle, bool fEnabled = true, int iIcon = 0);
		int Segmented(uint32_t id, const FeRect &r, const std::vector<std::string> &rLabels, int iCur);
		void Panel(const FeRect &r, float rad, bool fOpaque = false);
		void Icon(int iIcon, float cx, float cy, float sz, FeColor c);

		/* --- screens --- */
		void DrawBackground();
		void DrawHeader();
		void DrawPlay(const FeRect &r);
		void DrawPlayers(const FeRect &r);
		void DrawOptions(const FeRect &r);
		void DrawPlayerDialog();
		void DrawQuitDialog();
		void DrawSetupDialog();
		void DrawToast();
		void DrawLoading();
		void PlayerHead(int iColor, const FeRect &r);
		void Frame();
	};

enum { ICON_NONE = 0, ICON_PLAY, ICON_BACK, ICON_CHEVRON, ICON_CLOSE, ICON_PLUS, ICON_CHECK, ICON_LOCK, ICON_EDIT, ICON_FOLDER };
enum { BTN_PRIMARY = 0, BTN_SECONDARY, BTN_GHOST };

/* ============================================================ textures === */

SDL_Texture *FeMenu::GetTex(const std::string &sKey, const std::vector<uint8_t> &rBmp, float fRound, bool fKey)
	{
	auto it = Tex.find(sKey);
	if (it != Tex.end()) return it->second;
	SDL_Texture *p = G.LoadBMP(rBmp, fRound, fKey);
	Tex[sKey] = p;
	return p;
	}

SDL_Texture *FeMenu::Graphic(const char *szEntry, bool fKey)
	{
	std::string sKey = std::string("gfx:") + szEntry;
	auto it = Tex.find(sKey);
	if (it != Tex.end()) return it->second;
	std::vector<uint8_t> Data;
	C4Group Grp;
	if (Grp.Open(C4CFN_Graphics))
		{
		BYTE *pBuf = nullptr; int iSize = 0;
		if (Grp.LoadEntry(szEntry, &pBuf, &iSize)) { Data.assign(pBuf, pBuf + iSize); delete [] pBuf; }
		Grp.Close();
		}
	SDL_Texture *p = G.LoadBMP(Data, 0, fKey);
	Tex[sKey] = p;
	return p;
	}

void FeMenu::ClearTextures()
	{
	for (auto &t : Tex) if (t.second) SDL_DestroyTexture(t.second);
	Tex.clear();
	}

/* ============================================================== config === */

void FeMenu::LoadConfig()
	{
	Config.Init();
	Config.Load();
	C4Group_SetMaker(Config.General.Name);
	C4Group_SetTempPath(Config.General.TempPath);
	Lang = SEqualNoCase(Config.General.Language, "US") ? "US" : "DE";
	SetStringResource(NULL, Lang == "US");
	Cat.Lang = Lang;
	}

void FeMenu::SaveConfig()
	{
	SCopy(Lang.c_str(), Config.General.Language, CFG_MaxString);
	std::string sList;
	for (const std::string &s : SelPlayers) { if (!sList.empty()) sList += ';'; sList += s; }
	SCopy(sList.c_str(), Config.Explorer.Participants, CFG_MaxString);
	Config.Save();
	}

void FeMenu::Rescan()
	{
	/* remember the selection by path */
	std::string sSel;
	if (FeItem *p = SelectedItem()) sSel = p->Path;
	std::vector<std::string> OpenPaths;
		{
		std::vector<FeItem> *pList = &Cat.Root;
		for (int i : FolderPath)
			{
			if (i < 0 || i >= (int) pList->size()) break;
			OpenPaths.push_back((*pList)[i].Path);
			pList = &(*pList)[i].Children;
			}
		}
	for (auto it = Tex.begin(); it != Tex.end();)
		if (it->first.compare(0, 4, "gfx:")) { if (it->second) SDL_DestroyTexture(it->second); it = Tex.erase(it); }
		else ++it;
	Cat.Lang = Lang;
	Cat.Scan();
	Cat.ScanPlayers();
	/* restore folder path and selection */
	FolderPath.clear(); SelItem = -1;
	std::vector<FeItem> *pList = &Cat.Root;
	for (const std::string &sPath : OpenPaths)
		{
		int iFound = -1;
		for (int i = 0; i < (int) pList->size(); i++) if ((*pList)[i].Path == sPath) iFound = i;
		if (iFound < 0) break;
		FolderPath.push_back(iFound);
		Cat.LoadChildren((*pList)[iFound]);
		pList = &(*pList)[iFound].Children;
		}
	for (int i = 0; i < (int) pList->size(); i++) if ((*pList)[i].Path == sSel) SelItem = i;
	if (SelItem < 0 && !pList->empty()) SelItem = 0;
	/* players: keep only existing ones */
	std::vector<std::string> Keep;
	for (const std::string &s : SelPlayers)
		for (const FePlayer &p : Cat.Players) if (SEqualNoCase(p.FileName.c_str(), s.c_str())) { Keep.push_back(p.FileName); break; }
	SelPlayers = Keep;
	Scanned = true;
	NoData = Cat.Root.empty();
	}

/* ================================================================= flow === */

std::vector<FeItem> *FeMenu::CurrentList(FeItem **ppFolder)
	{
	std::vector<FeItem> *pList = &Cat.Root;
	FeItem *pFolder = nullptr;
	for (int i : FolderPath)
		{
		if (i < 0 || i >= (int) pList->size()) break;
		pFolder = &(*pList)[i];
		pList = &pFolder->Children;
		}
	if (ppFolder) *ppFolder = pFolder;
	return pList;
	}

FeItem *FeMenu::SelectedItem()
	{
	std::vector<FeItem> *pList = CurrentList();
	if (SelItem < 0 || SelItem >= (int) pList->size()) return nullptr;
	return &(*pList)[SelItem];
	}

void FeMenu::OpenFolder(int iIndex)
	{
	std::vector<FeItem> *pList = CurrentList();
	if (iIndex < 0 || iIndex >= (int) pList->size() || !(*pList)[iIndex].Folder) return;
	Cat.LoadChildren((*pList)[iIndex]);
	FolderPath.push_back(iIndex);
	SelItem = (*pList)[iIndex].Children.empty() ? -1 : 0;
	Scrolls[Hash("list")].pos = 0;
	Scrolls[Hash("desc")].pos = 0;
	Focus = Hash("row", 0);
	}

void FeMenu::Back()
	{
	if (Dialog) { CloseDialog(); return; }
	if (Tab != TAB_PLAY) { SwitchTab(TAB_PLAY); return; }
	if (!FolderPath.empty())
		{
		int iPrev = FolderPath.back();
		FolderPath.pop_back();
		SelItem = iPrev;
		Scrolls[Hash("desc")].pos = 0;
		Focus = Hash("row", iPrev);
		EnsureFocusVisible = true;
		return;
		}
	OpenDialog(DLG_QUIT, Hash("quit_no"));
	}

void FeMenu::SwitchTab(int iTab)
	{
	Tab = SDL_clamp(iTab, 0, TAB_COUNT - 1);
	Focus = Hash("tab", Tab);
	}

void FeMenu::TryStart(bool fEditor)
	{
	FeItem *pItem = SelectedItem();
	if (!pItem) return;
	if (pItem->Folder) { OpenFolder(SelItem); return; }
	if (pItem->Locked) { ShowToast(T(S_LOCKED_HINT)); return; }
	if (SelPlayers.empty() && !fEditor) { ShowToast(T(S_NO_PLAYER)); SwitchTab(TAB_PLAYERS); return; }
	FeNet::Activate(false, ""); /* network games are started from the network dialog */
	CmdLine = "\"" + pItem->Path + "\"";
	if (fEditor) CmdLine += " \"/Editor\""; /* port: developer mode (port/src/console), players optional */
	int iCount = 0;
	for (const std::string &sFile : SelPlayers)
		{
		if (pItem->MaxPlayer > 0 && iCount >= pItem->MaxPlayer) break;
		for (const FePlayer &p : Cat.Players)
			if (p.FileName == sFile) { CmdLine += " \"" + p.Path + "\""; iCount++; break; }
		}
	Start = true;
	}

void FeMenu::OpenPlayerDialog(int iPlayer)
	{
	OpenDialog(DLG_PLAYER, 0);
	EditPlayer = iPlayer;
	DialogError.clear();
	if (iPlayer >= 0 && iPlayer < (int) Cat.Players.size())
		{
		const FePlayer &p = Cat.Players[iPlayer];
		EditName = p.Name; EditColor = p.Color; EditControl = p.Control;
		Focus = Hash("color", EditColor);
		}
	else
		{
		EditName.clear();
		/* first color nobody uses yet */
		EditColor = 0;
		for (int c = 0; c < C4MaxColor; c++)
			{
			bool fUsed = false;
			for (const FePlayer &p : Cat.Players) if (p.Color == c) fUsed = true;
			if (!fUsed) { EditColor = c; break; }
			}
		EditControl = C4P_Control_Keyboard1;
		Focus = Hash("namefield");
		}
	UpdateTextInput();
	}

void FeMenu::ConfirmPlayerDialog()
	{
	if (EditPlayer >= 0)
		{
		if (EditPlayer < (int) Cat.Players.size())
			if (!Cat.UpdatePlayer(Cat.Players[EditPlayer], EditColor, EditControl)) { DialogError = T(S_ERR_WRITE); return; }
		}
	else
		{
		std::string sErr, sFile;
		if (!Cat.CreatePlayer(EditName, EditColor, EditControl, sErr, &sFile))
			{
			DialogError = sErr == "name" ? T(S_ERR_NAME) : sErr == "exists" ? T(S_ERR_EXISTS) : T(S_ERR_WRITE);
			return;
			}
		SelPlayers.push_back(sFile);
		}
	CloseDialog();
	for (auto it = Tex.begin(); it != Tex.end();)
		if (!it->first.compare(0, 4, "plr:")) { if (it->second) SDL_DestroyTexture(it->second); it = Tex.erase(it); }
		else ++it;
	Cat.ScanPlayers();
	SaveConfig();
	UpdateTextInput();
	}

void FeMenu::UpdateTextInput()
	{
	bool fWant = (Dialog == DLG_PLAYER && EditPlayer < 0) || NetTyping();
	SDL_Window *pWin = PortGetSDLWindow(hWnd);
	if (!pWin) return;
	if (PortTextInputIsOnScreenKeyboard()) PortTextInputSet(pWin, fWant); /* iOS/Android: keyboard only for the name field */
	else
		{
		if (fWant && !TextInputOn) SDL_StartTextInput(pWin);
		if (!fWant && SDL_TextInputActive(pWin)) SDL_StopTextInput(pWin);
		}
	TextInputOn = fWant;
	}

/* =============================================================== input === */

void FeMenu::Nav(int iDir)
	{
	KeyNav = true;
	/* the previous frame's widgets of the top layer */
	const FeWidget *pCur = nullptr;
	for (const FeWidget &w : PrevWidgets) if (w.id == Focus && w.layer == TopLayer) pCur = &w;
	if (!pCur)
		{
		/* nothing focused yet: the selected row, else the first widget below the tabs */
		uint32_t idRow = Hash("row", SelItem);
		uint32_t idFirst = 0;
		for (const FeWidget &w : PrevWidgets)
			{
			if (w.layer != TopLayer) continue;
			if (!TopLayer && Tab == TAB_PLAY && w.id == idRow) { idFirst = w.id; break; }
			bool fTab = false;
			for (int t = 0; t < TAB_COUNT; t++) if (w.id == Hash("tab", t)) fTab = true;
			if (!idFirst && !fTab && w.id != Hash("quit") && w.id != Hash("dlgbg")) idFirst = w.id;
			}
		Focus = idFirst;
		EnsureFocusVisible = true;
		return;
		}
	float cx = pCur->r.CX(), cy = pCur->r.CY();
	const FeWidget *pBest = nullptr; float fBest = 1e30f;
	for (const FeWidget &w : PrevWidgets)
		{
		if (w.layer != TopLayer || w.id == Focus || w.id == Hash("dlgbg")) continue;
		float dx = w.r.CX() - cx, dy = w.r.CY() - cy;
		float fMain, fSide;
		switch (iDir)
			{
			case NAV_LEFT: fMain = -dx; fSide = dy; break;
			case NAV_RIGHT: fMain = dx; fSide = dy; break;
			case NAV_UP: fMain = -dy; fSide = dx; break;
			default: fMain = dy; fSide = dx; break;
			}
		/* must lie in that direction (edge based, so wide rows work) */
		bool fAhead;
		switch (iDir)
			{
			case NAV_LEFT: fAhead = w.r.Right() <= pCur->r.x + 1 || (dx < -1 && w.r.x < pCur->r.x); break;
			case NAV_RIGHT: fAhead = w.r.x >= pCur->r.Right() - 1 || (dx > 1 && w.r.Right() > pCur->r.Right()); break;
			case NAV_UP: fAhead = w.r.Bottom() <= pCur->r.y + 1; break;
			default: fAhead = w.r.y >= pCur->r.Bottom() - 1; break;
			}
		if (!fAhead || fMain <= 0) continue;
		/* overlap on the other axis is preferred strongly */
		bool fOverlap = (iDir == NAV_LEFT || iDir == NAV_RIGHT) ? (w.r.y < pCur->r.Bottom() && pCur->r.y < w.r.Bottom())
		                                                         : (w.r.x < pCur->r.Right() && pCur->r.x < w.r.Right());
		float f = fMain + SDL_fabsf(fSide) * (fOverlap ? 0.3f : 2.5f);
		if (f < fBest) { fBest = f; pBest = &w; }
		}
	if (pBest) { Focus = pBest->id; EnsureFocusVisible = true; }
	}

void FeMenu::HandleKey(SDL_Keycode key, bool fRepeat)
	{
	bool fText = Dialog == DLG_PLAYER && EditPlayer < 0;
	if (fText && key == SDLK_BACKSPACE) { FeUtf8PopBack(EditName); Focus = Hash("namefield"); return; }
	if (NetTyping() && key == SDLK_BACKSPACE) { FeUtf8PopBack(NetAddr); Focus = Hash("net_addr"); return; }
	if (NetTyping() && Focus == Hash("net_addr") && key == SDLK_SPACE) return;
	if (Dialog == DLG_NETWORK && (key == SDLK_RETURN || key == SDLK_KP_ENTER) && !fRepeat)
		if (!KeyNav || Focus == Hash("net_addr") || !Focus) { StartNetwork(); return; }
	/* Return in the player dialog confirms, unless a button was chosen with keys/pad */
	if (Dialog == DLG_PLAYER && (key == SDLK_RETURN || key == SDLK_KP_ENTER) && !fRepeat)
		if (!KeyNav || Focus == Hash("namefield") || !Focus) { ConfirmPlayerDialog(); return; }
	if (fText && Focus == Hash("namefield") && (key == SDLK_SPACE)) return; /* typed as text */
	switch (key)
		{
		case SDLK_LEFT: Nav(NAV_LEFT); break;
		case SDLK_RIGHT: Nav(NAV_RIGHT); break;
		case SDLK_UP: Nav(NAV_UP); break;
		case SDLK_DOWN: Nav(NAV_DOWN); break;
		case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_SPACE:
			if (fRepeat) break;
			KeyNav = true;
			if (Focus) Activate = Focus;
			break;
		case SDLK_AC_BACK: /* Android back button */
		case SDLK_ESCAPE: if (!fRepeat) Back(); break;
		case SDLK_BACKSPACE: if (!fRepeat && !Dialog) Back(); break;
		case SDLK_TAB:
			if (Dialog) break;
			SwitchTab((Tab + ((SDL_GetModState() & SDL_KMOD_SHIFT) ? TAB_COUNT - 1 : 1)) % TAB_COUNT);
			KeyNav = true;
			break;
		case SDLK_F11:
			{
			bool fFull = !PortPreferFullscreen();
			PortSetPreferFullscreen(fFull);
			PortSetWindowFullscreen(hWnd, fFull);
			break;
			}
		default: break;
		}
	}

void FeMenu::HandleEvent(const SDL_Event &ev)
	{
	switch (ev.type)
		{
		case SDL_EVENT_QUIT: Quit = true; break;
		case SDL_EVENT_MOUSE_MOTION:
			if (ev.motion.which == SDL_TOUCH_MOUSEID) break;
			if (SDL_fabsf(ev.motion.x - PX) + SDL_fabsf(ev.motion.y - PY) > 3 && !PTouch) KeyNav = KeyNav && false;
			PX = ev.motion.x; PY = ev.motion.y; PTouch = false;
			break;
		case SDL_EVENT_MOUSE_BUTTON_DOWN:
			if (ev.button.which == SDL_TOUCH_MOUSEID || ev.button.button != SDL_BUTTON_LEFT) break;
			PX = ev.button.x; PY = ev.button.y; PTouch = false;
			PDown = true; PPressed = true; PDouble = ev.button.clicks >= 2; KeyNav = false;
			break;
		case SDL_EVENT_MOUSE_BUTTON_UP:
			if (ev.button.which == SDL_TOUCH_MOUSEID || ev.button.button != SDL_BUTTON_LEFT) break;
			PX = ev.button.x; PY = ev.button.y;
			if (PDown) { PDown = false; PReleased = true; }
			break;
		case SDL_EVENT_MOUSE_WHEEL:
			if (ev.wheel.which == SDL_TOUCH_MOUSEID) break;
			Wheel += ev.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -ev.wheel.y : ev.wheel.y;
			break;
		case SDL_EVENT_FINGER_DOWN:
			if (FingerDown) break;
			FingerDown = true; Finger = ev.tfinger.fingerID;
			PX = ev.tfinger.x * G.W; PY = ev.tfinger.y * G.H; PTouch = true;
			PDown = true; PPressed = true; PDouble = false; KeyNav = false;
			break;
		case SDL_EVENT_FINGER_MOTION:
			if (!FingerDown || ev.tfinger.fingerID != Finger) break;
			PX = ev.tfinger.x * G.W; PY = ev.tfinger.y * G.H;
			break;
		case SDL_EVENT_FINGER_UP:
		case SDL_EVENT_FINGER_CANCELED:
			if (!FingerDown || ev.tfinger.fingerID != Finger) break;
			FingerDown = false;
			PX = ev.tfinger.x * G.W; PY = ev.tfinger.y * G.H;
			if (ev.type == SDL_EVENT_FINGER_CANCELED) Dragging = true;
			if (PDown) { PDown = false; PReleased = true; }
			break;
		case SDL_EVENT_KEY_DOWN:
			HandleKey(ev.key.key, ev.key.repeat);
			break;
		case SDL_EVENT_TEXT_INPUT:
			if (Dialog == DLG_PLAYER && EditPlayer < 0)
				{
				std::string s = EditName + ev.text.text;
				/* engine limit: C4MaxName cp1252 characters */
				if (FeUtf8ToCp1252(s).size() <= (size_t) C4MaxName) EditName = s;
				Focus = Hash("namefield");
				}
			else if (NetTyping())
				{
				std::string s = NetAddr + ev.text.text;
				if (s.size() <= 60) NetAddr = s;
				Focus = Hash("net_addr");
				}
			break;
		case SDL_EVENT_GAMEPAD_ADDED:
			SDL_OpenGamepad(ev.gdevice.which);
			break;
		case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
			KeyNav = true;
			switch (ev.gbutton.button)
				{
				case SDL_GAMEPAD_BUTTON_DPAD_LEFT: Nav(NAV_LEFT); break;
				case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: Nav(NAV_RIGHT); break;
				case SDL_GAMEPAD_BUTTON_DPAD_UP: Nav(NAV_UP); break;
				case SDL_GAMEPAD_BUTTON_DPAD_DOWN: Nav(NAV_DOWN); break;
				case SDL_GAMEPAD_BUTTON_SOUTH: if (Focus) Activate = Focus; break;
				case SDL_GAMEPAD_BUTTON_EAST: case SDL_GAMEPAD_BUTTON_BACK: Back(); break;
				case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: if (!Dialog) SwitchTab((Tab + TAB_COUNT - 1) % TAB_COUNT); break;
				case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: if (!Dialog) SwitchTab((Tab + 1) % TAB_COUNT); break;
				case SDL_GAMEPAD_BUTTON_START: if (!Dialog && Tab == TAB_PLAY) TryStart(); break;
				default: break;
				}
			break;
		case SDL_EVENT_GAMEPAD_AXIS_MOTION:
			if (ev.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX) AxisX = ev.gaxis.value / 32767.0f;
			if (ev.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY) AxisY = ev.gaxis.value / 32767.0f;
			break;
		default:
			if (FeScriptHandleEvent(ev)) break;
			if (ev.type == FeScriptShotEvent())
				{
				char *sz = (char *) ev.user.data1;
				if (sz) { ShotName = sz; SDL_free(sz); }
				}
			break;
		}
	}

/* ========================================================== ui helpers === */

void FeMenu::BeginUi()
	{
	PrevWidgets.swap(Widgets);
	Widgets.clear();
	TopLayer = Dialog ? 1 : 0;
	Layer = 0;
	CurScroll = 0;
	/* focus must exist in the top layer, otherwise keyboard navigation starts fresh */
	}

void FeMenu::EndUi()
	{
	if (PReleased) { Active = 0; ScrollGrab = 0; Dragging = false; }
	if (PReleased && PTouch) { PX = -1; PY = -1; } /* no hover after the finger is gone */
	PPressed = PReleased = PDouble = false;
	Activate = 0;
	Wheel = 0;
	}

bool FeMenu::Clickable(uint32_t id, const FeRect &r, bool *pHot, bool *pDown)
	{
	FeWidget w = { id, r, Layer, CurScroll };
	/* visible part only (inside scroll areas) */
	if (CurScroll)
		{
		FeRect a = Scrolls[CurScroll].area;
		FeRect vis = r.Intersect(a);
		if (vis.w <= 1 || vis.h <= 1) { if (pHot) *pHot = false; if (pDown) *pDown = false; w.r = r; Widgets.push_back(w); return Activate == id && Layer == TopLayer; }
		}
	Widgets.push_back(w);
	bool fBlocked = Layer != TopLayer;
	bool fInside = !fBlocked && r.Contains(PX, PY) && (!CurScroll || Scrolls[CurScroll].area.Contains(PX, PY));
	if (PPressed && fInside) { Active = id; Focus = id; }
	bool fClicked = PReleased && Active == id && fInside && !Dragging;
	if (!fBlocked && Activate == id) fClicked = true;
	if (pHot) *pHot = fInside && !PTouch && !Dragging;
	if (pDown) *pDown = PDown && Active == id && fInside && !Dragging;
	return fClicked;
	}

void FeMenu::FocusRing(uint32_t id, const FeRect &r, float rad)
	{
	if (!IsFocus(id)) return;
	float f = 0.5f + 0.5f * SDL_sinf(Time * 6);
	G.StrokeRound(r.Inset(-4 * S), rad + 4 * S, 2.5f, FeAlpha(ColGold, 0.65f + 0.35f * f));
	}

void FeMenu::BeginScroll(uint32_t id, const FeRect &area, float fContentH)
	{
	FeScroll &sc = Scrolls[id];
	sc.area = area;
	sc.max = SDL_max(0.0f, fContentH - area.h);
	bool fInside = Layer == TopLayer && area.Contains(PX, PY);
	if (PPressed && fInside) { ScrollGrab = id; ScrollGrabStart = sc.pos; sc.vel = 0; PressX = PX; PressY = PY; LastDragY = PY; LastDragT = SDL_GetTicks(); }
	if (ScrollGrab == id && PDown)
		{
		if (!Dragging && SDL_fabsf(PY - PressY) > 10 && sc.max > 0) Dragging = true;
		if (Dragging)
			{
			sc.pos = ScrollGrabStart - (PY - PressY);
			Uint64 now = SDL_GetTicks();
			if (now > LastDragT) { sc.vel = sc.vel * 0.5f + 0.5f * (-(PY - LastDragY) / ((now - LastDragT) / 1000.0f)); LastDragT = now; LastDragY = PY; }
			}
		}
	else if (SDL_fabsf(sc.vel) > 5)
		{
		sc.pos += sc.vel / 60.0f;
		sc.vel *= 0.94f;
		}
	else sc.vel = 0;
	if (ScrollGrab == id && PReleased && !Dragging) sc.vel = 0;
	if (fInside && Wheel != 0) { sc.pos -= Wheel * 60 * S; sc.vel = 0; }
	/* keep the focused widget in view (rects of the last frame) */
	if (EnsureFocusVisible && KeyNav)
		for (const FeWidget &w : PrevWidgets)
			if (w.id == Focus && w.scroll == id)
				{
				float pad = 12 * S;
				if (w.r.y < area.y + pad) sc.pos -= area.y + pad - w.r.y;
				else if (w.r.Bottom() > area.Bottom() - pad) sc.pos += w.r.Bottom() - (area.Bottom() - pad);
				EnsureFocusVisible = false;
				}
	sc.pos = SDL_clamp(sc.pos, 0.0f, sc.max);
	CurScroll = id;
	G.PushClip(area);
	}

void FeMenu::EndScroll()
	{
	FeScroll &sc = Scrolls[CurScroll];
	G.PopClip();
	/* thin scroll indicator */
	if (sc.max > 0)
		{
		float h = sc.area.h * sc.area.h / (sc.area.h + sc.max);
		float y = sc.area.y + (sc.area.h - h) * (sc.pos / sc.max);
		G.FillRound(FeRect(sc.area.Right() - 5 * S, y + 2, 3 * S, h - 4), 2 * S, FeAlpha(ColCream, 0.28f));
		}
	CurScroll = 0;
	}

void FeMenu::Panel(const FeRect &r, float rad, bool fOpaque)
	{
	G.Shadow(FeRect(r.x, r.y + 8 * S, r.w, r.h), rad, 28 * S, FeRGB(0x000000, 0.45f));
	if (fOpaque) G.FillRound(r, rad, FeRGB(0x34231A), FeRGB(0x1F150F));
	else G.FillRound(r, rad, FeRGB(0x2C1D14, 0.74f), FeRGB(0x1A110C, 0.84f));
	G.StrokeRound(r, rad, 1.0f, FeRGB(0xF4BE52, 0.16f));
	/* top highlight */
	G.FillRound(FeRect(r.x + rad, r.y + 1, r.w - 2 * rad, 1.2f), 0.6f, FeRGB(0xFFFFFF, 0.07f));
	}

void FeMenu::Icon(int iIcon, float cx, float cy, float sz, FeColor c)
	{
	float h = sz / 2, lw = SDL_max(1.6f, sz * 0.13f);
	switch (iIcon)
		{
		case ICON_PLAY:
			G.FillPolygon({ { cx - h * 0.55f, cy - h * 0.75f }, { cx + h * 0.8f, cy }, { cx - h * 0.55f, cy + h * 0.75f } }, { c });
			break;
		case ICON_BACK:
			G.Line(cx + h * 0.3f, cy - h * 0.7f, cx - h * 0.4f, cy, lw, c);
			G.Line(cx - h * 0.4f, cy, cx + h * 0.3f, cy + h * 0.7f, lw, c);
			break;
		case ICON_CHEVRON:
			G.Line(cx - h * 0.3f, cy - h * 0.7f, cx + h * 0.4f, cy, lw, c);
			G.Line(cx + h * 0.4f, cy, cx - h * 0.3f, cy + h * 0.7f, lw, c);
			break;
		case ICON_CLOSE:
			G.Line(cx - h * 0.6f, cy - h * 0.6f, cx + h * 0.6f, cy + h * 0.6f, lw, c);
			G.Line(cx + h * 0.6f, cy - h * 0.6f, cx - h * 0.6f, cy + h * 0.6f, lw, c);
			break;
		case ICON_PLUS:
			G.Line(cx - h * 0.7f, cy, cx + h * 0.7f, cy, lw * 1.2f, c);
			G.Line(cx, cy - h * 0.7f, cx, cy + h * 0.7f, lw * 1.2f, c);
			break;
		case ICON_CHECK:
			G.Line(cx - h * 0.6f, cy + h * 0.05f, cx - h * 0.15f, cy + h * 0.5f, lw * 1.2f, c);
			G.Line(cx - h * 0.15f, cy + h * 0.5f, cx + h * 0.65f, cy - h * 0.5f, lw * 1.2f, c);
			break;
		case ICON_LOCK:
			G.StrokeRound(FeRect(cx - h * 0.45f, cy - h * 0.85f, h * 0.9f, h * 1.1f), h * 0.45f, lw, c);
			G.FillRound(FeRect(cx - h * 0.7f, cy - h * 0.2f, h * 1.4f, h * 1.05f), h * 0.18f, c);
			break;
		case ICON_EDIT:
			for (int i = -1; i <= 1; i++) G.FillCircle(cx + i * h * 0.6f, cy, SDL_max(1.5f, h * 0.17f), c);
			break;
		case ICON_FOLDER:
			G.FillRound(FeRect(cx - h * 0.9f, cy - h * 0.6f, h * 0.8f, h * 0.4f), h * 0.12f, c);
			G.FillRound(FeRect(cx - h * 0.9f, cy - h * 0.4f, h * 1.8f, h * 1.1f), h * 0.15f, c);
			break;
		}
	}

bool FeMenu::Button(uint32_t id, const FeRect &r, const std::string &sLabel, int iStyle, bool fEnabled, int iIcon)
	{
	bool fHot = false, fDown = false;
	bool fClick = Clickable(id, r, &fHot, &fDown) && fEnabled;
	float rad = SDL_min(r.h / 2, 14 * S);
	float fFont = SDL_max(15.0f, 19 * S);
	FeColor cText = ColCream;
	if (iStyle == BTN_PRIMARY)
		{
		FeColor a = ColGold, b = ColGold2;
		if (!fEnabled) { a = FeRGB(0x6E5B45); b = FeRGB(0x57463A); }
		else if (fDown) { a = FeMix(a, b, 0.6f); b = FeMix(b, FeRGB(0x000000), 0.2f); }
		else if (fHot) { a = FeMix(a, FeRGB(0xFFFFFF), 0.15f); b = FeMix(b, FeRGB(0xFFFFFF), 0.1f); }
		if (fEnabled) G.Shadow(FeRect(r.x, r.y + 5 * S, r.w, r.h), rad, 18 * S, FeRGB(0xDD8130, 0.35f));
		G.FillRound(r, rad, a, b);
		G.FillRound(FeRect(r.x + rad * 0.6f, r.y + 2, r.w - rad * 1.2f, r.h * 0.42f), rad * 0.8f, FeRGB(0xFFFFFF, fEnabled ? 0.16f : 0.05f), FeRGB(0xFFFFFF, 0.0f));
		cText = fEnabled ? ColInk : FeRGB(0xB9A78F);
		fFont = SDL_max(17.0f, 22 * S);
		}
	else if (iStyle == BTN_SECONDARY)
		{
		float a = fDown ? 0.20f : fHot ? 0.15f : 0.09f;
		G.FillRound(r, rad, FeRGB(0xFFFFFF, a), FeRGB(0xFFFFFF, a * 0.7f));
		G.StrokeRound(r, rad, 1.0f, FeRGB(0xF4BE52, fHot ? 0.45f : 0.25f));
		if (!fEnabled) cText = ColDim;
		}
	else
		{
		if (fHot || fDown) G.FillRound(r, rad, FeRGB(0xFFFFFF, fDown ? 0.14f : 0.08f));
		}
	float tw = sLabel.empty() ? 0 : G.TextWidth(fFont, sLabel);
	float isz = fFont * 0.9f, gap = sLabel.empty() ? 0 : 10 * S;
	float total = tw + (iIcon ? isz + gap : 0);
	float x = r.CX() - total / 2;
	if (iIcon) { Icon(iIcon, x + isz / 2, r.CY(), isz, cText); x += isz + gap; }
	if (!sLabel.empty()) G.Text(fFont, x, r.CY() - G.LineHeight(fFont) / 2, sLabel, cText, FE_LEFT, r.w - 8);
	FocusRing(id, r, rad);
	return fClick;
	}

int FeMenu::Segmented(uint32_t id, const FeRect &r, const std::vector<std::string> &rLabels, int iCur)
	{
	int iResult = -1;
	float rad = SDL_min(r.h / 2, 12 * S);
	G.FillRound(r, rad, FeRGB(0x000000, 0.28f));
	G.StrokeRound(r, rad, 1.0f, FeRGB(0xF4BE52, 0.18f));
	float fFont = SDL_max(14.0f, 17 * S);
	/* segment widths follow the label widths */
	std::vector<float> Wd; float fSum = 0;
	for (const std::string &s : rLabels) { Wd.push_back(G.TextWidth(fFont, s) + 28 * S); fSum += Wd.back(); }
	float x = r.x;
	for (size_t i = 0; i < rLabels.size(); i++)
		{
		float w = Wd[i] / fSum * r.w;
		FeRect sr(x + 3, r.y + 3, w - 6, r.h - 6);
		uint32_t sid = id ^ Hash("seg", (int) i);
		bool fHot = false, fDown = false;
		if (Clickable(sid, sr, &fHot, &fDown)) iResult = (int) i;
		if ((int) i == iCur)
			{
			G.FillRound(sr, rad - 2, ColGold, ColGold2);
			G.Text(fFont, sr.CX(), sr.CY() - G.LineHeight(fFont) / 2, rLabels[i], ColInk, FE_CENTER, sr.w - 4);
			}
		else
			{
			if (fHot || fDown) G.FillRound(sr, rad - 2, FeRGB(0xFFFFFF, fDown ? 0.14f : 0.07f));
			G.Text(fFont, sr.CX(), sr.CY() - G.LineHeight(fFont) / 2, rLabels[i], ColMuted, FE_CENTER, sr.w - 4);
			}
		FocusRing(sid, sr, rad - 2);
		x += w;
		}
	return iResult;
	}

void FeMenu::PlayerHead(int iColor, const FeRect &r)
	{
	SDL_Texture *pHeads = Graphic("Player.bmp", true);
	if (!pHeads) { G.FillCircle(r.CX(), r.CY(), r.w / 2, ColGold); return; }
	float tw, th; SDL_GetTextureSize(pHeads, &tw, &th);
	int n = SDL_max(1, (int) (tw / th));
	/* Player.bmp phases: two neutral heads, then one per player color (as C4Menu does) */
	SDL_FRect src = { th * SDL_clamp(iColor + 2, 0, n - 1), 0, th, th };
	G.Image(pHeads, r, 1, &src);
	}

/* ========================================================== background === */

void FeMenu::DrawBackground()
	{
	float W = G.W, H = G.H;
	/* dusk sky */
	G.FillRect(FeRect(0, 0, W, H * 0.30f), FeRGB(0x14162B), FeRGB(0x3A2440));
	G.FillRect(FeRect(0, H * 0.30f, W, H * 0.30f + 1), FeRGB(0x3A2440), FeRGB(0xC86A45));
	G.FillRect(FeRect(0, H * 0.60f, W, H * 0.40f + 1), FeRGB(0xC86A45), FeRGB(0xE89A5C));
	/* low sun with a soft glow */
	float sx = W * 0.72f, sy = H * 0.58f;
	G.Shadow(FeRect(sx - H * 0.30f, sy - H * 0.30f, H * 0.60f, H * 0.60f), H * 0.30f, H * 0.30f, FeRGB(0xFFC070, 0.22f));
	G.FillCircle(sx, sy, H * 0.10f, FeRGB(0xFFD58A, 0.85f));
	/* a few stars */
	for (int i = 0; i < 40; i++)
		{
		float x = SDL_fmodf(i * 137.5f * 7.31f, W), y = SDL_fmodf(i * 91.7f * 3.17f, H * 0.32f);
		float a = 0.25f + 0.25f * SDL_sinf(Time * 1.3f + i);
		G.FillCircle(x, y, 1.1f, FeRGB(0xFFF3D6, a * (1 - y / (H * 0.35f))));
		}
	/* rolling hills, three layers, slowly drifting */
	struct Layer { float base, amp, freq, speed; uint32_t top, bottom; };
	const Layer L[3] = {
		{ 0.62f, 0.05f, 2.3f, 0.010f, 0x7A4848, 0x5C3338 },
		{ 0.72f, 0.045f, 3.1f, 0.018f, 0x5A3026, 0x3E2119 },
		{ 0.83f, 0.04f, 4.2f, 0.028f, 0x3A2116, 0x1F120B } };
	for (int l = 0; l < 3; l++)
		{
		std::vector<SDL_FPoint> pts;
		int n = 64;
		for (int i = 0; i <= n; i++)
			{
			float x = W * i / n;
			float u = x / W * L[l].freq * 6.2832f + Time * L[l].speed * 6.2832f + l * 1.7f;
			float y = H * (L[l].base + L[l].amp * (0.6f * SDL_sinf(u) + 0.4f * SDL_sinf(u * 2.37f + 0.8f)));
			pts.push_back({ x, y });
			}
		G.FillBand(pts, H, FeRGB(L[l].top), FeRGB(L[l].bottom));
		}
	/* earth texture over the nearest layer */
	if (SDL_Texture *pRock = Graphic("Background.bmp"))
		{
		FeColor mod = FeRGB(0xC08050, 0.22f);
		G.ImageTiled(pRock, FeRect(0, H * 0.86f, W, H * 0.14f + 1), 1.0f, mod);
		}
	/* vignette */
	G.FillRect(FeRect(0, 0, W, H * 0.25f), FeRGB(0x000000, 0.35f), FeRGB(0x000000, 0.0f));
	G.FillRect(FeRect(0, H * 0.75f, W, H * 0.25f + 1), FeRGB(0x000000, 0.0f), FeRGB(0x000000, 0.45f));
	}

/* ============================================================== header === */

void FeMenu::DrawHeader()
	{
	float m = 16 * S, hh = SDL_max(52.0f, 64 * S);
	/* logo: a clonk head and the name */
	float hs = hh * 0.62f;
	PlayerHead(3, FeRect(m, (hh - hs) / 2 + 4 * S, hs, hs));
	float fLogo = SDL_max(22.0f, 30 * S);
	float x = m + hs + 10 * S;
	float ly = hh / 2 - G.LineHeight(fLogo) / 2 - (G.W > 700 ? 5 * S : 0) + 4 * S;
	float w = G.Text(fLogo, x, ly, "Open", ColCream);
	G.Text(fLogo, x + w, ly, "Planet", ColGold);
	if (G.W > 700) G.Text(SDL_max(10.0f, 11.5f * S), x + 1, ly + G.LineHeight(fLogo) - 4 * S, T(S_SUBTITLE), FeAlpha(ColMuted, 0.85f));
	/* tabs */
	float fTab = SDL_max(15.0f, 19 * S);
	float th = SDL_max(44.0f, 46 * S);
	float qw = th;
	float tx = G.W - m - qw - 10 * S;
	const int TabIcon[TAB_COUNT] = { 0, 0, 0 };
	(void) TabIcon;
	std::vector<FeRect> rects(TAB_COUNT);
	for (int t = TAB_COUNT - 1; t >= 0; t--)
		{
		const char *szLabel = T(t == TAB_PLAY ? S_PLAY : t == TAB_PLAYERS ? S_PLAYERS : S_OPTIONS);
		float tw = G.TextWidth(fTab, szLabel) + 36 * S;
		if (t == TAB_PLAYERS && !SelPlayers.empty()) tw += 26 * S;
		tx -= tw;
		rects[t] = FeRect(tx, (hh - th) / 2 + 4 * S, tw, th);
		tx -= 6 * S;
		}
	/* animated pill behind the current tab */
	float target = (float) Tab;
	TabAnim += (target - TabAnim) * 0.25f;
	int i0 = SDL_clamp((int) SDL_floorf(TabAnim), 0, TAB_COUNT - 1), i1 = SDL_min(i0 + 1, TAB_COUNT - 1);
	float f = TabAnim - i0;
	FeRect pr(rects[i0].x + (rects[i1].x - rects[i0].x) * f, rects[i0].y, rects[i0].w + (rects[i1].w - rects[i0].w) * f, rects[i0].h);
	G.FillRound(pr, th / 2, FeRGB(0xF4BE52, 0.20f), FeRGB(0xDD8130, 0.16f));
	G.StrokeRound(pr, th / 2, 1.2f, FeRGB(0xF4BE52, 0.55f));
	for (int t = 0; t < TAB_COUNT; t++)
		{
		uint32_t id = Hash("tab", t);
		bool fHot = false, fDown = false;
		if (Clickable(id, rects[t], &fHot, &fDown)) SwitchTab(t);
		if ((fHot || fDown) && t != Tab) G.FillRound(rects[t], th / 2, FeRGB(0xFFFFFF, fDown ? 0.12f : 0.06f));
		const char *szLabel = T(t == TAB_PLAY ? S_PLAY : t == TAB_PLAYERS ? S_PLAYERS : S_OPTIONS);
		FeColor c = t == Tab ? ColCream : ColMuted;
		float lx = rects[t].x + 18 * S;
		G.Text(fTab, lx, rects[t].CY() - G.LineHeight(fTab) / 2, szLabel, c);
		if (t == TAB_PLAYERS && !SelPlayers.empty())
			{
			float bx = lx + G.TextWidth(fTab, szLabel) + 14 * S, br = 10 * S;
			G.FillCircle(bx, rects[t].CY(), br, ColGold);
			char sz[8]; SDL_snprintf(sz, sizeof(sz), "%d", (int) SelPlayers.size());
			float fb = SDL_max(11.0f, 13 * S);
			G.Text(fb, bx, rects[t].CY() - G.LineHeight(fb) / 2, sz, ColInk, FE_CENTER);
			}
		FocusRing(id, rects[t], th / 2);
		}
	/* quit */
	FeRect qr(G.W - m - qw, (hh - th) / 2 + 4 * S, qw, th);
	if (Button(Hash("quit"), qr, "", BTN_GHOST, true, ICON_CLOSE)) OpenDialog(DLG_QUIT, Hash("quit_no"));
	}

/* ================================================================ play === */

void FeMenu::DrawPlay(const FeRect &area)
	{
	FeItem *pFolder = nullptr;
	std::vector<FeItem> &List = *CurrentList(&pFolder);
	if (SelItem >= (int) List.size()) SelItem = List.empty() ? -1 : 0;
	float gap = 14 * S;
	bool fNarrow = area.w < 700;
	float lw = SDL_clamp(area.w * (fNarrow ? 0.42f : 0.38f), 240.0f, 460 * S);
	FeRect lr(area.x, area.y, lw, area.h), dr(area.x + lw + gap, area.y, area.w - lw - gap, area.h);

	/* ---- list ---- */
	float rad = 18 * S;
	Panel(lr, rad);
	float hh = SDL_max(48.0f, 54 * S);
	FeRect hr(lr.x + 8 * S, lr.y + 6 * S, lr.w - 16 * S, hh - 6 * S);
	float fHead = SDL_max(15.0f, 18 * S);
	if (pFolder)
		{
		if (Button(Hash("up"), FeRect(hr.x, hr.y, hr.h, hr.h), "", BTN_GHOST, true, ICON_BACK)) Back();
		G.Text(fHead, hr.x + hr.h + 6 * S, hr.CY() - G.LineHeight(fHead) / 2, pFolder->Title, ColCream, FE_LEFT, hr.w - hr.h - 12 * S);
		}
	else
		G.Text(fHead, hr.x + 10 * S, hr.CY() - G.LineHeight(fHead) / 2, T(S_ALL), ColMuted, FE_LEFT, hr.w - 20 * S);
	G.FillRect(FeRect(lr.x + 14 * S, lr.y + hh + 2 * S, lr.w - 28 * S, 1), FeRGB(0xF4BE52, 0.14f));
	FeRect la(lr.x + 6 * S, lr.y + hh + 6 * S, lr.w - 12 * S, lr.h - hh - 12 * S);
	float rh = SDL_max(52.0f, 70 * S), rgap = 4 * S;
	uint32_t idList = Hash("list");
	BeginScroll(idList, la, List.size() * (rh + rgap) + rgap);
	float y = la.y + rgap - ScrollPos(idList);
	float fTitle = SDL_max(15.0f, 18.5f * S), fSub = SDL_max(11.5f, 13.5f * S);
	for (int i = 0; i < (int) List.size(); i++, y += rh + rgap)
		{
		FeItem &It = List[i];
		FeRect r(la.x + 4 * S, y, la.w - 8 * S, rh);
		if (r.Bottom() < la.y - rh || r.y > la.Bottom() + rh) { Clickable(Hash("row", i), r); continue; }
		uint32_t id = Hash("row", i);
		bool fHot = false, fDown = false;
		if (Clickable(id, r, &fHot, &fDown))
			{
			if (It.Folder) OpenFolder(i);
			else if (SelItem == i && (PDouble || (KeyNav && Activate == id))) { SelItem = i; TryStart(); }
			else { SelItem = i; Scrolls[Hash("desc")].pos = 0; }
			}
		/* keyboard / gamepad: the focused row is the selected one */
		if (KeyNav && Focus == id && SelItem != i && !Activate) { SelItem = i; Scrolls[Hash("desc")].pos = 0; }
		bool fSel = i == SelItem;
		float rr = 12 * S;
		if (fSel) { G.FillRound(r, rr, FeRGB(0xF4BE52, 0.22f), FeRGB(0xDD8130, 0.14f)); G.StrokeRound(r, rr, 1.2f, FeRGB(0xF4BE52, 0.5f)); }
		else if (fDown) G.FillRound(r, rr, FeRGB(0xFFFFFF, 0.10f));
		else if (fHot) G.FillRound(r, rr, FeRGB(0xFFFFFF, 0.05f));
		/* thumbnail */
		float th = rh - 14 * S, tw = th * 4 / 3;
		FeRect tr(r.x + 8 * S, r.y + 7 * S, tw, th);
		SDL_Texture *pT = GetTex("item:" + It.Path, It.TitleBmp, 14);
		if (pT) G.ImageCover(pT, tr, It.Locked ? 0.45f : 1.0f);
		else { G.FillRound(tr, 8 * S, FeRGB(0x4A3426), FeRGB(0x2E2018)); Icon(It.Folder ? ICON_FOLDER : ICON_PLAY, tr.CX(), tr.CY(), th * 0.45f, FeAlpha(ColGold, 0.6f)); }
		G.StrokeRound(tr, 8 * S, 1.0f, FeRGB(0x000000, 0.35f));
		/* texts */
		float tx = tr.Right() + 12 * S, tmax = r.Right() - tx - (It.Folder ? 30 * S : 12 * S);
		float ty = r.CY() - (G.LineHeight(fTitle) + G.LineHeight(fSub)) / 2;
		G.Text(fTitle, tx, ty, It.Title, It.Locked ? ColDim : ColCream, FE_LEFT, tmax);
		char szSub[128];
		if (It.Folder) SDL_snprintf(szSub, sizeof(szSub), T(It.ChildCount == 1 ? S_ONE_SCENARIO : S_N_SCENARIOS), It.ChildCount);
		else if (It.Locked) SDL_strlcpy(szSub, T(S_LOCKED), sizeof(szSub));
		else if (It.MaxPlayer <= 1) SDL_strlcpy(szSub, T(S_ONE_PLAYER), sizeof(szSub));
		else SDL_snprintf(szSub, sizeof(szSub), T(S_UPTO_N), It.MaxPlayer);
		float sx = tx;
		if (It.Locked) { Icon(ICON_LOCK, sx + fSub * 0.45f, ty + G.LineHeight(fTitle) + G.LineHeight(fSub) / 2, fSub * 0.9f, ColDim); sx += fSub * 1.1f; }
		G.Text(fSub, sx, ty + G.LineHeight(fTitle), szSub, fSel ? ColGold : ColMuted, FE_LEFT, tmax);
		if (It.Folder) Icon(ICON_CHEVRON, r.Right() - 18 * S, r.CY(), 18 * S, ColMuted);
		FocusRing(id, r, rr);
		}
	if (List.empty())
		{
		std::vector<std::string> L = G.Wrap(fSub, T(S_EMPTY), la.w - 32 * S);
		for (size_t i = 0; i < L.size(); i++) G.Text(fSub, la.x + 16 * S, la.y + 16 * S + i * G.LineHeight(fSub), L[i], ColMuted);
		float bh = SDL_max(46.0f, 52 * S);
		FeRect sb(la.x + 16 * S, la.y + 28 * S + L.size() * G.LineHeight(fSub), SDL_min(la.w - 32 * S, 300 * S), bh);
		if (Button(Hash("setup_open"), sb, T(S_SETUP), BTN_PRIMARY)) OpenSetup(false);
		}
	EndScroll();

	/* ---- detail ---- */
	Panel(dr, rad);
	FeItem *pSel = SelectedItem();
	float p = 20 * S;
	FeRect inner = dr.Inset(p);
	float bb = SDL_max(56.0f, 64 * S);
	FeRect bar(inner.x, inner.Bottom() - bb, inner.w, bb);
	if (pSel)
		{
		/* image + title block */
		float ih = SDL_min(inner.h * 0.44f, inner.w * 0.42f * 0.75f), iw = ih * 4 / 3;
		FeRect ir(inner.x, inner.y, iw, ih);
		SDL_Texture *pT = GetTex("item:" + pSel->Path, pSel->TitleBmp, 14);
		G.Shadow(FeRect(ir.x, ir.y + 6 * S, ir.w, ir.h), 12 * S, 20 * S, FeRGB(0x000000, 0.5f));
		if (pT) G.ImageCover(pT, ir, pSel->Locked ? 0.5f : 1.0f);
		else { G.FillRound(ir, 12 * S, FeRGB(0x4A3426), FeRGB(0x2E2018)); Icon(pSel->Folder ? ICON_FOLDER : ICON_PLAY, ir.CX(), ir.CY(), ih * 0.35f, FeAlpha(ColGold, 0.5f)); }
		G.StrokeRound(ir, 12 * S, 1.0f, FeRGB(0xF4BE52, 0.25f));
		if (pSel->Locked)
			{
			G.FillCircle(ir.CX(), ir.CY(), ih * 0.2f, FeRGB(0x000000, 0.55f));
			Icon(ICON_LOCK, ir.CX(), ir.CY(), ih * 0.2f, ColCream);
			}
		float tx = ir.Right() + 18 * S, tw = inner.Right() - tx;
		float fBig = SDL_max(20.0f, 32 * S);
		std::vector<std::string> TL = G.Wrap(fBig, pSel->Title, tw);
		if (TL.size() > 2) { TL.resize(2); TL[1] = G.Ellipsize(fBig, TL[1] + " ...", tw); }
		float ty = inner.y + 2 * S;
		G.Text(SDL_max(11.0f, 12.5f * S), tx, ty, pSel->Folder ? T(S_FOLDER) : T(S_SCENARIO), ColGold);
		ty += G.LineHeight(SDL_max(11.0f, 12.5f * S));
		for (const std::string &s : TL) { G.Text(fBig, tx, ty, s, ColCream); ty += G.LineHeight(fBig) * 0.95f; }
		ty += 6 * S;
		/* meta chips */
		char szMeta[128];
		if (pSel->Folder) SDL_snprintf(szMeta, sizeof(szMeta), T(pSel->ChildCount == 1 ? S_ONE_SCENARIO : S_N_SCENARIOS), pSel->ChildCount);
		else if (pSel->MaxPlayer <= 1) SDL_strlcpy(szMeta, T(S_ONE_PLAYER), sizeof(szMeta));
		else SDL_snprintf(szMeta, sizeof(szMeta), T(S_UPTO_N), pSel->MaxPlayer);
		float fChip = SDL_max(12.0f, 14 * S), ch = G.LineHeight(fChip) + 10 * S;
		float cw = G.TextWidth(fChip, szMeta) + 24 * S;
		if (ty + ch < ir.Bottom() + 4)
			{
			G.FillRound(FeRect(tx, ty, cw, ch), ch / 2, FeRGB(0xFFFFFF, 0.08f));
			G.Text(fChip, tx + 12 * S, ty + 5 * S, szMeta, ColMuted);
			if (pSel->Locked)
				{
				float lx = tx + cw + 8 * S, lw2 = G.TextWidth(fChip, T(S_LOCKED)) + 24 * S + fChip;
				G.FillRound(FeRect(lx, ty, lw2, ch), ch / 2, FeRGB(0xE56B55, 0.22f));
				Icon(ICON_LOCK, lx + 12 * S + fChip * 0.4f, ty + ch / 2, fChip * 0.8f, ColRed);
				G.Text(fChip, lx + 12 * S + fChip, ty + 5 * S, T(S_LOCKED), ColRed);
				}
			}
		/* description */
		FeRect da(inner.x, ir.Bottom() + 16 * S, inner.w, bar.y - 10 * S - (ir.Bottom() + 16 * S));
		if (da.h > 20)
			{
			float fDesc = SDL_max(13.5f, 16 * S), lh = G.LineHeight(fDesc) * 1.1f;
			std::string sDesc = pSel->Desc.empty() ? T(S_NO_DESC) : pSel->Desc;
			if (pSel->Locked) sDesc = std::string(T(S_LOCKED_HINT)) + "\n\n" + sDesc;
			std::vector<std::string> DL = G.Wrap(fDesc, sDesc, da.w - 14 * S);
			uint32_t idDesc = Hash("desc");
			BeginScroll(idDesc, da, DL.size() * lh);
			float yy = da.y - ScrollPos(idDesc);
			for (const std::string &s : DL)
				{
				if (yy + lh > da.y && yy < da.Bottom()) G.Text(fDesc, da.x, yy, s, s.empty() ? ColMuted : FeMix(ColCream, ColMuted, 0.35f));
				yy += lh;
				}
			EndScroll();
			/* fade at the bottom edge when there is more */
			if (Scrolls[idDesc].max > 0 && ScrollPos(idDesc) < Scrolls[idDesc].max - 1)
				G.FillRect(FeRect(da.x, da.Bottom() - 18 * S, da.w - 8 * S, 18 * S), FeRGB(0x1B120C, 0.0f), FeRGB(0x1B120C, 0.9f));
			}
		}

	/* ---- bottom bar: players + start ---- */
	G.FillRect(FeRect(bar.x, bar.y - 8 * S, bar.w, 1), FeRGB(0xF4BE52, 0.12f));
	float sw = SDL_clamp(bar.w * 0.36f, 150.0f, 260 * S);
	FeRect sr(bar.Right() - sw, bar.y + 4 * S, sw, bar.h - 4 * S);
	bool fCanStart = pSel && (pSel->Folder || !pSel->Locked);
	std::string sStart = pSel && pSel->Folder ? T(S_OPEN) : T(S_START);
	if (Button(Hash("start"), sr, sStart, BTN_PRIMARY, fCanStart, pSel && pSel->Folder ? ICON_CHEVRON : ICON_PLAY)) TryStart();
	/* developer mode (desktop only): opens the scenario in the editor */
	float ew = 0;
#if !defined(SDL_PLATFORM_IOS) && !defined(SDL_PLATFORM_ANDROID)
	if (pSel && !pSel->Folder)
		{
		ew = SDL_max(80.0f, 96 * S);
		if (Button(Hash("editor"), FeRect(sr.x - ew - 10 * S, sr.y, ew, sr.h), "Editor", BTN_SECONDARY, !pSel->Locked)) TryStart(true);
		ew += 10 * S;
		}
#endif
	/* network game dialog */
	float nw = SDL_clamp(G.TextWidth(SDL_max(15.0f, 19 * S), NT(N_BUTTON)) + 36 * S, 100.0f, 200 * S);
	FeRect nr(sr.x - ew - 10 * S - nw, sr.y, nw, sr.h);
	if (Button(Hash("net_open"), nr, NT(N_BUTTON), BTN_SECONDARY))
		{ OpenDialog(DLG_NETWORK, Hash("net_mode")); Net.Open(); UpdateTextInput(); }
	/* selected players as heads; tap opens the players tab */
	FeRect pr(bar.x, bar.y + 4 * S, nr.x - bar.x - 14 * S, bar.h - 4 * S);
	bool fHot = false, fDown = false;
	uint32_t idPl = Hash("plrbar");
	if (Clickable(idPl, pr, &fHot, &fDown)) SwitchTab(TAB_PLAYERS);
	G.FillRound(pr, 14 * S, FeRGB(0xFFFFFF, fDown ? 0.12f : fHot ? 0.08f : 0.04f));
	float fName = SDL_max(13.0f, 15 * S);
	float hx = pr.x + 10 * S, hsz = pr.h - 16 * S;
	int iMax = pSel && !pSel->Folder ? pSel->MaxPlayer : C4S_MaxPlayer;
	if (SelPlayers.empty())
		{
		Icon(ICON_PLUS, hx + hsz / 2, pr.CY(), hsz * 0.5f, ColGold);
		G.Text(fName, hx + hsz + 8 * S, pr.CY() - G.LineHeight(fName) / 2, T(S_CHOOSE_PLAYERS), ColGold, FE_LEFT, pr.Right() - hx - hsz - 16 * S);
		}
	else
		{
		int n = 0, iTotal = 0;
		for (const std::string &sFile : SelPlayers)
			for (const FePlayer &pl : Cat.Players)
				if (pl.FileName == sFile) iTotal++;
		/* names only if all of them fit, else heads (a missing second player looks like a mistake) */
		bool fNames = SelPlayers.size() <= 2;
		if (fNames)
			{
			float fTotal = 10 * S;
			for (const std::string &sFile : SelPlayers)
				for (const FePlayer &pl : Cat.Players)
					if (pl.FileName == sFile) fTotal += hsz + 18 * S + SDL_min(G.TextWidth(fName, pl.Name), 120 * S);
			if (fTotal > pr.w && SelPlayers.size() > 1) fNames = false;
			}
		for (const std::string &sFile : SelPlayers)
			for (const FePlayer &pl : Cat.Players)
				if (pl.FileName == sFile)
					{
					bool fOut = iMax > 0 && n >= iMax;
					float nw = fNames ? SDL_min(G.TextWidth(fName, pl.Name), 120 * S) + 8 * S : 0;
					/* no room for the next head: say how many more join ("+1") instead of dropping them silently */
					int iLeft = iTotal - n;
					float fMore = iLeft > 1 ? G.TextWidth(fName, "+9") + 6 * S : 0;
					if (hx + hsz + nw + fMore > pr.Right() - 6 * S)
						{
						if (n > 0) G.Text(fName, hx, pr.CY() - G.LineHeight(fName) / 2, "+" + std::to_string(iLeft), ColGold);
						break;
						}
					G.FillCircle(hx + hsz / 2, pr.CY(), hsz / 2, FeRGB(0x000000, 0.3f));
					PlayerHead(pl.Color, FeRect(hx + hsz * 0.1f, pr.CY() - hsz * 0.4f, hsz * 0.8f, hsz * 0.8f));
					if (fOut) { G.FillCircle(hx + hsz / 2, pr.CY(), hsz / 2, FeRGB(0x1A110C, 0.6f)); }
					hx += hsz + 4 * S;
					if (nw > 0) { G.Text(fName, hx, pr.CY() - G.LineHeight(fName) / 2, pl.Name, fOut ? ColDim : ColCream, FE_LEFT, nw); hx += nw + 6 * S; }
					n++;
					}
		if (iMax > 0 && (int) SelPlayers.size() > iMax && hx < pr.Right() - 40 * S)
			{
			char sz[96]; SDL_snprintf(sz, sizeof(sz), T(S_TOO_MANY), iMax);
			G.Text(SDL_max(11.0f, 12 * S), hx + 4 * S, pr.CY() - G.LineHeight(SDL_max(11.0f, 12 * S)) / 2, sz, ColRed, FE_LEFT, pr.Right() - hx - 10 * S);
			}
		}
	FocusRing(idPl, pr, 14 * S);
	}

/* ============================================================= players === */

void FeMenu::DrawPlayers(const FeRect &area)
	{
	float rad = 18 * S;
	Panel(area, rad);
	FeRect inner = area.Inset(18 * S);
	float fHint = SDL_max(13.0f, 15.5f * S);
	G.Text(fHint, inner.x + 4 * S, inner.y, T(S_PLAYERS_HINT), ColMuted, FE_LEFT, inner.w - 8 * S);
	float top = inner.y + G.LineHeight(fHint) + 12 * S;
	FeRect ga(inner.x - 6 * S, top, inner.w + 12 * S, inner.Bottom() - top + 6 * S);
	float minw = 190 * S;
	int cols = SDL_max(2, (int) ((ga.w - 12 * S) / minw));
	float gap = 14 * S;
	float cw = (ga.w - 12 * S - gap * (cols - 1)) / cols;
	float imgH = (cw - 16 * S) * 0.75f;
	float fName = SDL_max(15.0f, 19 * S), fSub = SDL_max(11.0f, 12.5f * S);
	float chh = 10 * S + imgH + 8 * S + G.LineHeight(fName) + G.LineHeight(fSub) + 10 * S;
	int n = (int) Cat.Players.size() + 1;
	int rows = (n + cols - 1) / cols;
	uint32_t idGrid = Hash("grid");
	BeginScroll(idGrid, ga, rows * (chh + gap) + 6 * S);
	float y0 = ga.y + 6 * S - ScrollPos(idGrid);
	for (int i = 0; i < n; i++)
		{
		int c = i % cols, r = i / cols;
		FeRect cr(ga.x + 6 * S + c * (cw + gap), y0 + r * (chh + gap), cw, chh);
		uint32_t id = Hash("plr", i);
		bool fHot = false, fDown = false;
		bool fClick = Clickable(id, cr, &fHot, &fDown);
		float cr_rad = 14 * S;
		if (i == n - 1)
			{
			/* "new player" card */
			if (fClick) OpenPlayerDialog(-1);
			G.FillRound(cr, cr_rad, FeRGB(0xFFFFFF, fDown ? 0.12f : fHot ? 0.08f : 0.04f));
			G.StrokeRound(cr, cr_rad, 1.5f, FeRGB(0xF4BE52, fHot ? 0.6f : 0.35f));
			float pr = SDL_min(cw, chh) * 0.18f;
			G.FillCircle(cr.CX(), cr.CY() - pr * 0.5f, pr, FeRGB(0xF4BE52, 0.18f));
			Icon(ICON_PLUS, cr.CX(), cr.CY() - pr * 0.5f, pr, ColGold);
			G.Text(fName, cr.CX(), cr.CY() + pr * 0.8f, T(S_NEW_PLAYER), ColGold, FE_CENTER, cw - 16 * S);
			FocusRing(id, cr, cr_rad);
			continue;
			}
		FePlayer &P = Cat.Players[i];
		int iOrder = -1;
		for (int k = 0; k < (int) SelPlayers.size(); k++) if (SelPlayers[k] == P.FileName) iOrder = k;
		if (fClick)
			{
			if (iOrder >= 0) SelPlayers.erase(SelPlayers.begin() + iOrder);
			else SelPlayers.push_back(P.FileName);
			SaveConfig();
			}
		bool fSel = iOrder >= 0;
		if (fSel) { G.FillRound(cr, cr_rad, FeRGB(0xF4BE52, 0.24f), FeRGB(0xDD8130, 0.16f)); G.StrokeRound(cr, cr_rad, 2.0f, FeRGB(0xF4BE52, 0.85f)); }
		else { G.FillRound(cr, cr_rad, FeRGB(0xFFFFFF, fDown ? 0.12f : fHot ? 0.08f : 0.045f)); G.StrokeRound(cr, cr_rad, 1.0f, FeRGB(0xF4BE52, 0.15f)); }
		FeRect ir(cr.x + 8 * S, cr.y + 8 * S, cw - 16 * S, imgH);
		SDL_Texture *pT = GetTex("plr:" + P.Path, P.Portrait, 12);
		if (!pT)
			{
			std::string sKey = "plr:default";
			if (!Tex.count(sKey))
				{
				std::vector<uint8_t> Data;
				C4Group Grp;
				if (Grp.Open(C4CFN_Graphics))
					{
					BYTE *pBuf = nullptr; int iSize = 0;
					if (Grp.LoadEntry("Portrait1.bmp", &pBuf, &iSize)) { Data.assign(pBuf, pBuf + iSize); delete [] pBuf; }
					Grp.Close();
					}
				Tex[sKey] = G.LoadBMP(Data, 12);
				}
			pT = Tex[sKey];
			}
		if (pT) G.ImageCover(pT, ir, fSel ? 1.0f : 0.85f);
		G.StrokeRound(ir, 10 * S, 1.0f, FeRGB(0x000000, 0.35f));
		/* color head and name */
		float hs = G.LineHeight(fName);
		float ny = ir.Bottom() + 8 * S;
		PlayerHead(P.Color, FeRect(cr.x + 10 * S, ny, hs, hs));
		G.Text(fName, cr.x + 14 * S + hs, ny, P.Name, ColCream, FE_LEFT, cw - 28 * S - hs);
		char szSub[96];
		SDL_snprintf(szSub, sizeof(szSub), T(S_ROUNDS), P.Rounds, P.RoundsWon);
		std::string sSub = P.RankName.empty() ? std::string(szSub) : P.RankName + "  ·  " + szSub;
		G.Text(fSub, cr.x + 12 * S, ny + G.LineHeight(fName), sSub, ColMuted, FE_LEFT, cw - 24 * S);
		/* order badge */
		if (fSel)
			{
			float br = 15 * S;
			G.Shadow(FeRect(ir.Right() - 2 * br - 4 * S, ir.y + 4 * S + 3 * S, 2 * br, 2 * br), br, 8 * S, FeRGB(0x000000, 0.5f));
			G.FillCircle(ir.Right() - br - 4 * S, ir.y + br + 4 * S, br, ColGold);
			char sz[8]; SDL_snprintf(sz, sizeof(sz), "%d", iOrder + 1);
			float fb = SDL_max(12.0f, 16 * S);
			G.Text(fb, ir.Right() - br - 4 * S, ir.y + br + 4 * S - G.LineHeight(fb) / 2, sz, ColInk, FE_CENTER);
			}
		FocusRing(id, cr, cr_rad);
		/* edit button: round, top left on the portrait */
		float eb = 44;
		FeRect er(ir.x + 2 * S, ir.y + 2 * S, eb, eb);
		uint32_t idEdit = Hash("edit", i);
		bool fEH = false, fED = false;
		if (Clickable(idEdit, er, &fEH, &fED)) OpenPlayerDialog(i);
		G.FillCircle(er.CX(), er.CY(), 15 * S, FeRGB(0x1A110C, fED ? 0.9f : fEH ? 0.8f : 0.55f));
		Icon(ICON_EDIT, er.CX(), er.CY(), 16 * S, ColCream);
		FocusRing(idEdit, FeRect(er.CX() - 15 * S, er.CY() - 15 * S, 30 * S, 30 * S), 15 * S);
		}
	EndScroll();
	}

/* ============================================================= options === */

void FeMenu::DrawOptions(const FeRect &area)
	{
	float rad = 18 * S;
	float w = SDL_min(area.w, 760 * S);
	FeRect pr(area.CX() - w / 2, area.y, w, area.h);
	Panel(pr, rad);
	FeRect inner = pr.Inset(22 * S, 18 * S);
	float rowH = SDL_max(54.0f, 62 * S), segH = SDL_max(44.0f, 46 * S);
	float fLabel = SDL_max(15.0f, 19 * S);
	struct Row { int label; std::vector<std::string> opts; int cur; };
	bool fFull = PortPreferFullscreen();
	std::vector<Row> Rows = {
		{ S_LANGUAGE, { "Deutsch", "English" }, Lang == "US" ? 1 : 0 },
		{ S_DISPLAY, { T(S_FULLSCREEN), T(S_WINDOW) }, fFull ? 0 : 1 },
		{ S_MUSIC, { T(S_ON), T(S_OFF) }, Config.Sound.RXMusic ? 0 : 1 },
		{ S_SOUND, { T(S_ON), T(S_OFF) }, Config.Sound.RXSound ? 0 : 1 },
		{ S_RESOLUTION, { "Auto", "640×480", "800×600", "1024×768" },
		  Config.Graphics.Resolution == C4RES_Auto ? 0 : SDL_clamp(Config.Graphics.Resolution, 1, 3) },
		{ S_KEYBOARD, { T(S_KBD_CLASSIC), T(S_KBD_WASD) }, Config.Kbd1Layout == 1 ? 1 : 0 } };
	uint32_t idOpt = Hash("opts");
	float fNote = SDL_max(11.5f, 13 * S);
	/* no SoundFont: the music cannot play; say so (the switch above stays on) */
	std::vector<std::string> SfHint;
	if (!MidiAvailable())
		{
		std::string sFolder = PlatformMidiSoundFontFolder();
		char szBuf[1024]; SDL_snprintf(szBuf, sizeof szBuf, T(S_NO_SOUNDFONT), sFolder.c_str());
		SfHint = G.Wrap(fNote, szBuf, inner.w - 8 * S);
		}
	std::vector<std::string> KbdHelp = G.Wrap(fNote, T(Config.Kbd1Layout == 1 ? S_KBD_HELP_WASD : S_KBD_HELP_CLASSIC), inner.w - 8 * S);
	float content = (Rows.size() + 1) * rowH + 3 * G.LineHeight(fNote) + 30 * S + SfHint.size() * G.LineHeight(fNote) * 1.25f + (SfHint.empty() ? 0 : 6 * S + segH + 10 * S)
	              + KbdHelp.size() * G.LineHeight(fNote) * 1.25f + 10 * S;
	BeginScroll(idOpt, inner, content);
	float y = inner.y - ScrollPos(idOpt);
	float segW = SDL_min(inner.w * 0.58f, 420 * S);
	for (size_t i = 0; i < Rows.size(); i++, y += rowH)
		{
		G.Text(fLabel, inner.x + 4 * S, y + rowH / 2 - G.LineHeight(fLabel) / 2, T(Rows[i].label), ColCream, FE_LEFT, inner.w - segW - 20 * S);
		FeRect sr(inner.Right() - segW, y + (rowH - segH) / 2, segW, segH);
		int iNew = Segmented(Hash("opt", (int) i), sr, Rows[i].opts, Rows[i].cur);
		if (Rows[i].label == S_KEYBOARD)
			{
			/* what the keys do, right below the switch */
			float yh = y + rowH - 2 * S;
			for (const std::string &l : KbdHelp) { G.Text(fNote, inner.x + 4 * S, yh, l, ColMuted, FE_LEFT, inner.w); yh += G.LineHeight(fNote) * 1.25f; }
			y = yh + 10 * S - rowH;
			}
		if (i + 1 < Rows.size()) G.FillRect(FeRect(inner.x, y + rowH - 0.5f, inner.w, 1), FeRGB(0xF4BE52, 0.08f));
		if (iNew < 0 || iNew == Rows[i].cur) continue;
		switch (Rows[i].label)
			{
			case S_LANGUAGE:
				Lang = iNew ? "US" : "DE";
				SetStringResource(NULL, Lang == "US");
				SaveConfig();
				Rescan();
				break;
			case S_DISPLAY:
				PortSetPreferFullscreen(iNew == 0);
				PortSetWindowFullscreen(hWnd, iNew == 0);
				break;
			case S_MUSIC: Config.Sound.RXMusic = iNew == 0; SaveConfig(); break;
			case S_SOUND: Config.Sound.RXSound = iNew == 0; SaveConfig(); break;
			case S_RESOLUTION:
				Config.Graphics.Resolution = iNew == 0 ? C4RES_Auto : iNew; /* Auto: follows the window */
				Config.Graphics.DetermineResolution();
				SaveConfig();
				break;
			case S_KEYBOARD:
				Config.Kbd1Layout = iNew;
				Config.ApplyKbd1Layout(true);
				SaveConfig();
				break;
			}
		}
	/* game data */
	G.FillRect(FeRect(inner.x, y - 0.5f, inner.w, 1), FeRGB(0xF4BE52, 0.08f));
	G.Text(fLabel, inner.x + 4 * S, y + rowH / 2 - G.LineHeight(fLabel) / 2, T(S_DATA), ColCream, FE_LEFT, inner.w - segW - 20 * S);
	if (Button(Hash("opt_setup"), FeRect(inner.Right() - segW, y + (rowH - segH) / 2, segW, segH), T(S_SETUP_BTN), BTN_SECONDARY))
		OpenSetup(false);
	y += rowH;
	y += 16 * S;
	for (const std::string &sLine : SfHint) { G.Text(fNote, inner.x + 4 * S, y, sLine, ColGold, FE_LEFT, inner.w); y += G.LineHeight(fNote) * 1.25f; }
	if (!SfHint.empty())
		{
		y += 4 * S;
		if (Button(Hash("opt_music"), FeRect(inner.x + 4 * S, y, segW, segH), T(S_MUSIC_BTN), BTN_PRIMARY)) OpenSetup(true);
		y += segH + 12 * S;
		}
	G.Text(fNote, inner.x + 4 * S, y, T(S_OPTIONS_HINT), ColMuted, FE_LEFT, inner.w); y += G.LineHeight(fNote) * 1.4f;
	G.Text(fNote, inner.x + 4 * S, y, T(S_QUIT_HINT), ColMuted, FE_LEFT, inner.w); y += G.LineHeight(fNote) * 1.4f;
	std::string sPath = FeCp1252ToUtf8(Config.General.ExePath);
#ifndef _WIN32
	for (char &c : sPath) if (c == '\\') c = '/';
#endif
	std::string sData = std::string(T(S_DATA)) + ": " + sPath + "   ·   OpenPlanet Engine 4.90";
	G.Text(fNote, inner.x + 4 * S, y, sData, ColDim, FE_LEFT, inner.w);
	EndScroll();
	}

/* ============================================================= dialogs === */

void FeMenu::DrawPlayerDialog()
	{
	Layer = 1;
	G.FillRect(FeRect(0, 0, G.W, G.H), FeRGB(0x000000, 0.55f));
	float w = SDL_min(G.W - 32 * S, 600 * S);
	bool fNew = EditPlayer < 0;
	float fTitle = SDL_max(19.0f, 26 * S), fLabel = SDL_max(13.0f, 15 * S);
	float fieldH = SDL_max(46.0f, 52 * S), flagH = SDL_max(44.0f, 48 * S), segH = SDL_max(44.0f, 46 * S), btnH = SDL_max(46.0f, 52 * S);
	float pad = 22 * S, sp = 10 * S;
	float h = pad + G.LineHeight(fTitle) + sp + G.LineHeight(fLabel) + 4 * S + fieldH + sp + G.LineHeight(fLabel) + 4 * S + flagH + sp
	        + G.LineHeight(fLabel) + 4 * S + segH + sp + (DialogError.empty() ? 0 : G.LineHeight(fLabel) + 4 * S) + btnH + pad;
	float scale = 1;
	if (h > G.H - 16) scale = (G.H - 16) / h; /* tiny screens: squeeze the gaps */
	(void) scale;
	FeRect dr((G.W / 2) - w / 2, SDL_max(8.0f, G.H / 2 - h / 2), w, SDL_min(h, G.H - 16));
	Panel(dr, 20 * S, true);
	/* swallow clicks on the panel background */
	Clickable(Hash("dlgbg"), dr);
	FeRect in = dr.Inset(pad);
	float y = in.y;
	G.Text(fTitle, in.x, y, fNew ? T(S_NEW_PLAYER) : T(S_EDIT_PLAYER), ColCream);
	y += G.LineHeight(fTitle) + sp;
	/* name */
	G.Text(fLabel, in.x, y, T(S_NAME), ColGold); y += G.LineHeight(fLabel) + 4 * S;
	FeRect fr(in.x, y, in.w, fieldH);
	uint32_t idName = Hash("namefield");
	bool fHot = false, fDown = false;
	if (Clickable(idName, fr, &fHot, &fDown) && fNew) { Focus = idName; UpdateTextInput(); }
	G.FillRound(fr, 12 * S, FeRGB(0x000000, 0.35f));
	G.StrokeRound(fr, 12 * S, Focus == idName && fNew ? 2.0f : 1.0f, FeRGB(0xF4BE52, Focus == idName && fNew ? 0.8f : 0.25f));
	float fField = SDL_max(16.0f, 21 * S);
	float tx = fr.x + 14 * S, tyy = fr.CY() - G.LineHeight(fField) / 2;
	float tw = G.Text(fField, tx, tyy, EditName, fNew ? ColCream : ColMuted, FE_LEFT, fr.w - 28 * S);
	if (fNew && Focus == idName && SDL_fmodf(Time, 1.0f) < 0.6f)
		G.FillRect(FeRect(tx + tw + 2, tyy + 3 * S, 2 * S, G.LineHeight(fField) - 6 * S), ColGold);
	if (fNew && EditName.empty()) G.Text(fField, tx + 6 * S, tyy, "Clonk", FeAlpha(ColDim, 0.6f));
	if (fNew)
		{
		SDL_Rect ra = { (int) fr.x, (int) fr.y, (int) fr.w, (int) fr.h };
		if (SDL_Window *pWin = PortGetSDLWindow(hWnd)) SDL_SetTextInputArea(pWin, &ra, (int) tw);
		}
	y += fieldH + sp;
	/* color: flags */
	G.Text(fLabel, in.x, y, T(S_COLOR), ColGold); y += G.LineHeight(fLabel) + 4 * S;
	SDL_Texture *pFlags = Graphic("Flag.bmp", true);
	float fw = SDL_min(flagH * 1.25f, (in.w - 7 * 6 * S) / C4MaxColor);
	for (int c = 0; c < C4MaxColor; c++)
		{
		FeRect cr(in.x + c * (fw + 6 * S), y, fw, flagH);
		uint32_t id = Hash("color", c);
		bool fH = false, fD = false;
		if (Clickable(id, cr, &fH, &fD)) EditColor = c;
		bool fSel = c == EditColor;
		G.FillRound(cr, 10 * S, fSel ? FeRGB(0xF4BE52, 0.30f) : FeRGB(0xFFFFFF, fD ? 0.14f : fH ? 0.09f : 0.05f));
		if (fSel) G.StrokeRound(cr, 10 * S, 2.0f, ColGold);
		if (pFlags)
			{
			float tw2, th2; SDL_GetTextureSize(pFlags, &tw2, &th2);
			int nf = SDL_max(1, (int) (tw2 / 50));
			SDL_FRect src = { 50.0f * SDL_min(c, nf - 1), 0, 50, th2 };
			float ih = cr.h - 8 * S, iw = ih * 50 / th2;
			G.Image(pFlags, FeRect(cr.CX() - iw / 2, cr.y + 4 * S, iw, ih), 1, &src);
			}
		FocusRing(id, cr, 10 * S);
		}
	y += flagH + sp;
	/* controls */
	G.Text(fLabel, in.x, y, T(S_CONTROL), ColGold); y += G.LineHeight(fLabel) + 4 * S;
	std::vector<std::string> Ctl = { T(Config.Kbd1Layout == 1 ? S_CTRL_WASD : S_CTRL_QWE), T(S_CTRL_NUM), T(S_CTRL_IOP), T(S_CTRL_ARROWS), T(S_CTRL_PAD) };
	const int CtlVal[5] = { C4P_Control_Keyboard1, C4P_Control_Keyboard2, C4P_Control_Keyboard3, C4P_Control_Keyboard4, C4P_Control_GamePad1 };
	int iCur = 0;
	for (int k = 0; k < 5; k++) if (CtlVal[k] == EditControl) iCur = k;
	int iNew = Segmented(Hash("ctl"), FeRect(in.x, y, in.w, segH), Ctl, iCur);
	if (iNew >= 0) EditControl = CtlVal[iNew];
	y += segH + sp;
	if (!DialogError.empty()) { G.Text(fLabel, in.x, y, DialogError, ColRed, FE_LEFT, in.w); y += G.LineHeight(fLabel) + 4 * S; }
	/* buttons */
	float bw = SDL_min(200 * S, (in.w - 12 * S) / 2);
	FeRect okr(in.Right() - bw, dr.Bottom() - pad - btnH, bw, btnH), car(okr.x - bw - 12 * S, okr.y, bw, btnH);
	if (Button(Hash("dlg_cancel"), car, T(S_CANCEL), BTN_SECONDARY)) CloseDialog();
	if (Button(Hash("dlg_ok"), okr, fNew ? T(S_CREATE) : T(S_SAVE), BTN_PRIMARY, !fNew || !EditName.empty())) ConfirmPlayerDialog();
	Layer = 0;
	}

void FeMenu::DrawQuitDialog()
	{
	Layer = 1;
	G.FillRect(FeRect(0, 0, G.W, G.H), FeRGB(0x000000, 0.55f));
	float w = SDL_min(G.W - 32 * S, 460 * S);
	float fTitle = SDL_max(19.0f, 26 * S), btnH = SDL_max(46.0f, 52 * S), pad = 24 * S;
	float h = pad + G.LineHeight(fTitle) + 22 * S + btnH + pad;
	FeRect dr((G.W / 2) - w / 2, G.H / 2 - h / 2, w, h);
	Panel(dr, 20 * S, true);
	Clickable(Hash("dlgbg"), dr);
	G.Text(fTitle, dr.CX(), dr.y + pad, T(S_QUIT_Q), ColCream, FE_CENTER, w - 2 * pad);
	float bw = (w - 2 * pad - 12 * S) / 2;
	FeRect nr(dr.x + pad, dr.Bottom() - pad - btnH, bw, btnH), yr(nr.Right() + 12 * S, nr.y, bw, btnH);
	if (Button(Hash("quit_no"), nr, T(S_CANCEL), BTN_SECONDARY)) CloseDialog();
	if (Button(Hash("quit_yes"), yr, T(S_QUIT), BTN_PRIMARY)) Quit = true;
	Layer = 0;
	}

void FeMenu::DrawSetupDialog()
	{
	Layer = 1;
	G.FillRect(FeRect(0, 0, G.W, G.H), FeRGB(0x000000, 0.55f));
	float w = SDL_min(G.W - 32 * S, 660 * S);
	float fTitle = SDL_max(19.0f, 25 * S), fText = SDL_max(13.0f, 15.5f * S), fNote = SDL_max(11.5f, 13 * S);
	float btnH = SDL_max(46.0f, 52 * S), pad = 22 * S, sp = 12 * S, xs = SDL_max(40.0f, 44 * S);
	bool fBusy = Setup.Installing(), fMusic = SetupMusicOnly;
	bool fOfferMusic = !fMusic && !fBusy && FeSetup::MusicMissing(); /* checkbox "also the music" */
	float cbH = SDL_max(30.0f, 32 * S);
	std::vector<std::string> Intro = G.Wrap(fText, T(fMusic ? S_MUSIC_INTRO : NoData ? S_SETUP_INTRO : S_SETUP_INTRO_HAVE), w - 2 * pad);
	std::string sPath = fMusic ? std::string(PlatformMidiSoundFontFolder()) : PortDefaultDataDir();
	std::vector<std::string> Target = G.Wrap(fNote, std::string(T(fMusic ? S_MUSIC_TARGET : S_SETUP_TARGET)) + ": " + sPath, w - 2 * pad);
	std::vector<std::string> Msg, Note, CbText;
	if (!SetupMsg.empty()) Msg = G.Wrap(fText, SetupMsg, w - 2 * pad);
	if (!fBusy && !fMusic) Note = G.Wrap(fNote, T(S_SETUP_DOWNLOAD_NOTE), w - 2 * pad);
	if (fOfferMusic) CbText = G.Wrap(fNote, T(S_SETUP_WITH_MUSIC), w - 2 * pad - cbH - 10 * S);
	float cbBlock = fOfferMusic ? SDL_max(cbH, CbText.size() * G.LineHeight(fNote)) + sp : 0;
	float h = pad + SDL_max(G.LineHeight(fTitle), xs) + sp + Intro.size() * G.LineHeight(fText) + sp + Target.size() * G.LineHeight(fNote)
	        + sp + btnH + (fBusy || fMusic ? 0 : 6 * S + Note.size() * G.LineHeight(fNote) + sp + cbBlock + btnH)
	        + (Msg.empty() ? 0 : sp + Msg.size() * G.LineHeight(fText)) + pad;
	FeRect dr(G.W / 2 - w / 2, SDL_max(8.0f, G.H / 2 - h / 2), w, SDL_min(h, G.H - 16));
	Panel(dr, 20 * S, true);
	Clickable(Hash("dlgbg"), dr);
	float x = dr.x + pad, iw = w - 2 * pad, y = dr.y + pad;
	G.Text(fTitle, x, y + (xs - G.LineHeight(fTitle)) / 2, T(fMusic ? S_MUSIC_TITLE : S_SETUP), ColCream, FE_LEFT, iw - xs - 8 * S);
	if (Button(Hash("setup_close"), FeRect(dr.Right() - pad - xs + 8 * S, y, xs, xs), "", BTN_GHOST, true, ICON_CLOSE)) CloseDialog();
	y += SDL_max(G.LineHeight(fTitle), xs) + sp;
	for (const std::string &l : Intro) { G.Text(fText, x, y, l, ColMuted); y += G.LineHeight(fText); }
	y += sp;
	for (const std::string &l : Target) { G.Text(fNote, x, y, l, ColDim); y += G.LineHeight(fNote); }
	y += sp;
	if (fBusy)
		{
		float bw = SDL_min(iw * 0.3f, 200 * SDL_max(S, 1.0f)), pw = iw - bw - 12 * S;
		FeRect pb(x, y + btnH / 2 - 7 * S, pw, 14 * S);
		G.FillRound(pb, 7 * S, FeRGB(0xFFFFFF, 0.10f));
		float f = SDL_clamp(Setup.Progress(), 0.0f, 1.0f);
		if (f > 0.01f) G.FillRound(FeRect(pb.x, pb.y, SDL_max(14 * S, pb.w * f), pb.h), 7 * S, ColGold, ColGold2);
		std::string sLabel;
		if (Setup.Downloading())
			{
			double d, t; Setup.DownloadBytes(d, t);
			char sz[64]; SDL_snprintf(sz, sizeof sz, "  %.1f / %.1f MB", d / 1048576.0, t / 1048576.0);
			sLabel = std::string(T(Setup.CurrentPhase() == FeSetup::PH_LOAD_MUSIC ? S_MUSIC_LOADING : S_SETUP_DOWNLOADING)) + sz;
			}
		else sLabel = std::string(T(S_SETUP_UNPACKING)) + "  " + Setup.CurrentFile();
		G.Text(fNote, pb.x, pb.y - G.LineHeight(fNote) - 2 * S, sLabel, ColMuted, FE_LEFT, pw);
		if (Button(Hash("setup_cancel"), FeRect(x + iw - bw, y, bw, btnH), T(S_CANCEL), BTN_SECONDARY)) Setup.Cancel();
		}
	else if (fMusic)
		{
		if (Button(Hash("setup_download"), FeRect(x, y, iw, btnH), T(S_MUSIC_DOWNLOAD), BTN_PRIMARY))
			{ SetupMsg.clear(); Setup.DownloadMusic(); }
		}
	else
		{
		if (Button(Hash("setup_download"), FeRect(x, y, iw, btnH), T(S_SETUP_DOWNLOAD), BTN_PRIMARY, !Setup.DialogOpen()))
			{ SetupMsg.clear(); Setup.Download(Lang == "US", true); }
		y += btnH + 6 * S;
		for (const std::string &l : Note) { G.Text(fNote, x, y, l, ColDim); y += G.LineHeight(fNote); }
		y += sp;
		if (fOfferMusic)
			{
			/* checkbox: also the SoundFont (applies to the download and to a chosen installer) */
			float bh = SDL_max(cbH, CbText.size() * G.LineHeight(fNote));
			FeRect cr(x, y, iw, bh), box(x, y + (bh - cbH) / 2, cbH, cbH);
			uint32_t idCb = Hash("setup_music");
			bool fHot = false;
			if (Clickable(idCb, cr, &fHot)) Setup.AlsoMusic = !Setup.AlsoMusic;
			G.FillRound(box, 7 * S, Setup.AlsoMusic ? ColGold : FeRGB(0xFFFFFF, fHot ? 0.16f : 0.10f), Setup.AlsoMusic ? ColGold2 : FeRGB(0xFFFFFF, fHot ? 0.16f : 0.10f));
			if (Setup.AlsoMusic) Icon(ICON_CHECK, box.CX(), box.CY(), cbH * 0.6f, ColInk);
			FocusRing(idCb, box, 7 * S);
			float ty = y + (bh - CbText.size() * G.LineHeight(fNote)) / 2;
			for (const std::string &l : CbText) { G.Text(fNote, x + cbH + 10 * S, ty, l, ColMuted); ty += G.LineHeight(fNote); }
			y += bh + sp;
			}
		float bw = (iw - 12 * S) / 2;
		bool fWide = iw >= 460 * S;
#ifdef __ANDROID__
		fWide = false; /* the folder dialog returns content:// tree URIs, not usable as a path: installer file only */
#endif
		if (fWide)
			{
			if (Button(Hash("setup_installer"), FeRect(x, y, bw, btnH), T(S_SETUP_PICK_INSTALLER), BTN_SECONDARY, !Setup.DialogOpen()))
				Setup.ChooseInstaller(PortGetSDLWindow(hWnd));
			if (Button(Hash("setup_folder"), FeRect(x + bw + 12 * S, y, bw, btnH), T(S_SETUP_PICK_FOLDER), BTN_SECONDARY, !Setup.DialogOpen(), ICON_FOLDER))
				Setup.ChooseFolder(PortGetSDLWindow(hWnd));
			}
		else
			{
			if (Button(Hash("setup_installer"), FeRect(x, y, iw, btnH), T(S_SETUP_PICK_INSTALLER), BTN_SECONDARY, !Setup.DialogOpen()))
				Setup.ChooseInstaller(PortGetSDLWindow(hWnd));
			}
		}
	y += btnH + sp;
	for (const std::string &l : Msg) { G.Text(fText, x, y, l, SetupMsgErr ? ColRed : ColGold); y += G.LineHeight(fText); }
	Layer = 0;
	}

void FeMenu::ApplyDataChange()
	{
	Config.General.DeterminePaths(); /* ExePath, working directory */
	ClearTextures(); /* graphics of the new data (logo, default portrait); a missing entry was cached as null */
	Rescan();
	if (SelPlayers.empty() && !Cat.Players.empty()) SelPlayers.push_back(Cat.Players[0].FileName);
	MenuSong.clear(); MenuSongLoaded = false; MenuMusicCheck = 0; /* Music.c4g of the new data */
	}

void FeMenu::PollSetup()
	{
	std::string sDetail;
	FeSetup::Event e = Setup.Poll(sDetail);
	if (e == FeSetup::EV_NONE) return;
	SetupMsgErr = e != FeSetup::EV_DATA_CHANGED;
	bool fMusicRan = false, fMusicOk = false; std::string sMusicErr;
	fMusicRan = Setup.TakeMusicResult(fMusicOk, sMusicErr);
	switch (e)
		{
		case FeSetup::EV_DATA_CHANGED:
			ApplyDataChange();
			SetupMsg.clear();
			if (fMusicRan && !fMusicOk) ShowToast(std::string(T(S_SETUP_DONE)) + " " + T(S_MUSIC_ERR) + ": " + sMusicErr, 8);
			else ShowToast(T(fMusicRan ? S_DATA_MUSIC_DONE : S_SETUP_DONE));
			if (Dialog == DLG_SETUP) CloseDialog();
			return;
		case FeSetup::EV_MUSIC_DONE:
			if (!fMusicRan) return; /* cancelled */
			if (fMusicOk) { SetupMsg.clear(); ShowToast(T(S_MUSIC_DONE)); if (Dialog == DLG_SETUP) CloseDialog(); return; }
			if (Dialog != DLG_SETUP && !Dialog) OpenSetup(true);
			SetupMsgErr = true;
			SetupMsg = std::string(T(S_MUSIC_ERR)) + ": " + sMusicErr;
			return;
		case FeSetup::EV_ERR_FOLDER: SetupMsg = T(S_SETUP_ERR_FOLDER); break;
		case FeSetup::EV_ERR_INSTALL: SetupMsg = std::string(T(S_SETUP_ERR_INSTALL)) + ": " + sDetail; break;
		case FeSetup::EV_ERR_DOWNLOAD: SetupMsg = std::string(T(S_SETUP_ERR_DOWNLOAD)) + ": " + sDetail; break;
		default: SetupMsg = std::string(T(S_SETUP_ERR_DIALOG)) + ": " + sDetail; break;
		}
	if (Dialog != DLG_SETUP && !Dialog) OpenDialog(DLG_SETUP, Hash("setup_download"));
	}

/* ============================================================= network === */

std::string FeMenu::PlayerArgs(int iMax)
	{
	std::string s;
	int iCount = 0;
	for (const std::string &sFile : SelPlayers)
		{
		if (iMax > 0 && iCount >= iMax) break;
		for (const FePlayer &p : Cat.Players)
			if (p.FileName == sFile) { s += " \"" + p.Path + "\""; iCount++; break; }
		}
	return s;
	}

void FeMenu::StartNetwork()
	{
	if (SelPlayers.empty()) { ShowToast(T(S_NO_PLAYER)); return; }
	std::string sName;
	for (const FePlayer &p : Cat.Players) if (p.FileName == SelPlayers[0]) sName = FeUtf8ToCp1252(p.Name);
	if (NetMode == 0)
		{
		FeItem *pItem = SelectedItem();
		if (!pItem || pItem->Folder || pItem->Locked) { ShowToast(NT(N_NO_SCENARIO)); return; }
		FeNet::Activate(true, sName);
		CmdLine = FeNet::HostCmdLine(pItem->Path, PlayerArgs(pItem->MaxPlayer), NetLobby);
		}
	else
		{
		std::string sAddr = FeUtf8ToCp1252(NetAddr);
		while (!sAddr.empty() && sAddr.back() == ' ') sAddr.pop_back();
		while (!sAddr.empty() && sAddr[0] == ' ') sAddr.erase(0, 1);
		if (sAddr.empty()) { Focus = Hash("net_addr"); return; }
		FeNet::Activate(true, sName);
		CmdLine = FeNet::JoinCmdLine(sAddr, PlayerArgs(0));
		}
	Net.Close();
	Dialog = DLG_NONE;
	UpdateTextInput();
	Start = true;
	}

void FeMenu::DrawNetworkDialog()
	{
	Layer = 1;
	Net.Poll();
	G.FillRect(FeRect(0, 0, G.W, G.H), FeRGB(0x000000, 0.55f));
	float w = SDL_min(G.W - 32 * S, 640 * S);
	float fTitle = SDL_max(19.0f, 26 * S), fLabel = SDL_max(13.0f, 15 * S), fText = SDL_max(14.0f, 17 * S), fNote = SDL_max(11.0f, 12.5f * S);
	float segH = SDL_max(44.0f, 46 * S), fieldH = SDL_max(46.0f, 52 * S), btnH = SDL_max(46.0f, 52 * S), rowH = SDL_max(40.0f, 46 * S);
	float pad = 22 * S, sp = 10 * S;
	std::vector<std::string> Note = G.Wrap(fNote, NT(N_PORTS), w - 2 * pad);
	float h = SDL_min(G.H - 16, 560 * S);
	FeRect dr((G.W / 2) - w / 2, SDL_max(8.0f, G.H / 2 - h / 2), w, h);
	Panel(dr, 20 * S, true);
	Clickable(Hash("dlgbg"), dr);
	FeRect in = dr.Inset(pad);
	float y = in.y;
	G.Text(fTitle, in.x, y, NT(N_TITLE), ColCream);
	y += G.LineHeight(fTitle) + sp;
	int iMode = Segmented(Hash("net_mode"), FeRect(in.x, y, in.w, segH), { NT(N_HOST), NT(N_JOIN) }, NetMode);
	if (iMode >= 0 && iMode != NetMode) { NetMode = iMode; if (NetMode == 1) Focus = Hash("net_addr"); UpdateTextInput(); }
	y += segH + sp * 1.5f;
	float yBottom = dr.Bottom() - pad - btnH - sp - Note.size() * G.LineHeight(fNote);
	/* players (both modes) */
	std::string sPlayers;
	for (const std::string &sFile : SelPlayers)
		for (const FePlayer &p : Cat.Players)
			if (p.FileName == sFile) sPlayers += (sPlayers.empty() ? "" : ", ") + p.Name;
	if (NetMode == 0)
		{
		FeItem *pItem = SelectedItem();
		bool fScen = pItem && !pItem->Folder && !pItem->Locked;
		G.Text(fLabel, in.x, y, NT(N_SCENARIO), ColGold); y += G.LineHeight(fLabel) + 2 * S;
		G.Text(fText, in.x, y, fScen ? pItem->Title : NT(N_NO_SCENARIO), fScen ? ColCream : ColRed, FE_LEFT, in.w); y += G.LineHeight(fText) + sp;
		G.Text(fLabel, in.x, y, NT(N_PLAYERS), ColGold); y += G.LineHeight(fLabel) + 2 * S;
		G.Text(fText, in.x, y, sPlayers.empty() ? NT(N_NO_PLAYER) : sPlayers, sPlayers.empty() ? ColRed : ColCream, FE_LEFT, in.w); y += G.LineHeight(fText) + sp;
		int iLobby = Segmented(Hash("net_lobby"), FeRect(in.x, y, in.w, segH), { NT(N_LOBBY), NT(N_DIRECT) }, NetLobby ? 0 : 1);
		if (iLobby >= 0) NetLobby = iLobby == 0;
		y += segH + 4 * S;
		for (const std::string &s : G.Wrap(fNote, NT(NetLobby ? N_LOBBY_HINT : N_DIRECT_HINT), in.w)) { G.Text(fNote, in.x, y, s, ColMuted); y += G.LineHeight(fNote); }
		y += sp;
		G.Text(fLabel, in.x, y, NT(N_YOUR_ADDR), ColGold); y += G.LineHeight(fLabel) + 2 * S;
		std::string sAddr;
		for (const std::string &a : Net.LocalAddrs) sAddr += (sAddr.empty() ? "" : "   ") + a;
		G.Text(fText, in.x, y, sAddr.empty() ? NT(N_NO_ADDR) : sAddr, sAddr.empty() ? ColMuted : ColCream, FE_LEFT, in.w);
		}
	else
		{
		G.Text(fLabel, in.x, y, NT(N_ADDRESS), ColGold); y += G.LineHeight(fLabel) + 4 * S;
		FeRect fr(in.x, y, in.w, fieldH);
		uint32_t idAddr = Hash("net_addr");
		if (Clickable(idAddr, fr)) { Focus = idAddr; UpdateTextInput(); }
		G.FillRound(fr, 12 * S, FeRGB(0x000000, 0.35f));
		G.StrokeRound(fr, 12 * S, Focus == idAddr ? 2.0f : 1.0f, FeRGB(0xF4BE52, Focus == idAddr ? 0.8f : 0.25f));
		float fField = SDL_max(16.0f, 21 * S);
		float tx = fr.x + 14 * S, tyy = fr.CY() - G.LineHeight(fField) / 2;
		float tw = G.Text(fField, tx, tyy, NetAddr, ColCream, FE_LEFT, fr.w - 28 * S);
		if (Focus == idAddr && SDL_fmodf(Time, 1.0f) < 0.6f) G.FillRect(FeRect(tx + tw + 2, tyy + 3 * S, 2 * S, G.LineHeight(fField) - 6 * S), ColGold);
		if (NetAddr.empty()) G.Text(fField, tx + 6 * S, tyy, "192.168.0.10", FeAlpha(ColDim, 0.6f));
		SDL_Rect ra = { (int) fr.x, (int) fr.y, (int) fr.w, (int) fr.h };
		if (SDL_Window *pWin = PortGetSDLWindow(hWnd)) SDL_SetTextInputArea(pWin, &ra, (int) tw);
		y += fieldH + sp;
		G.Text(fLabel, in.x, y, NT(N_PLAYERS), ColGold); y += G.LineHeight(fLabel) + 2 * S;
		G.Text(fText, in.x, y, sPlayers.empty() ? NT(N_NO_PLAYER) : sPlayers, sPlayers.empty() ? ColRed : ColCream, FE_LEFT, in.w); y += G.LineHeight(fText) + sp;
		G.Text(fLabel, in.x, y, NT(N_LAN), ColGold); y += G.LineHeight(fLabel) + 4 * S;
		if (Net.Games.empty())
			G.Text(fNote, in.x, y, NT(Net.Browsing ? N_LAN_NONE : N_LAN_OFF), ColMuted, FE_LEFT, in.w);
		for (size_t i = 0; i < Net.Games.size() && y + rowH <= yBottom; i++, y += rowH + 4 * S)
			{
			const PortLanGame &g = Net.Games[i];
			FeRect r(in.x, y, in.w, rowH);
			uint32_t id = Hash("net_game", (int) i);
			bool fHot = false, fDown = false;
			std::string sAddr = g.Address;
			if (Clickable(id, r, &fHot, &fDown)) { NetAddr = sAddr; if (PDouble || (KeyNav && Activate == id)) StartNetwork(); }
			bool fSel = NetAddr == sAddr;
			G.FillRound(r, 10 * S, fSel ? FeRGB(0xF4BE52, 0.22f) : FeRGB(0xFFFFFF, fDown ? 0.12f : fHot ? 0.08f : 0.04f));
			std::string sLine = FeCp1252ToUtf8(g.Title) + "  \xc2\xb7  " + FeCp1252ToUtf8(g.Name);
			float fx = r.x + 12 * S, fy = r.CY() - G.LineHeight(fText) / 2;
			std::string sRight = sAddr + "  (" + NT(g.Lobby ? N_STATE_LOBBY : N_STATE_RUNNING) + ")";
			float rw = G.TextWidth(fNote, sRight);
			G.Text(fText, fx, fy, sLine, ColCream, FE_LEFT, r.w - rw - 36 * S);
			G.Text(fNote, r.Right() - 12 * S, r.CY() - G.LineHeight(fNote) / 2, sRight, ColMuted, FE_RIGHT);
			FocusRing(id, r, 10 * S);
			}
		}
	/* note + buttons */
	float ny = dr.Bottom() - pad - btnH - sp - Note.size() * G.LineHeight(fNote);
	for (const std::string &s : Note) { G.Text(fNote, in.x, ny, s, ColDim); ny += G.LineHeight(fNote); }
	float bw = SDL_min(200 * S, (in.w - 12 * S) / 2);
	FeRect okr(in.Right() - bw, dr.Bottom() - pad - btnH, bw, btnH), car(okr.x - bw - 12 * S, okr.y, bw, btnH);
	if (Button(Hash("dlg_cancel"), car, T(S_CANCEL), BTN_SECONDARY)) CloseDialog();
	bool fOk = !SelPlayers.empty() && (NetMode == 0 ? (SelectedItem() && !SelectedItem()->Folder && !SelectedItem()->Locked) : !NetAddr.empty());
	if (Button(Hash("dlg_ok"), okr, NT(NetMode == 0 ? N_START_HOST : N_START_JOIN), BTN_PRIMARY, fOk, ICON_PLAY)) StartNetwork();
	Layer = 0;
	}

void FeMenu::DrawToast()
	{
	if (Toast.empty() || Time > ToastUntil) return;
	float a = SDL_clamp((ToastUntil - Time) * 3, 0.0f, 1.0f);
	float fT = SDL_max(13.0f, 16 * S);
	float maxw = SDL_min(G.W - 40 * S, 640 * S);
	std::vector<std::string> L = G.Wrap(fT, Toast, maxw - 36 * S);
	float w = 0;
	for (auto &s : L) w = SDL_max(w, G.TextWidth(fT, s));
	w += 36 * S;
	float h = L.size() * G.LineHeight(fT) + 22 * S;
	FeRect r((G.W / 2) - w / 2, G.H - h - 28 * S, w, h);
	G.Shadow(FeRect(r.x, r.y + 6 * S, r.w, r.h), h / 2, 20 * S, FeRGB(0x000000, 0.5f * a));
	G.FillRound(r, SDL_min(h / 2, 18 * S), FeRGB(0x3A2618, 0.96f * a), FeRGB(0x2A1A10, 0.96f * a));
	G.StrokeRound(r, SDL_min(h / 2, 18 * S), 1.2f, FeRGB(0xF4BE52, 0.6f * a));
	for (size_t i = 0; i < L.size(); i++) G.Text(fT, r.CX(), r.y + 11 * S + i * G.LineHeight(fT), L[i], FeAlpha(ColCream, a), FE_CENTER);
	}

void FeMenu::DrawLoading()
	{
	G.BeginFrame();
	S = SDL_clamp(SDL_min(G.W / 1000.0f, G.H / 600.0f), 0.72f, 1.8f);
	DrawBackground();
	float f = SDL_max(18.0f, 24 * S);
	G.Text(f, G.W / 2, G.H / 2 - G.LineHeight(f) / 2, T(S_LOADING), ColCream, FE_CENTER);
	G.EndFrame();
	}

/* =============================================================== frame === */

void FeMenu::Frame()
	{
	G.BeginFrame();
	FeScriptSetWindow(SDL_GetWindowID(PortGetSDLWindow(hWnd)), (int) G.W, (int) G.H);
	S = SDL_clamp(SDL_min(G.W / 1000.0f, G.H / 600.0f), 0.72f, 1.8f);
	BeginUi();
	DrawBackground();
	DrawHeader();
	float m = 16 * S, hh = SDL_max(52.0f, 64 * S);
	FeRect content(m, hh + 10 * S, G.W - 2 * m, G.H - hh - 10 * S - m);
	switch (Tab)
		{
		case TAB_PLAY: DrawPlay(content); break;
		case TAB_PLAYERS: DrawPlayers(content); break;
		case TAB_OPTIONS: DrawOptions(content); break;
		}
	if (Dialog == DLG_PLAYER) DrawPlayerDialog();
	else if (Dialog == DLG_QUIT) DrawQuitDialog();
	else if (Dialog == DLG_SETUP) DrawSetupDialog();
	else if (Dialog == DLG_NETWORK) DrawNetworkDialog();
	if (Dialog != DLG_NETWORK && Net.IsOpen()) Net.Close();
	DrawToast();
	if (Start)
		{
		G.FillRect(FeRect(0, 0, G.W, G.H), FeRGB(0x000000, 0.6f));
		float f = SDL_max(18.0f, 26 * S);
		G.Text(f, G.W / 2, G.H / 2 - G.LineHeight(f) / 2, T(S_STARTING), ColCream, FE_CENTER);
		}
	EndUi();
	if (!ShotName.empty())
		{
		const char *szDir = SDL_getenv("OPENPLANET_SHOT_DIR");
		std::string sPath = std::string(szDir && *szDir ? szDir : ".") + "/" + ShotName + ".png";
		if (!G.SaveShot(sPath.c_str())) SDL_Log("menu: screenshot %s failed: %s", sPath.c_str(), SDL_GetError());
		ShotName.clear();
		}
	G.EndFrame();
	}

/* ================================================================= run === */

static void ParseSize(const char *sz, int &w, int &h)
	{
	if (!sz) return;
	int a = 0, b = 0;
	if (SDL_sscanf(sz, "%dx%d", &a, &b) == 2 && a >= 200 && b >= 150) { w = a; h = b; }
	}

bool FeMenu::Run(std::string &rCmdLine)
	{
	Quit = Start = false;
	CmdLine.clear();
	LoadConfig();
	/* window: shared with the game */
	int iW = 1280, iH = 720;
	ParseSize(SDL_getenv("OPENPLANET_WINDOW_SIZE"), iW, iH);
	hWnd = PortCreateMainWindow("OpenPlanet Engine", iW, iH, PortPreferFullscreen());
	if (!hWnd) { fprintf(stderr, "menu: cannot create window: %s\n", SDL_GetError()); return false; }
	PortRetainMainWindow(hWnd);
	SDL_Window *pWin = PortGetSDLWindow(hWnd);
	SDL_SetWindowMinimumSize(pWin, 480, 300);
	SDL_ShowWindow(pWin);
	SDL_RaiseWindow(pWin);
	SDL_ShowCursor();
	if (SDL_TextInputActive(pWin)) SDL_StopTextInput(pWin);
	TextInputOn = false;
	G.Init(pWin, hWnd->Renderer);
	bool fVSync = SDL_SetRenderVSync(hWnd->Renderer, 1);
	/* events of the game that ended (key up of "J", the last click...) do not belong here */
	SDL_PumpEvents();
	if (SDL_HasEvent(SDL_EVENT_QUIT)) Quit = true; /* SIGTERM or closed window while starting: must not get lost */
	SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
	PDown = PPressed = PReleased = false; FingerDown = false; Active = 0; ScrollGrab = 0; Dragging = false;
	if (!Scanned && !Quit)
		{
		DrawLoading();
		Rescan();
		/* last selected players */
		SelPlayers.clear();
		char szPlr[_MAX_PATH + 1];
		for (int i = 0; SGetModule(Config.Explorer.Participants, i, szPlr, _MAX_PATH); i++)
			for (const FePlayer &p : Cat.Players) if (SEqualNoCase(p.FileName.c_str(), szPlr)) SelPlayers.push_back(p.FileName);
		if (SelPlayers.empty() && !Cat.Players.empty()) SelPlayers.push_back(Cat.Players[0].FileName);
		Focus = Hash("start");
		}
	else if (!Quit)
		Rescan(); /* scores, ranks and mission access changed with the last round */
	if (NoData && !SetupShown && !Dialog) { SetupShown = true; OpenSetup(false); }
	/* game data there, music silent: offer the SoundFont once (Options keep a button for it) */
	else if (!NoData && !SetupShown && !Dialog && FeSetup::MusicMissing())
		{
		SetupShown = true;
		char sz[8] = "";
		if (!PortIniGetString("OpenPlanet\\Frontend", "MusicOffered", sz, sizeof sz) || !sz[0])
			{ PortIniSetString("OpenPlanet\\Frontend", "MusicOffered", "1"); OpenSetup(true); }
		}
	if (PendingFailure) { ShowToast(std::string(T(S_GAME_FAILED)) + (PendingMessage.empty() ? "" : "\n" + PendingMessage), 8); PendingMessage.clear(); PendingFailure = false; }
	FeScriptStart();
	Uint64 tStart = SDL_GetTicks();
	float fBase = Time;
	std::deque<SDL_Event> Pending;
	while (!Quit && !Start)
		{
		Uint64 tFrame = SDL_GetTicks();
		Time = fBase + (tFrame - tStart) / 1000.0f;
		SDL_Event ev;
		while (SDL_PollEvent(&ev)) Pending.push_back(ev);
		/* one pointer edge per frame, so press and release of a fast tap both reach the widgets */
		while (!Pending.empty())
			{
			SDL_Event e = Pending.front();
			bool fEdge = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_UP ||
			             e.type == SDL_EVENT_FINGER_DOWN || e.type == SDL_EVENT_FINGER_UP || e.type == SDL_EVENT_FINGER_CANCELED;
			if (fEdge && (PPressed || PReleased)) break;
			Pending.pop_front();
			HandleEvent(e);
			if (Quit) break;
			}
		/* gamepad stick as D-pad with repeat */
		int iDir = AxisX < -0.6f ? NAV_LEFT : AxisX > 0.6f ? NAV_RIGHT : AxisY < -0.6f ? NAV_UP : AxisY > 0.6f ? NAV_DOWN : NAV_NONE;
		if (iDir != AxisDir) { AxisDir = iDir; AxisNext = 0; }
		if (iDir && tFrame >= AxisNext) { Nav(iDir); AxisNext = tFrame + (AxisNext ? 130 : 380); }
		PollSetup();
		Frame();
		UpdateMenuMusic(); /* after the first frame: loading the SoundFont takes a moment */
		/* also with vsync: some drivers accept it but do not wait (virtual displays, minimized windows) */
		Uint64 dt = SDL_GetTicks() - tFrame;
		if (dt < (fVSync ? 3u : 16u)) SDL_Delay((Uint32) (16 - dt));
		}
	if (Quit) Dialog = DLG_NONE;
	StopMenuMusic();
	SDL_SetRenderVSync(hWnd->Renderer, 0);
	if (SDL_TextInputActive(pWin)) SDL_StopTextInput(pWin);
	SaveConfig();
	/* hand the window over to the game (or keep it for the destroy at the end) */
	PortDestroyMainWindow(hWnd);
	hWnd = nullptr;
	if (Quit) return false;
	rCmdLine = CmdLine;
	return true;
	}

void FeMenu::UpdateMenuMusic()
	{
	if (MenuMusicOn && PlatformMidiEnded()) PlatformMidiReplay();
	/* the SoundFont search looks at files: not every frame */
	if (MenuMusicCheck-- > 0) return;
	MenuMusicCheck = 30;
	bool fWant = Config.Sound.RXMusic && !NoData && !Setup.Installing() && PlatformMidiAvailable();
	if (fWant == MenuMusicOn) return;
	if (!fWant) { PlatformMidiStop(); MenuMusicOn = false; return; }
	if (!MenuSongLoaded)
		{
		MenuSongLoaded = true;
		C4Group Grp; BYTE *pBuf = nullptr; int iSize = 0;
		if (Grp.Open(Config.AtExePath(C4CFN_Music)) && Grp.LoadEntry("Frontend.mid", &pBuf, &iSize, 0))
			{ MenuSong.assign(pBuf, pBuf + iSize); delete [] pBuf; }
		Grp.Close();
		}
	if (MenuSong.empty()) return;
	if (!PlatformAudioReady())
		{
		if (!PlatformAudioInit(true)) { MenuSong.clear(); return; } /* no device: stay silent */
		MenuAudioOwn = true;
		}
	PlatformMidiSetEndCallback(nullptr, nullptr); /* the game's notify window is gone */
	MenuMusicOn = PlatformMidiPlayMemory(MenuSong.data(), MenuSong.size());
	if (!MenuMusicOn) MenuSong.clear(); /* broken song or SoundFont: do not retry every second */
	}

void FeMenu::StopMenuMusic()
	{
	if (MenuMusicOn) PlatformMidiStop();
	MenuMusicOn = false; MenuMusicCheck = 0;
	/* the game opens the audio device itself (and only with sound effects on) */
	if (MenuAudioOwn) { PlatformAudioShutdown(); MenuAudioOwn = false; }
	}

void FeMenu::Shutdown()
	{
	Setup.Stop();
	ClearTextures();
	G.Clear();
	PortRetainMainWindow(nullptr);
	}

/* ================================================================= api === */

static FeMenu *Menu = nullptr;

bool PortFrontendRun(std::string &rCmdLine)
	{
	if (!Menu) Menu = new FeMenu;
	return Menu->Run(rCmdLine);
	}

void PortFrontendSetMessage(const char *szMessage)
	{
	if (!Menu) Menu = new FeMenu;
	Menu->PendingMessage = FeCp1252ToUtf8(szMessage ? szMessage : "");
	Menu->PendingFailure = true;
	}

void PortFrontendShutdown()
	{
	if (Menu) Menu->Shutdown();
	PortRetainMainWindow(nullptr);
	}
