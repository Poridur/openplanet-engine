/* OpenPlanet Engine - start menu: game data setup (folder choice, installer import)
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 * See FeSetup.h. */

#include <Platform.h>
#include <DataDir.h>
#include <InstallerExtract.h>
#include <InstallerDownload.h>
#include <filesystem>
#include <PlatformAudio.h>
#include "FeSetup.h"

void FeSetup::Picked(const char *const *list, bool fFolder)
	{
	std::lock_guard<std::mutex> g(Lock);
	if (!list) { HaveDialogError = true; DialogError = SDL_GetError(); }
	else if (list[0])
		{
		if (fFolder) { PickedFolder = list[0]; HavePickedFolder = true; }
		else { PickedInstaller = list[0]; HavePickedInstaller = true; }
		}
	Asking = false;
	}

void SDLCALL FeSetup::OnFolder(void *p, const char *const *list, int) { ((FeSetup *) p)->Picked(list, true); }
void SDLCALL FeSetup::OnFile(void *p, const char *const *list, int) { ((FeSetup *) p)->Picked(list, false); }

void FeSetup::ChooseFolder(SDL_Window *pWin)
	{
	if (Asking || Running) return;
	if (const char *sz = SDL_getenv("OPENPLANET_SETUP_FOLDER")) { const char *l[] = { sz, nullptr }; Picked(l, true); return; }
	Asking = true;
	SDL_ShowOpenFolderDialog(OnFolder, this, pWin, nullptr, false);
	}

void FeSetup::ChooseInstaller(SDL_Window *pWin)
	{
	if (Asking || Running) return;
	if (const char *sz = SDL_getenv("OPENPLANET_SETUP_INSTALLER")) { const char *l[] = { sz, nullptr }; Picked(l, false); return; }
	static const SDL_DialogFileFilter Filters[] = {
		{ "Clonk Planet installer (cp465*.exe)", "exe" },
		{ "All files", "*" } };
	Asking = true;
#ifdef __ANDROID__
	/* no filter: file apps disagree about the MIME type of .exe and would grey the installer out */
	(void) Filters;
	SDL_ShowOpenFileDialog(OnFile, this, pWin, nullptr, 0, nullptr, false);
#else
	SDL_ShowOpenFileDialog(OnFile, this, pWin, Filters, 2, nullptr, false);
#endif
	}

std::string FeSetup::CurrentFile()
	{
	std::lock_guard<std::mutex> g(Lock);
	return WorkFile;
	}

void FeSetup::Stop()
	{
	CancelFlag = true;
	if (Worker.joinable()) Worker.join();
	Running = false;
	}

void FeSetup::Download(bool fEnglish, bool fMusic)
	{
	if (Asking || Running) return;
	StartInstall("", true, fEnglish, fMusic && AlsoMusic && MusicMissing());
	}

void FeSetup::DownloadMusic()
	{
	if (Asking || Running) return;
	StartInstall("", false, false, true, false);
	}

bool FeSetup::MusicMissing() { return !PlatformMidiAvailable(); }

bool FeSetup::TakeMusicResult(bool &rOk, std::string &rError)
	{
	std::lock_guard<std::mutex> g(Lock);
	if (!MusicResult) return false;
	MusicResult = false; rOk = WorkMusicOk; rError = WorkMusicError;
	return true;
	}

void FeSetup::StartInstall(const std::string &sInstallerIn, bool fDownload, bool fEnglish, bool fMusic, bool fData)
	{
	if (Worker.joinable()) Worker.join();
	WorkTarget = PortDefaultDataDir();
	CancelFlag = false; WorkDone = false; WorkOk = false; WorkLoadFailed = false; Fraction = 0; WorkFile.clear(); WorkError.clear();
	WorkHadData = fData; MusicResult = false; WorkMusicOk = false; WorkMusicError.clear();
	Phase = fData ? (fDownload ? PH_LOAD_DATA : PH_UNPACK) : PH_LOAD_MUSIC; LoadDone = 0; LoadTotal = 0;
	Running = true;
	std::string sTarget = WorkTarget;
	auto Progress = [this](uint64_t d, uint64_t t) {
		LoadDone = (double) d; LoadTotal = (double) t;
		Fraction = t ? (float) ((double) d / (double) t) : 0.0f;
		return !CancelFlag; };
	Worker = std::thread([this, sInstallerIn, sTarget, fDownload, fEnglish, fMusic, fData, Progress]() {
		bool ok = true; std::string sErr;
		if (fData)
			{
			std::string sInstaller = sInstallerIn;
			if (fDownload)
				{
				/* next to the game folder; removed again after a successful install */
				const PortInstallerSource &Src = PortOfficialInstaller(fEnglish);
				sInstaller = (std::filesystem::u8path(sTarget).parent_path() / Src.FileName).u8string();
				LoadTotal = (double) Src.Size;
				if (!PortDownloadFile(Src.Url, Src.Size, Src.Sha256, sInstaller, sErr, Progress))
					{
					{ std::lock_guard<std::mutex> g(Lock); WorkOk = false; WorkError = sErr; WorkLoadFailed = true; }
					WorkDone = true;
					return;
					}
				Phase = PH_UNPACK; Fraction = 0;
				}
			PortInstallResult R;
			ok = PortExtractInstaller(sInstaller, sTarget, R, true, [this](double d, double t, const std::string &sFile) {
				Fraction = t > 0 ? (float) (d / t) : 0.0f;
				{ std::lock_guard<std::mutex> g(Lock); WorkFile = sFile; }
				return !CancelFlag; });
			if (fDownload && ok) { std::error_code ec; std::filesystem::remove(std::filesystem::u8path(sInstaller), ec); }
			sErr = R.Error;
			}
		/* the SoundFont for the music: into the folder the MIDI player searches first */
		if (ok && fMusic && !CancelFlag)
			{
			Phase = PH_LOAD_MUSIC; Fraction = 0; LoadDone = 0;
			const PortInstallerSource &Sf = PortMusicSoundFont();
			LoadTotal = (double) Sf.Size;
			std::string sFile = std::string(PlatformMidiSoundFontFolder()) + Sf.FileName, sMusicErr;
			bool fMusicOk = PortDownloadFile(Sf.Url, Sf.Size, Sf.Sha256, sFile, sMusicErr, Progress);
			std::lock_guard<std::mutex> g(Lock);
			MusicResult = sMusicErr != "cancelled"; WorkMusicOk = fMusicOk; WorkMusicError = sMusicErr;
			}
		{
		std::lock_guard<std::mutex> g(Lock);
		WorkOk = ok; WorkError = sErr;
		}
		WorkDone = true;
		});
	}

FeSetup::Event FeSetup::Poll(std::string &rDetail)
	{
	std::string sFolder, sInstaller;
	bool fFolder = false, fInstaller = false, fDlgErr = false;
		{
		std::lock_guard<std::mutex> g(Lock);
		fFolder = HavePickedFolder; sFolder = PickedFolder; HavePickedFolder = false;
		fInstaller = HavePickedInstaller; sInstaller = PickedInstaller; HavePickedInstaller = false;
		fDlgErr = HaveDialogError; rDetail = DialogError; HaveDialogError = false;
		}
	if (fDlgErr) return EV_ERR_DIALOG;
	if (fFolder)
		{
		/* the folder itself, or one level below it (user chose the parent of "ClonkPlanet") */
		std::string sUse;
		if (PortIsDataDir(sFolder)) sUse = sFolder;
		else for (const char *sub : { "ClonkPlanet", "Game", "Clonk Planet" })
			if (PortIsDataDir(sFolder + "/" + sub)) { sUse = sFolder + "/" + sub; break; }
		if (sUse.empty()) { rDetail = sFolder; return EV_ERR_FOLDER; }
		if (!PortUseDataDir(sUse, true)) { rDetail = sUse; return EV_ERR_FOLDER; }
		return EV_DATA_CHANGED;
		}
	if (fInstaller && !Running) StartInstall(sInstaller, false, false, AlsoMusic && MusicMissing());
	if (WorkDone.exchange(false))
		{
		if (Worker.joinable()) Worker.join();
		Running = false; Phase = PH_NONE;
		std::string sErr; bool ok, fLoad; std::string sTarget = WorkTarget;
			{
			std::lock_guard<std::mutex> g(Lock);
			ok = WorkOk; sErr = WorkError; fLoad = WorkLoadFailed;
			}
		if (!WorkHadData) return EV_MUSIC_DONE; /* result: TakeMusicResult */
		if (ok && PortUseDataDir(sTarget, true)) return EV_DATA_CHANGED;
		if (sErr == "cancelled") return EV_NONE;
		rDetail = sErr.empty() ? sTarget : sErr;
		return fLoad ? EV_ERR_DOWNLOAD : EV_ERR_INSTALL;
		}
	return EV_NONE;
	}
