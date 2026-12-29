/* OpenPlanet Engine - TCP byte stream (replacement for skstream).
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * Blocking, buffered IPv4 TCP stream with the semantics the original network
 * code relies on. All waits are sliced (100 ms) and abort when the calling
 * thread was asked to stop (PlatformThreadStopRequested), which replaces
 * TerminateThread on threads blocked in accept/recv.
 * Pure C++ header: no system headers, safe to include from engine headers. */
#pragma once
#include <stddef.h>
#include <stdint.h>

/* Checked about every 100 ms while a call waits for the other side; true ends the wait with an error. */
void PortNetSetAbortCheck(bool (*pfCheck)());

class PortSocket
	{
	public:
		enum Role { Server = 0, Client = 1 }; // same numbering as C4STRM_Server/Client
		PortSocket();
		explicit PortSocket(intptr_t nativeSocket); // adopt accepted socket
		~PortSocket();
	private:
		PortSocket(const PortSocket &); // not copyable
		PortSocket &operator=(const PortSocket &);
	public:
		// Client: connect to addr:port (host name or dotted quad).
		// Server: bind port, listen, accept exactly one peer (blocks).
		void Open(const char *szAddr, int iPort, int iRole);
		void Close();
		bool IsOpen() const;          // socket valid
		bool Good() const;            // open and no I/O error / EOF so far
		// Listener (server side, many peers): Create binds, Listen accepts one.
		void Create(int iPort);
		bool HasSocket() const;
		void Listen(PortSocket **ppNew);
		// Non-blocking state queries
		bool IsReadable();
		bool IsWriteable();
		// Exact-length blocking I/O. Read fails on EOF/error/stop request.
		// Write is buffered, Flush sends.
		bool Read(void *pData, size_t iSize);
		// Read fails after this time without any data (default: never)
		void SetReadTimeout(int iMilliseconds) { iReadTimeout = iMilliseconds; }
		bool Write(const void *pData, size_t iSize);
		bool Flush();
		// Info
		char *GetPeerAddress(char *szBuf, int iSize) const; // NULL on failure
		unsigned short GetPeerPort() const;
		int GetLastError() const { return iLastError; }
	private:
		intptr_t Sock;
		bool fFail;
		int iLastError;
		int iReadTimeout = -1;
		unsigned char OutBuf[0x4000];
		size_t iOut;
		bool SendAll(const unsigned char *p, size_t n);
	};

/* Little endian helpers for wire formats (all supported targets are LE, but the
 * wire format is defined as LE regardless of host). */
inline void PortPutLE32(unsigned char *p, unsigned int v) { p[0]=(unsigned char)v; p[1]=(unsigned char)(v>>8); p[2]=(unsigned char)(v>>16); p[3]=(unsigned char)(v>>24); }
inline unsigned int PortGetLE32(const unsigned char *p) { return (unsigned int)p[0] | ((unsigned int)p[1]<<8) | ((unsigned int)p[2]<<16) | ((unsigned int)p[3]<<24); }

/* LAN discovery (port extension, not part of the original protocol): a host
 * broadcasts a short UDP datagram every 2 s on port PortLanPort, the start
 * menu listens there and lists the games found. Strings are cp1252. */
const int PortLanPort = 11113;
struct PortLanGame
	{
	char Address[64];   /* sender (dotted quad) */
	char Name[64];      /* host name (Config Network.LocalName) */
	char Title[128];    /* scenario title */
	int Port;           /* TCP control port */
	bool Lobby;         /* waiting in the lobby (else running, runtime join) */
	unsigned AgeMs;     /* since the last datagram */
	};
/* host side (C4Network) */
void PortLanAnnounceStart(const char *szName, const char *szTitle, int iPort, bool fLobby);
void PortLanAnnounceSetLobby(bool fLobby);
void PortLanAnnounceStop();
/* menu side: listen while browsing; Get returns up to iMax games seen in the last 6 s */
bool PortLanBrowseStart();
void PortLanBrowseStop();
int PortLanBrowseGet(PortLanGame *pOut, int iMax);
/* IPv4 addresses of this machine (no loopback), for display. Returns count. */
int PortLocalAddresses(char (*pOut)[64], int iMax);
/* Name of this computer without domain ("" if unknown). */
bool PortHostName(char *szBuf, int iSize);
