/* OpenPlanet Engine - game data directory search
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 * See port/include/DataDir.h. */
#define PORT_NO_FOPEN_MACRO
#include <Platform.h>
#include <PlatformRegistry.h>
#include <DataDir.h>
#include <filesystem>
#include <vector>
#include <SDL3/SDL.h>
#ifdef __APPLE__
#include <TargetConditionals.h>
#endif

namespace fs = std::filesystem;

static fs::path P(const std::string &s) { return fs::u8path(s); }
static std::string U8(const fs::path &p) { auto u = p.u8string(); return std::string(u.begin(), u.end()); }

static bool EqualNoCase(const std::string &a, const char *b)
	{
	return SDL_strcasecmp(a.c_str(), b) == 0;
	}

bool PortIsDataDir(const std::string &sDir)
	{
	if (sDir.empty()) return false;
	std::error_code ec;
	for (fs::directory_iterator it(P(sDir), ec), end; !ec && it != end; it.increment(ec))
		if (EqualNoCase(U8(it->path().filename()), "Objects.c4d")) return true;
	return false;
	}

std::string PortDefaultDataDir()
	{
	std::string d;
#if defined(__ANDROID__) || (defined(__APPLE__) && TARGET_OS_IPHONE)
	if (char *p = SDL_GetPrefPath("OpenPlanet", "OpenPlanetEngine")) { d = std::string(p) + "Game"; SDL_free(p); }
#elif defined(_WIN32)
	const char *a = getenv("APPDATA");
	d = std::string(a ? a : ".") + "\\OpenPlanetEngine\\Game";
#elif defined(__APPLE__)
	const char *h = getenv("HOME");
	d = std::string(h ? h : ".") + "/Library/Application Support/OpenPlanetEngine/Game";
#else
	const char *x = getenv("XDG_DATA_HOME"), *h = getenv("HOME");
	if (x && *x) d = std::string(x) + "/openplanet/game";
	else d = std::string(h ? h : ".") + "/.local/share/openplanet/game";
#endif
	return d;
	}

static void AddNextToProgram(std::vector<std::string> &rList)
	{
	const char *b = SDL_GetBasePath();
	if (!b) return;
	fs::path base = P(b);
	std::error_code ec;
	/* macOS: <folder>/OpenPlanet.app/Contents/Resources/ -> <folder> */
	std::vector<fs::path> Roots;
	Roots.push_back(base);
	for (fs::path q = base; q.has_parent_path() && q.parent_path() != q; q = q.parent_path())
		if (q.extension() == ".app") { Roots.push_back(q.parent_path()); break; }
	for (const fs::path &r : Roots)
		for (const char *sub : { "", "ClonkPlanet", "Game", "data" })
			rList.push_back(U8((r / sub).lexically_normal()));
	}

std::string PortFindDataDir()
	{
	std::vector<std::string> C;
	if (const char *e = getenv("OPENPLANET_DATA")) if (*e) C.push_back(e);
	std::error_code ec;
	C.push_back(U8(fs::current_path(ec)));
	char szIni[1024];
	if (PortIniGetString("OpenPlanet", "DataDir", szIni, sizeof szIni) && szIni[0]) C.push_back(szIni);
	AddNextToProgram(C);
	C.push_back(PortDefaultDataDir());
	for (const std::string &s : C)
		if (PortIsDataDir(s)) return s;
	return "";
	}

bool PortUseDataDir(const std::string &sDir, bool fRemember)
	{
	std::error_code ec;
	fs::path abs = fs::absolute(P(sDir), ec);
	if (ec) abs = P(sDir);
	std::string s = U8(abs.lexically_normal());
	while (s.size() > 1 && (s.back() == '/' || s.back() == '\\')) s.pop_back();
	PortSetDataPath(s.c_str());
	if (_chdir(s.c_str()) != 0) return false;
	if (fRemember) PortIniSetString("OpenPlanet", "DataDir", s.c_str());
	return true;
	}

bool PortInitDataDir()
	{
	std::string s = PortFindDataDir();
	if (s.empty()) return false;
	return PortUseDataDir(s, false);
	}
