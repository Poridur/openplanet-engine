/* OpenPlanet Engine - start menu: network game dialog (see FeNetwork.h)
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE. */
#include <C4Include.h>
#include <SDL3/SDL.h>
#include "FeNetwork.h"

static const char *const NetDE[N_COUNT] = {
	"Netzwerk", "Netzwerkspiel", "Spiel hosten", "Spiel beitreten", "Szenario",
	"Wähle zuerst im Reiter Spielen ein Szenario aus.", "Deine Spieler", "Noch kein Spieler gewählt",
	"Mit Lobby", "Sofort starten",
	"Mitspieler treten in der Lobby bei; du startest die Runde mit der Eingabetaste.",
	"Die Runde beginnt sofort, Mitspieler können jederzeit dazukommen.",
	"Deine Adresse im Netz", "keine Netzwerkverbindung gefunden", "Adresse des Hosts (IP oder Name)",
	"Im lokalen Netz gefunden", "Suche im lokalen Netz ...", "LAN-Suche nicht verfügbar (UDP-Port 11113 belegt)",
	"Lobby", "läuft", "Hosten", "Beitreten",
	"Firewall: TCP-Port 11111 muss beim Host erreichbar sein (LAN-Suche: UDP 11113). Alle Rechner brauchen dieselben Spieldaten." };

static const char *const NetUS[N_COUNT] = {
	"Network", "Network game", "Host a game", "Join a game", "Scenario",
	"Choose a scenario in the Play tab first.", "Your players", "No player selected yet",
	"With lobby", "Start at once",
	"Others join in the lobby; you start the round with the Return key.",
	"The round starts at once, others can join at any time.",
	"Your network address", "no network connection found", "Host address (IP or name)",
	"Found in the local network", "Searching the local network ...", "LAN search not available (UDP port 11113 in use)",
	"lobby", "running", "Host", "Join",
	"Firewall: the host must accept TCP port 11111 (LAN search: UDP 11113). All computers need the same game data." };

const char *FeNet::Text(bool fUS, int id)
	{
	if (id < 0 || id >= N_COUNT) return "";
	return (fUS ? NetUS : NetDE)[id];
	}

void FeNet::Open()
	{
	if (Opened) return;
	Opened = true;
	Browsing = PortLanBrowseStart();
	char Addr[8][64];
	int n = PortLocalAddresses(Addr, 8);
	LocalAddrs.clear();
	for (int i = 0; i < n; i++) LocalAddrs.push_back(Addr[i]);
	Games.clear();
	NextPoll = 0;
	}

void FeNet::Close()
	{
	if (!Opened) return;
	Opened = false;
	PortLanBrowseStop();
	Browsing = false;
	Games.clear();
	}

void FeNet::Poll()
	{
	if (!Opened) return;
	unsigned long long now = SDL_GetTicks();
	if (now < NextPoll) return;
	NextPoll = now + 250;
	PortLanGame G[16];
	int n = PortLanBrowseGet(G, 16);
	Games.assign(G, G + n);
	}

std::string FeNet::HostCmdLine(const std::string &sScenario, const std::string &sPlayers, bool fLobby)
	{
	return "\"" + sScenario + "\"" + sPlayers + (fLobby ? " \"/Lobby\"" : "");
	}

std::string FeNet::JoinCmdLine(const std::string &sAddress, const std::string &sPlayers)
	{
	return "\"/Join:" + sAddress + "\"" + sPlayers;
	}

void FeNet::Activate(bool fActive, const std::string &sName)
	{
	Config.Network.Active = fActive;
	/* the name must differ between the computers of a game (the host refuses
	   duplicates): the computer name, else the first player's name */
	if (fActive && (!Config.Network.LocalName[0] || SEqual(Config.Network.LocalName, "Unknown")))
		{
		char szHost[CFG_MaxString + 1];
		if (PortHostName(szHost, sizeof szHost)) SCopy(szHost, Config.Network.LocalName, CFG_MaxString);
		else if (!sName.empty()) SCopy(sName.c_str(), Config.Network.LocalName, CFG_MaxString);
		}
	}
