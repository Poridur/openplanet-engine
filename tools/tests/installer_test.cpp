/* OpenPlanet Engine - test: extract a freeware installer (C++ port of tools/extract_installer.py)
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 * Usage: installer_test <installer.exe> <output_dir>   (exit 2 without arguments: skipped) */
#include <InstallerExtract.h>
#include <cstdio>

int main(int argc, char **argv)
	{
	if (argc != 3) { fprintf(stderr, "usage: installer_test <installer.exe> <output_dir>\n"); return 2; }
	PortInstallResult R;
	int iLastPct = -1;
	bool ok = PortExtractInstaller(argv[1], argv[2], R, false, [&](double d, double t, const std::string &) {
		int p = (int) (100 * d / t);
		if (p / 10 != iLastPct / 10) { printf("%d%%\n", p); iLastPct = p; }
		return true; });
	printf("%s: %d files, %d bad md5, %d skipped%s%s\n", ok ? "OK" : "FAILED", R.Files, R.BadMd5, R.Skipped,
	       R.Error.empty() ? "" : ", error: ", R.Error.c_str());
	return ok ? 0 : 1;
	}
