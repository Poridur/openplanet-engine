/* OpenPlanet Engine - start menu: game data setup (folder choice, installer import)
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * Non-visual part of the "Set up game data" dialog of the menu: asks for a
 * folder (SDL_ShowOpenFolderDialog) or for the freeware installer
 * (SDL_ShowOpenFileDialog), unpacks the installer on a worker thread
 * (PortExtractInstaller) and switches the program to the new data folder
 * (PortUseDataDir, remembered in openplanet.ini). Download() fetches the official
 * installer first (InstallerDownload.h; only on the user's click). The menu calls
 * Poll() once per frame. Test hooks (no dialog): OPENPLANET_SETUP_FOLDER, OPENPLANET_SETUP_INSTALLER. */
#pragma once

#include <SDL3/SDL.h>
#include <mutex>
#include <string>
#include <thread>
#include <atomic>

class FeSetup
	{
	public:
		enum Event { EV_NONE = 0, EV_DATA_CHANGED, EV_ERR_FOLDER, EV_ERR_INSTALL, EV_ERR_DIALOG, EV_ERR_DOWNLOAD, EV_MUSIC_DONE };
		enum WorkPhase { PH_NONE = 0, PH_LOAD_DATA, PH_UNPACK, PH_LOAD_MUSIC };
		~FeSetup() { Stop(); }

		void ChooseFolder(SDL_Window *pWin);
		void ChooseInstaller(SDL_Window *pWin);
		/* downloads the official installer (German or English) and unpacks it;
		   fMusic: then also the SoundFont for the music (if none is there yet) */
		void Download(bool fEnglish, bool fMusic);
		/* only the SoundFont (PortMusicSoundFont) into PlatformMidiSoundFontFolder */
		void DownloadMusic();
		bool AlsoMusic = true; /* installs (download or chosen installer) also fetch the SoundFont if it is missing */
		static bool MusicMissing(); /* no SoundFont found: the music stays silent */
		/* after EV_DATA_CHANGED or EV_MUSIC_DONE: whether a SoundFont download ran and how it ended
		   (false: none ran, or it was cancelled) */
		bool TakeMusicResult(bool &rOk, std::string &rError);
		/* returns what happened since the last call; rDetail = technical detail (English) for errors */
		Event Poll(std::string &rDetail);
		bool Installing() const { return Running; }
		bool DialogOpen() const { return Asking; }
		bool Downloading() const { return Running && (Phase == PH_LOAD_DATA || Phase == PH_LOAD_MUSIC); }
		WorkPhase CurrentPhase() const { return Running ? (WorkPhase) Phase.load() : PH_NONE; }
		/* bytes of the download so far / in total */
		void DownloadBytes(double &rDone, double &rTotal) const { rDone = LoadDone; rTotal = LoadTotal; }
		float Progress() const { return Fraction; }
		std::string CurrentFile();
		void Cancel() { CancelFlag = true; }
		void Stop(); /* cancel and join the worker */

	private:
		std::mutex Lock;
		std::string PickedFolder, PickedInstaller, DialogError, WorkFile, WorkError, WorkTarget;
		bool HavePickedFolder = false, HavePickedInstaller = false, HaveDialogError = false;
		std::atomic<bool> Asking{false}, Running{false}, CancelFlag{false}, WorkDone{false};
		std::atomic<int> Phase{PH_NONE};
		bool WorkHadData = true, MusicResult = false, WorkMusicOk = false;
		std::string WorkMusicError;
		std::atomic<float> Fraction{0};
		std::atomic<double> LoadDone{0}, LoadTotal{0};
		bool WorkOk = false, WorkLoadFailed = false;
		std::thread Worker;
		void StartInstall(const std::string &sInstaller, bool fDownload = false, bool fEnglish = false, bool fMusic = false, bool fData = true);
		static void SDLCALL OnFolder(void *p, const char *const *list, int filter);
		static void SDLCALL OnFile(void *p, const char *const *list, int filter);
		void Picked(const char *const *list, bool fFolder);
	};
