/* OpenPlanet Engine - download of the Clonk Planet 4.65 freeware installer
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * The game data is not part of the program. With the user's consent (button in
 * the "Set up game data" dialog) the official installer is fetched from
 * www.clonkx.de over plain HTTP (the server offers no HTTPS; the engine has no
 * TLS). Integrity comes from the pinned size and SHA-256 below, checked before
 * anything is unpacked; the extractor then checks every file's MD5.
 * Minimal HTTP/1.1 client over PortConnectTcp (no proxies, no chunked bodies,
 * follows up to 5 redirects to http:// URLs); https:// goes to the TLS stack of
 * the system (PlatformHttps.h). No engine headers. */
#pragma once
#include <string>
#include <functional>
#include <cstdint>
#include <cstddef>

struct PortInstallerSource
	{
	const char *Url;
	const char *FileName;
	uint64_t Size;
	const char *Sha256; /* lower-case hex */
	};
/* the official freeware installer: German (cp465_free.exe) or English (cp465us_free.exe) */
const PortInstallerSource &PortOfficialInstaller(bool fEnglish);
/* SoundFont for the MIDI music: GeneralUser GS 2.0.3 (S. Christian Collins, GeneralUser GS
   License v2.0, redistribution allowed), pinned to a commit on GitHub (HTTPS, PlatformHttps.h) */
const PortInstallerSource &PortMusicSoundFont();

/* bytes received / expected; return false to cancel */
typedef std::function<bool(uint64_t nDone, uint64_t nTotal)> PortDownloadProgress;

/* Downloads sUrl to sOutFile (via sOutFile + ".part"). The result must be exactly
   nSize bytes with the given SHA-256, otherwise nothing is left behind. If sOutFile
   already exists with the right hash it is used as is. rError: English, "cancelled"
   when the progress callback returned false. */
bool PortDownloadFile(const std::string &sUrl, uint64_t nSize, const std::string &sSha256,
                      const std::string &sOutFile, std::string &rError,
                      const PortDownloadProgress &fnProgress = PortDownloadProgress());

/* SHA-256 as lower-case hex */
std::string PortSha256Hex(const void *pData, size_t nSize);
/* of a file; "" if it cannot be read */
std::string PortFileSha256(const std::string &sFile);
