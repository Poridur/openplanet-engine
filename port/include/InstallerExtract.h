/* OpenPlanet Engine - extractor for the Clonk Planet 4.65 freeware installer
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * C++ port of tools/extract_installer.py (format described there): unpacks
 * cp465_free.exe / cp465us_free.exe on every platform without running it.
 * Needs the bundled zlib only. No SDL, no engine headers. */
#pragma once
#include <string>
#include <functional>

struct PortInstallResult
	{
	int Files = 0;      /* files written */
	int BadMd5 = 0;     /* files whose MD5 did not match */
	int Skipped = 0;    /* existing player files that were kept */
	std::string Error;  /* empty on success */
	};

/* progress: bytes done / total, current file name; return false to cancel.
   fKeepPlayers: existing *.c4p files in the target are not overwritten (scores). */
typedef std::function<bool(double fDone, double fTotal, const std::string &sFile)> PortInstallProgress;

bool PortExtractInstaller(const std::string &sInstaller, const std::string &sOutDir,
                          PortInstallResult &rResult, bool fKeepPlayers = false,
                          const PortInstallProgress &fnProgress = PortInstallProgress());
