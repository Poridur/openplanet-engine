/* OpenPlanet Engine - start menu: scenario folders, scenarios, players
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * Reads the game data through the engine's own C4Group/C4Scenario/
 * C4PlayerInfoCore classes (packed groups and unpacked folders work alike).
 * Engine paths/file names are cp1252 ("Path"), texts for the UI are UTF-8. */
#pragma once

#include <string>
#include <vector>
#include <stdint.h>

struct FeItem
	{
	bool Folder = false;
	std::string Path;          /* engine path, e.g. "Easy.c4f\\Goldmine.c4s" (cp1252) */
	std::string FileName;
	std::string Title;         /* UTF-8 */
	std::string Desc;          /* UTF-8 plain text, '\n' between paragraphs */
	std::vector<uint8_t> TitleBmp;
	int MaxPlayer = 4;
	bool Locked = false;       /* mission access not yet earned */
	int ChildCount = 0;        /* folders: scenarios + sub folders */
	bool ChildrenLoaded = false;
	std::vector<FeItem> Children;
	};

struct FePlayer
	{
	std::string Path;          /* as passed on the command line (cp1252) */
	std::string FileName;
	std::string Name, Comment, RankName; /* UTF-8 */
	int Rank = 0, Score = 0, Rounds = 0, RoundsWon = 0, RoundsLost = 0;
	int Color = 0, Control = 0;
	std::vector<uint8_t> Portrait;
	};

class FeCatalog
	{
	public:
		std::string Lang = "DE";      /* "DE" / "US" */
		std::vector<FeItem> Root;
		std::vector<FePlayer> Players;
		void Scan();                  /* top level folders and scenarios (children lazily) */
		void LoadChildren(FeItem &rFolder);
		void ScanPlayers();
		/* new player file in the player directory; returns false + message on error */
		bool CreatePlayer(const std::string &sNameUtf8, int iColor, int iControl, std::string &rError, std::string *pFileName = nullptr);
		bool UpdatePlayer(const FePlayer &rPlayer, int iColor, int iControl);
	private:
		bool LoadItem(class C4Group &rGroup, FeItem &rItem);
	};

/* RTF (as written by WordPad for the scenario descriptions) to plain cp1252 text */
std::string FeRtfToText(const char *szRtf, size_t iSize);
/* "DE:Text" lines of Title.txt (cp1252); empty if the language is missing */
std::string FeLanguageLine(const char *szText, const char *szLang);
