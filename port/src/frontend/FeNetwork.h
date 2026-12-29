/* OpenPlanet Engine - start menu: network game dialog (host / join, LAN list)
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * Non-UI part of the "Network game" dialog drawn by FeMenu: texts, LAN
 * discovery (PortLanBrowse*, see PlatformSocket.h), local addresses and the
 * engine command line / configuration for hosting and joining. */
#pragma once

#include <string>
#include <vector>
#include <PlatformSocket.h>

enum FeNetStr
	{
	N_BUTTON, N_TITLE, N_HOST, N_JOIN, N_SCENARIO, N_NO_SCENARIO, N_PLAYERS, N_NO_PLAYER,
	N_LOBBY, N_DIRECT, N_LOBBY_HINT, N_DIRECT_HINT, N_YOUR_ADDR, N_NO_ADDR, N_ADDRESS, N_LAN,
	N_LAN_NONE, N_LAN_OFF, N_STATE_LOBBY, N_STATE_RUNNING, N_START_HOST, N_START_JOIN, N_PORTS, N_COUNT
	};

class FeNet
	{
	public:
		static const char *Text(bool fUS, int id);
		void Open();                 /* dialog shown: start LAN listening, read local addresses */
		void Close();                /* dialog closed */
		bool IsOpen() const { return Opened; }
		void Poll();                 /* refresh Games (throttled) */
		std::vector<PortLanGame> Games;
		std::vector<std::string> LocalAddrs;
		bool Browsing = false;       /* UDP port could be bound */
		/* engine configuration and command line; szPlayers: quoted player paths (cp1252) */
		static std::string HostCmdLine(const std::string &sScenario, const std::string &sPlayers, bool fLobby);
		static std::string JoinCmdLine(const std::string &sAddress, const std::string &sPlayers);
		/* sets [Network] Active and, if unset, LocalName (cp1252) */
		static void Activate(bool fActive, const std::string &sName);
	private:
		bool Opened = false;
		unsigned long long NextPoll = 0;
	};
