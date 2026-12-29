/* OpenPlanet Engine - start menu: scenario folders, scenarios, players
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE. */

#include <C4Include.h>

#include "FeData.h"
#include "FeGfx.h"

#include <algorithm>

/* ----------------------------------------------------------- text parse --- */

std::string FeLanguageLine(const char *szText, const char *szLang)
	{
	if (!szText || !szLang) return "";
	char szKey[4] = { szLang[0], (char) (szLang[0] ? szLang[1] : 0), ':', 0 };
	const char *p = strstr(szText, szKey);
	if (!p) return "";
	p += 3;
	std::string s;
	while (*p && *p != '\r' && *p != '\n') s += *p++;
	return s;
	}

std::string FeRtfToText(const char *szRtf, size_t iSize)
	{
	std::string sOut;
	std::vector<bool> Skip(1, false);
	int iSkipChars = 0;
	size_t i = 0;
	auto Emit = [&](char c) {
		if (Skip.back()) return;
		if (iSkipChars > 0) { iSkipChars--; return; }
		sOut += c; };
	while (i < iSize && szRtf[i])
		{
		char c = szRtf[i];
		if (c == '{') { Skip.push_back(Skip.back()); i++; continue; }
		if (c == '}') { if (Skip.size() > 1) Skip.pop_back(); i++; continue; }
		if (c == '\r' || c == '\n') { i++; continue; }
		if (c != '\\') { Emit(c); i++; continue; }
		/* control sequence */
		i++;
		if (i >= iSize) break;
		c = szRtf[i];
		if (c == '\\' || c == '{' || c == '}') { Emit(c); i++; continue; }
		if (c == '\'')
			{
			char hex[3] = { i + 1 < iSize ? szRtf[i + 1] : '0', i + 2 < iSize ? szRtf[i + 2] : '0', 0 };
			Emit((char) strtol(hex, nullptr, 16));
			i += 3; continue;
			}
		if (c == '*') { Skip.back() = true; i++; continue; }
		if (c == '~') { Emit(' '); i++; continue; }
		if (c == '-' || c == '_') { i++; continue; }
		if (c == '\r' || c == '\n') { Emit('\n'); i++; continue; }
		std::string sWord;
		while (i < iSize && isalpha((unsigned char) szRtf[i])) sWord += szRtf[i++];
		bool fParam = false; int iParam = 0; bool fNeg = false;
		if (i < iSize && szRtf[i] == '-') { fNeg = true; i++; }
		while (i < iSize && isdigit((unsigned char) szRtf[i])) { fParam = true; iParam = iParam * 10 + (szRtf[i++] - '0'); }
		if (fNeg) iParam = -iParam;
		if (i < iSize && szRtf[i] == ' ') i++;
		if (sWord == "par" || sWord == "line") { if (!Skip.back()) sOut += '\n'; }
		else if (sWord == "tab") Emit(' ');
		else if (sWord == "fonttbl" || sWord == "colortbl" || sWord == "stylesheet" || sWord == "info" ||
		         sWord == "pict" || sWord == "header" || sWord == "footer" || sWord == "object")
			Skip.back() = true;
		else if (sWord == "u" && fParam)
			{
			/* unicode char: keep Latin-1 range, the fallback char follows */
			int cp = iParam < 0 ? iParam + 65536 : iParam;
			if (!Skip.back()) sOut += cp < 256 ? (char) cp : '?';
			iSkipChars = 1;
			}
		(void) fParam;
		}
	/* tidy up: trim lines, collapse blank lines */
	std::string sClean;
	size_t p = 0;
	int iBlank = 0;
	while (p <= sOut.size())
		{
		size_t q = sOut.find('\n', p);
		if (q == std::string::npos) q = sOut.size();
		std::string sLine = sOut.substr(p, q - p);
		while (!sLine.empty() && (sLine.back() == ' ' || sLine.back() == '\t')) sLine.pop_back();
		size_t a = sLine.find_first_not_of(" \t");
		sLine = a == std::string::npos ? "" : sLine.substr(a);
		if (sLine.empty()) iBlank++;
		else
			{
			if (!sClean.empty()) sClean += iBlank ? "\n\n" : "\n";
			sClean += sLine;
			iBlank = 0;
			}
		p = q + 1;
		}
	return sClean;
	}

/* --------------------------------------------------------------- groups --- */

static bool LoadEntryString(C4Group &rGroup, const char *szEntry, std::string &rOut)
	{
	BYTE *pBuf = nullptr; int iSize = 0;
	if (!rGroup.LoadEntry(szEntry, &pBuf, &iSize, 1)) return false;
	rOut.assign((const char *) pBuf, iSize);
	delete [] pBuf;
	return true;
	}

static bool LoadEntryBytes(C4Group &rGroup, const char *szEntry, std::vector<uint8_t> &rOut)
	{
	BYTE *pBuf = nullptr; int iSize = 0;
	if (!rGroup.LoadEntry(szEntry, &pBuf, &iSize, 0)) return false;
	rOut.assign(pBuf, pBuf + iSize);
	delete [] pBuf;
	return true;
	}

static std::string StripExtension(const std::string &s)
	{
	size_t p = s.rfind('.');
	return p == std::string::npos ? s : s.substr(0, p);
	}

bool FeCatalog::LoadItem(C4Group &rGroup, FeItem &rItem)
	{
	const char *szLang = Lang.c_str();
	const char *szOther = SEqualNoCase(szLang, "DE") ? "US" : "DE";
	std::string sTitleTxt, sTitle;
	if (LoadEntryString(rGroup, C4CFN_Title, sTitleTxt))
		{
		sTitle = FeLanguageLine(sTitleTxt.c_str(), szLang);
		if (sTitle.empty()) sTitle = FeLanguageLine(sTitleTxt.c_str(), szOther);
		}
	if (!rItem.Folder)
		{
		C4Scenario *pC4S = new C4Scenario;
		if (pC4S->Load(rGroup))
			{
			if (sTitle.empty()) sTitle = pC4S->Head.Title;
			rItem.MaxPlayer = SDL_clamp(pC4S->Head.MaxPlayer, 0, C4S_MaxPlayer);
			if (pC4S->Head.MissionAccess[0])
				rItem.Locked = !SIsModule(Config.General.MissionAccess, pC4S->Head.MissionAccess);
			}
		delete pC4S;
		}
	if (sTitle.empty()) sTitle = StripExtension(rItem.FileName);
	rItem.Title = FeCp1252ToUtf8(sTitle.c_str());
	/* description */
	std::string sRtf;
	char szDesc[32];
	sprintf(szDesc, "Desc%s.rtf", szLang);
	bool fDesc = LoadEntryString(rGroup, szDesc, sRtf);
	if (!fDesc) { sprintf(szDesc, "Desc%s.rtf", szOther); fDesc = LoadEntryString(rGroup, szDesc, sRtf); }
	if (fDesc)
		{
		std::string sText = FeRtfToText(sRtf.data(), sRtf.size());
		/* the first paragraph usually repeats the title */
		size_t p = sText.find('\n');
		if (p != std::string::npos && SEqualNoCase(sText.substr(0, p).c_str(), sTitle.c_str()))
			sText = sText.substr(sText.find_first_not_of('\n', p) == std::string::npos ? sText.size() : sText.find_first_not_of('\n', p));
		rItem.Desc = FeCp1252ToUtf8(sText.c_str());
		}
	LoadEntryBytes(rGroup, C4CFN_ScenarioTitle, rItem.TitleBmp);
	if (rItem.Folder)
		rItem.ChildCount = rGroup.EntryCount("*.c4s") + rGroup.EntryCount("*.c4f");
	return true;
	}

static void ListEntries(C4Group &rGroup, std::vector<std::string> &rFolders, std::vector<std::string> &rScenarios)
	{
	char szName[_MAX_PATH + 1];
	rGroup.ResetSearch();
	while (rGroup.FindNextEntry("*.c4f", szName)) rFolders.push_back(szName);
	rGroup.ResetSearch();
	while (rGroup.FindNextEntry("*.c4s", szName)) rScenarios.push_back(szName);
	}

static void LoadChildList(FeCatalog &rCat, C4Group &rGroup, const std::string &sPrefix, std::vector<FeItem> &rOut,
                          bool (FeCatalog::*pLoad)(C4Group &, FeItem &))
	{
	std::vector<std::string> Folders, Scenarios;
	ListEntries(rGroup, Folders, Scenarios);
	for (int iPass = 0; iPass < 2; iPass++)
		for (const std::string &s : iPass ? Scenarios : Folders)
			{
			FeItem Item;
			Item.Folder = !iPass;
			Item.FileName = s;
			Item.Path = sPrefix.empty() ? s : sPrefix + "\\" + s;
			C4Group Child;
			if (!Child.OpenAsChild(&rGroup, s.c_str())) continue;
			(rCat.*pLoad)(Child, Item);
			Child.Close();
			rOut.push_back(std::move(Item));
			}
	}

/* directory path for C4Group::Open (no trailing separator) */
static std::string DirPath(const char *szDir)
	{
	std::string s = szDir ? szDir : "";
	while (s.size() > 1 && (s.back() == '\\' || s.back() == '/')) s.pop_back();
	return s.empty() ? std::string(".") : s;
	}

void FeCatalog::Scan()
	{
	Root.clear();
	C4Group Data;
	if (!Data.Open(DirPath(Config.General.ExePath).c_str())) return;
	LoadChildList(*this, Data, "", Root, &FeCatalog::LoadItem);
	Data.Close();
	}

void FeCatalog::LoadChildren(FeItem &rFolder)
	{
	if (rFolder.ChildrenLoaded) return;
	rFolder.ChildrenLoaded = true;
	rFolder.Children.clear();
	C4Group Folder;
	if (!Folder.Open(rFolder.Path.c_str())) return;
	LoadChildList(*this, Folder, rFolder.Path, rFolder.Children, &FeCatalog::LoadItem);
	Folder.Close();
	}

/* -------------------------------------------------------------- players --- */

static std::string PlayerDir()
	{
	return Config.General.PlayerPath[0] ? Config.General.PlayerPath : Config.General.ExePath;
	}

void FeCatalog::ScanPlayers()
	{
	Players.clear();
	C4Group Dir;
	if (!Dir.Open(DirPath(PlayerDir().c_str()).c_str())) return;
	char szName[_MAX_PATH + 1];
	std::vector<std::string> Names;
	Dir.ResetSearch();
	while (Dir.FindNextEntry("*.c4p", szName)) Names.push_back(szName);
	for (const std::string &s : Names)
		{
		C4Group Plr;
		if (!Plr.OpenAsChild(&Dir, s.c_str())) continue;
		C4PlayerInfoCore *pCore = new C4PlayerInfoCore;
		if (pCore->Load(Plr))
			{
			FePlayer P;
			P.FileName = s;
			/* the engine's ExePath is the working directory: keep paths there relative */
			P.Path = Config.General.PlayerPath[0] ? std::string(Config.General.PlayerPath) + s : s;
			P.Name = FeCp1252ToUtf8(pCore->Name);
			P.Comment = FeCp1252ToUtf8(pCore->Comment);
			P.RankName = FeCp1252ToUtf8(pCore->RankName);
			P.Rank = pCore->Rank; P.Score = pCore->Score;
			P.Rounds = pCore->Rounds; P.RoundsWon = pCore->RoundsWon; P.RoundsLost = pCore->RoundsLost;
			P.Color = SDL_clamp(pCore->PrefColor, 0, C4MaxColor - 1);
			P.Control = pCore->PrefControl;
			LoadEntryBytes(Plr, C4CFN_Portrait, P.Portrait);
			Players.push_back(std::move(P));
			}
		delete pCore;
		Plr.Close();
		}
	Dir.Close();
	std::sort(Players.begin(), Players.end(), [](const FePlayer &a, const FePlayer &b) { return SDL_strcasecmp(a.Name.c_str(), b.Name.c_str()) < 0; });
	}

bool FeCatalog::CreatePlayer(const std::string &sNameUtf8, int iColor, int iControl, std::string &rError, std::string *pFileName)
	{
	std::string sName = FeUtf8ToCp1252(sNameUtf8);
	while (!sName.empty() && sName.back() == ' ') sName.pop_back();
	while (!sName.empty() && sName[0] == ' ') sName.erase(0, 1);
	if (sName.empty()) { rError = "name"; return false; }
	if (sName.size() > C4MaxName) sName.resize(C4MaxName);
	/* file name: ASCII only (the native file layer does not convert cp1252 names),
	   no path separators or reserved characters; the name inside keeps its umlauts */
	std::string sFile;
	for (char ch : sName)
		{
		unsigned char c = (unsigned char) ch;
		switch (c)
			{
			case 0xE4: sFile += "ae"; continue; case 0xC4: sFile += "Ae"; continue;
			case 0xF6: sFile += "oe"; continue; case 0xD6: sFile += "Oe"; continue;
			case 0xFC: sFile += "ue"; continue; case 0xDC: sFile += "Ue"; continue;
			case 0xDF: sFile += "ss"; continue;
			}
		sFile += (c < 32 || c > 126 || strchr("\\/:*?\"<>|.", c)) ? '_' : (char) c;
		}
	sFile += ".c4p";
	std::string sPath = PlayerDir() + sFile;
	if (FileExists(sPath.c_str())) { rError = "exists"; return false; }
	C4RankSystem Ranks;
	Ranks.Init("Software\\RedWolf Design\\Clonk 4\\ClonkRanks", LoadResStr(IDS_GAME_DEFRANKS), 1000);
	C4PlayerInfoCore *pCore = new C4PlayerInfoCore;
	pCore->Default(&Ranks);
	SCopy(sName.c_str(), pCore->Name, C4MaxName);
	pCore->PrefColor = SDL_clamp(iColor, 0, C4MaxColor - 1);
	pCore->PrefControl = iControl;
	C4Group Grp;
	bool fOk = Grp.Open(sPath.c_str(), TRUE) && pCore->Save(Grp) && Grp.Close();
	delete pCore;
	if (!fOk) { rError = "write"; EraseFile(sPath.c_str()); return false; }
	if (pFileName) *pFileName = sFile;
	return true;
	}

bool FeCatalog::UpdatePlayer(const FePlayer &rPlayer, int iColor, int iControl)
	{
	C4Group Grp;
	if (!Grp.Open(rPlayer.Path.c_str())) return false;
	C4PlayerInfoCore *pCore = new C4PlayerInfoCore;
	bool fOk = pCore->Load(Grp);
	if (fOk)
		{
		pCore->PrefColor = SDL_clamp(iColor, 0, C4MaxColor - 1);
		pCore->PrefControl = iControl;
		fOk = pCore->Save(Grp);
		}
	delete pCore;
	return Grp.Close() && fOk;
	}
