/* OpenPlanet Engine - TCP byte stream. Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE. */
#include <PlatformSocket.h>
#include <PlatformThread.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <chrono>

#ifdef _WIN32
/* Windows: no Platform.h here (it clashes with <windows.h>); PlatformNet.h is not
 * included either, its Windows declarations are repeated below with real types. */
#include <winsock2.h>
#include <ws2tcpip.h>
typedef int SLEN;
static const SOCKET NoSock = INVALID_SOCKET;
#define NET_POLL WSAPoll
#define NET_ERRNO WSAGetLastError()
static void NetInit() { static bool f = false; if (!f) { WSADATA d; WSAStartup(MAKEWORD(2,2), &d); f = true; } }
static void SetNonBlock(SOCKET s, bool f) { u_long m = f ? 1 : 0; ioctlsocket(s, FIONBIO, &m); }
static bool WouldBlock(int e) { return e == WSAEWOULDBLOCK || e == WSAEINPROGRESS; }
#else
#include <PlatformNet.h>
#include <poll.h>
#include <netinet/tcp.h>
#include <fcntl.h>
typedef socklen_t SLEN;
static const SOCKET NoSock = -1;
#define NET_POLL poll
#define NET_ERRNO errno
static void NetInit() { WSADATA d; WSAStartup(MAKEWORD(1,1), &d); }
static void SetNonBlock(SOCKET s, bool f) { int fl = fcntl(s, F_GETFL, 0); fcntl(s, F_SETFL, f ? (fl | O_NONBLOCK) : (fl & ~O_NONBLOCK)); }
static bool WouldBlock(int e) { return e == EWOULDBLOCK || e == EAGAIN || e == EINPROGRESS || e == EINTR; }
#endif

#ifdef _WIN32
typedef WSAPOLLFD PollFd;
#else
typedef struct pollfd PollFd;
#endif

static const int SliceMs = 100;

static bool (*AbortCheck)() = NULL;
void PortNetSetAbortCheck(bool (*pfCheck)()) { AbortCheck = pfCheck; }

enum WaitResult { W_Ready, W_Timeout, W_Stop, W_Error };

// Wait until the socket has the given events. iTimeoutMs<0: forever.
// Sliced so a stop request on the calling thread is noticed.
static WaitResult WaitSocket(SOCKET s, short sEvents, int iTimeoutMs)
	{
	auto tEnd = std::chrono::steady_clock::now() + std::chrono::milliseconds(iTimeoutMs < 0 ? 0 : iTimeoutMs);
	bool fSlept = false;
	for (;;)
		{
		if (PlatformThreadStopRequested()) return W_Stop;
		if (fSlept && AbortCheck && AbortCheck()) return W_Stop; // program is asked to end
		fSlept = true;
		PollFd fd; fd.fd = s; fd.events = sEvents; fd.revents = 0;
		int r = NET_POLL(&fd, 1, SliceMs);
		if (r > 0) return (fd.revents & (sEvents | POLLERR | POLLHUP)) ? W_Ready : W_Error;
		if (r < 0 && !WouldBlock(NET_ERRNO)) return W_Error;
		if (iTimeoutMs >= 0 && std::chrono::steady_clock::now() >= tEnd) return W_Timeout;
		}
	}


// Notice within about 30 s that the other machine is gone (switched off, cable pulled).
// Without this the lockstep waits for it forever, because nothing closes the connection.
static void SetDeadPeerDetection(SOCKET s)
	{
	int one = 1; setsockopt(s, SOL_SOCKET, SO_KEEPALIVE, (const char *) &one, sizeof one);
	int idle = 10, interval = 5, count = 4;
#if defined(TCP_KEEPIDLE)
	setsockopt(s, IPPROTO_TCP, TCP_KEEPIDLE, (const char *) &idle, sizeof idle);
#elif defined(TCP_KEEPALIVE)
	setsockopt(s, IPPROTO_TCP, TCP_KEEPALIVE, (const char *) &idle, sizeof idle); // macOS, iOS
#endif
#ifdef TCP_KEEPINTVL
	setsockopt(s, IPPROTO_TCP, TCP_KEEPINTVL, (const char *) &interval, sizeof interval);
#endif
#ifdef TCP_KEEPCNT
	setsockopt(s, IPPROTO_TCP, TCP_KEEPCNT, (const char *) &count, sizeof count);
#endif
	// data that is not acknowledged (keepalive probes are only sent on idle connections)
	int secs = 30, ms = 30000; (void) secs; (void) ms;
#if defined(TCP_USER_TIMEOUT)
	setsockopt(s, IPPROTO_TCP, TCP_USER_TIMEOUT, (const char *) &ms, sizeof ms);   // Linux, Android
#elif defined(TCP_RXT_CONNDROPTIME)
	setsockopt(s, IPPROTO_TCP, TCP_RXT_CONNDROPTIME, (const char *) &secs, sizeof secs); // macOS, iOS
#elif defined(TCP_MAXRT)
	setsockopt(s, IPPROTO_TCP, TCP_MAXRT, (const char *) &secs, sizeof secs);      // Windows
#endif
	(void) idle; (void) interval; (void) count;
	}

// Resolve and connect (IPv4), 10 s timeout, interruptible. Returns NoSock and
// sets *piErr (1 socket, 3 resolve, 4 connect) on failure.
static SOCKET ConnectTcp(const char *szAddr, int iPort, int *piErr)
	{
	NetInit();
	if (!szAddr || !szAddr[0]) { *piErr = 3; return NoSock; }
	struct addrinfo hints; memset(&hints, 0, sizeof hints);
	hints.ai_family = AF_INET; hints.ai_socktype = SOCK_STREAM;
	char szPort[16]; snprintf(szPort, sizeof szPort, "%d", iPort);
	struct addrinfo *pRes = NULL;
	if (getaddrinfo(szAddr, szPort, &hints, &pRes) != 0 || !pRes) { *piErr = 3; return NoSock; }
	SOCKET s = socket(pRes->ai_family, pRes->ai_socktype, pRes->ai_protocol);
	if (s == NoSock) { freeaddrinfo(pRes); *piErr = 1; return NoSock; }
#if !defined(_WIN32) && defined(SO_NOSIGPIPE)
	int one = 1; setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, (const char *) &one, sizeof one);
#endif
	SetNonBlock(s, true);
	int r = connect(s, pRes->ai_addr, (SLEN) pRes->ai_addrlen);
	freeaddrinfo(pRes);
	bool fOk = (r == 0);
	if (!fOk && WouldBlock(NET_ERRNO))
		{
		if (WaitSocket(s, POLLOUT, 10000) == W_Ready)
			{
			int err = 0; SLEN l = sizeof err;
			getsockopt(s, SOL_SOCKET, SO_ERROR, (char *) &err, &l);
			fOk = (err == 0);
			}
		}
	if (!fOk)
		{
#ifdef _WIN32
		closesocket(s);
#else
		close(s);
#endif
		*piErr = 4; return NoSock;
		}
	SetNonBlock(s, false);
	int nd = 1; setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (const char *) &nd, sizeof nd);
	SetDeadPeerDetection(s);
	return s;
	}

PortSocket::PortSocket() : Sock((intptr_t) NoSock), fFail(false), iLastError(0), iOut(0)
	{
	NetInit();
	}

PortSocket::PortSocket(intptr_t nativeSocket) : Sock(nativeSocket), fFail(false), iLastError(0), iOut(0)
	{
	NetInit();
	}

PortSocket::~PortSocket()
	{
	Close();
	}

bool PortSocket::IsOpen() const { return Sock != (intptr_t) NoSock; }
bool PortSocket::Good() const { return IsOpen() && !fFail; }
bool PortSocket::HasSocket() const { return IsOpen(); }

void PortSocket::Close()
	{
	if (IsOpen())
		{
		if (!fFail) Flush();
#ifdef _WIN32
		closesocket((SOCKET) Sock);
#else
		close((int) Sock);
#endif
		}
	Sock = (intptr_t) NoSock; iOut = 0;
	}

// Create a bound IPv4 TCP socket (any address) on iPort.
void PortSocket::Create(int iPort)
	{
	Close(); fFail = false;
	SOCKET s = socket(AF_INET, SOCK_STREAM, 0);
	if (s == NoSock) { iLastError = 1; return; }
#ifndef _WIN32
	int one = 1; setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (const char *) &one, sizeof one);
#ifdef SO_NOSIGPIPE
	setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, (const char *) &one, sizeof one);
#endif
#endif
	struct sockaddr_in sa; memset(&sa, 0, sizeof sa);
	sa.sin_family = AF_INET;
	sa.sin_addr.s_addr = htonl(INADDR_ANY);
	sa.sin_port = htons((unsigned short) iPort);
	if (bind(s, (struct sockaddr *) &sa, sizeof sa) != 0)
		{
#ifdef _WIN32
		closesocket(s);
#else
		close(s);
#endif
		iLastError = 2; return;
		}
	Sock = (intptr_t) s;
	}

// Accept one peer on the bound socket (interruptible).
void PortSocket::Listen(PortSocket **ppNew)
	{
	*ppNew = NULL;
	if (!IsOpen()) { iLastError = 5; return; }
	if (listen((SOCKET) Sock, 5) != 0) { Close(); iLastError = 5; return; }
	SetNonBlock((SOCKET) Sock, true);
	for (;;)
		{
		WaitResult w = WaitSocket((SOCKET) Sock, POLLIN, -1);
		if (w == W_Stop) { iLastError = 6; return; }
		if (w == W_Error) { Close(); iLastError = 6; return; }
		SOCKET c = accept((SOCKET) Sock, NULL, NULL);
		if (c == NoSock)
			{
			if (WouldBlock(NET_ERRNO)) continue;
			Close(); iLastError = 6; return;
			}
		SetNonBlock(c, false);
#if !defined(_WIN32) && defined(SO_NOSIGPIPE)
		int one = 1; setsockopt(c, SOL_SOCKET, SO_NOSIGPIPE, (const char *) &one, sizeof one);
#endif
		{ int nd = 1; setsockopt(c, IPPROTO_TCP, TCP_NODELAY, (const char *) &nd, sizeof nd); }
		SetDeadPeerDetection(c);
		*ppNew = new PortSocket((intptr_t) c);
		return;
		}
	}

void PortSocket::Open(const char *szAddr, int iPort, int iRole)
	{
	Close(); fFail = false; iLastError = 0;
	if (iRole == Server)
		{
		// Original semantics: bind port, accept one peer, drop the listener.
		Create(iPort);
		if (!IsOpen()) return;
		PortSocket *pNew = NULL;
		Listen(&pNew);
		if (!pNew) { Close(); return; }
		Close();
		Sock = pNew->Sock; pNew->Sock = (intptr_t) NoSock;
		delete pNew;
		return;
		}
	// Client
	SOCKET s = ConnectTcp(szAddr, iPort, &iLastError);
	if (s == NoSock) return;
	Sock = (intptr_t) s;
	}

bool PortSocket::IsReadable()
	{
	if (!IsOpen()) return false;
	PollFd fd; fd.fd = (SOCKET) Sock; fd.events = POLLIN; fd.revents = 0;
	return NET_POLL(&fd, 1, 0) > 0;
	}

bool PortSocket::IsWriteable()
	{
	if (!IsOpen()) return false;
	PollFd fd; fd.fd = (SOCKET) Sock; fd.events = POLLOUT; fd.revents = 0;
	return NET_POLL(&fd, 1, 0) > 0;
	}

bool PortSocket::Read(void *pData, size_t iSize)
	{
	if (!Good()) return false;
	unsigned char *p = (unsigned char *) pData;
	while (iSize)
		{
		if (WaitSocket((SOCKET) Sock, POLLIN, iReadTimeout) != W_Ready) { fFail = true; return false; }
		int n = (int) recv((SOCKET) Sock, (char *) p, (int) (iSize > 0x10000 ? 0x10000 : iSize), 0);
		if (n == 0) { fFail = true; return false; } // peer closed
		if (n < 0) { if (WouldBlock(NET_ERRNO)) continue; iLastError = NET_ERRNO; fFail = true; return false; }
		p += n; iSize -= n;
		}
	return true;
	}

bool PortSocket::SendAll(const unsigned char *p, size_t n)
	{
	while (n)
		{
		if (WaitSocket((SOCKET) Sock, POLLOUT, -1) != W_Ready) { fFail = true; return false; }
		int flags = 0;
#ifdef MSG_NOSIGNAL
		flags = MSG_NOSIGNAL;
#endif
		int r = (int) send((SOCKET) Sock, (const char *) p, (int) (n > 0x10000 ? 0x10000 : n), flags);
		if (r < 0) { if (WouldBlock(NET_ERRNO)) continue; iLastError = NET_ERRNO; fFail = true; return false; }
		if (r == 0) { fFail = true; return false; }
		p += r; n -= r;
		}
	return true;
	}

bool PortSocket::Write(const void *pData, size_t iSize)
	{
	if (!Good()) return false;
	const unsigned char *p = (const unsigned char *) pData;
	while (iSize)
		{
		size_t c = sizeof OutBuf - iOut; if (c > iSize) c = iSize;
		memcpy(OutBuf + iOut, p, c); iOut += c; p += c; iSize -= c;
		if (iOut == sizeof OutBuf && !Flush()) return false;
		}
	return true;
	}

bool PortSocket::Flush()
	{
	if (!IsOpen()) return false;
	if (!iOut) return true;
	size_t n = iOut; iOut = 0;
	return SendAll(OutBuf, n);
	}

char *PortSocket::GetPeerAddress(char *szBuf, int iSize) const
	{
	if (!IsOpen() || iSize <= 0) return NULL;
	struct sockaddr_in sa; SLEN l = sizeof sa;
	if (getpeername((SOCKET) Sock, (struct sockaddr *) &sa, &l) != 0) return NULL;
	char tmp[64];
	if (!inet_ntop(AF_INET, &sa.sin_addr, tmp, sizeof tmp)) return NULL;
	strncpy(szBuf, tmp, iSize - 1); szBuf[iSize - 1] = 0;
	return szBuf;
	}

unsigned short PortSocket::GetPeerPort() const
	{
	if (!IsOpen()) return 0;
	struct sockaddr_in sa; SLEN l = sizeof sa;
	if (getpeername((SOCKET) Sock, (struct sockaddr *) &sa, &l) != 0) return 0;
	return ntohs(sa.sin_port);
	}

#ifndef _WIN32
#include <signal.h>
int WSAStartup(WORD, WSADATA *)
	{
	static bool fDone = false;
	if (!fDone) { signal(SIGPIPE, SIG_IGN); fDone = true; }
	return 0;
	}
#endif

/* --- helpers for StdHTTP: interruptible blocking send/recv (30 s idle limit) --- */
#ifdef _WIN32
int PortWSAStartup(unsigned short, void *) { NetInit(); return 0; }
int PortCloseSocket(SOCKET s) { return closesocket(s); }
#endif
SOCKET PortConnectTcp(const char *szHost, int iPort)
	{
	int e; return (SOCKET) ConnectTcp(szHost, iPort, &e);
	}

int PortRecv(SOCKET s, void *pBuf, int iSize)
	{
	if (WaitSocket(s, POLLIN, 30000) != W_Ready) return -1;
	int flags = 0;
	return (int) recv(s, (char *) pBuf, iSize, flags);
	}

int PortRecvWait(SOCKET s, void *pBuf, int iSize, int iTimeoutMs)
	{
	WaitResult w = WaitSocket(s, POLLIN, iTimeoutMs);
	if (w == W_Timeout) return -2;
	if (w != W_Ready) return -1;
	return (int) recv(s, (char *) pBuf, iSize, 0);
	}

int PortSend(SOCKET s, const void *pBuf, int iSize)
	{
	const unsigned char *p = (const unsigned char *) pBuf; int iLeft = iSize;
	while (iLeft > 0)
		{
		if (WaitSocket(s, POLLOUT, 30000) != W_Ready) return -1;
		int flags = 0;
#ifdef MSG_NOSIGNAL
		flags = MSG_NOSIGNAL;
#endif
		int r = (int) send(s, (const char *) p, iLeft, flags);
		if (r < 0) { if (WouldBlock(NET_ERRNO)) continue; return -1; }
		p += r; iLeft -= r;
		}
	return iSize;
	}

bool PortLocalAddress(SOCKET s, char *szBuf, int iSize)
	{
	struct sockaddr_in sa; SLEN l = sizeof sa;
	if (getsockname(s, (struct sockaddr *) &sa, &l) != 0) return false;
	const char *sz = inet_ntoa(sa.sin_addr);
	if (!sz || (int) strlen(sz) >= iSize) return false;
	strcpy(szBuf, sz);
	return true;
	}

/* ===================================================== LAN discovery === */
/* Datagram (UDP, broadcast to PortLanPort and to 127.0.0.1 for games on the
 * same machine): "OPENPLANET1\n<id>\n<port>\n<lobby 0/1>\n<name>\n<title>\n" */

#include <atomic>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#ifndef _WIN32
#include <ifaddrs.h>
#include <net/if.h>
#endif

namespace {

std::mutex LanMutex;
std::thread LanAnnounceThread, LanBrowseThread;
std::atomic<bool> LanAnnounceStop{false}, LanBrowseStop{false};
std::string LanPayload; unsigned LanId = 0; int LanPort = 0; bool LanLobby = false;
std::string LanName, LanTitle;
struct LanEntry { PortLanGame Game; std::chrono::steady_clock::time_point Seen; };
std::map<unsigned, LanEntry> LanGames;

void CloseSock(SOCKET s)
	{
#ifdef _WIN32
	closesocket(s);
#else
	close(s);
#endif
	}

void BuildPayload()
	{
	char sz[512];
	snprintf(sz, sizeof sz, "OPENPLANET1\n%u\n%d\n%d\n%s\n%s\n", LanId, LanPort, LanLobby ? 1 : 0, LanName.c_str(), LanTitle.c_str());
	LanPayload = sz;
	}

void AnnounceLoop()
	{
	SOCKET s = socket(AF_INET, SOCK_DGRAM, 0);
	if (s == NoSock) return;
	int one = 1;
	setsockopt(s, SOL_SOCKET, SO_BROADCAST, (const char *) &one, sizeof one);
	struct sockaddr_in to[2]; memset(to, 0, sizeof to);
	for (int i = 0; i < 2; i++) { to[i].sin_family = AF_INET; to[i].sin_port = htons((unsigned short) PortLanPort); }
	to[0].sin_addr.s_addr = htonl(INADDR_BROADCAST);
	to[1].sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	while (!LanAnnounceStop)
		{
		std::string p;
			{ std::lock_guard<std::mutex> l(LanMutex); p = LanPayload; }
		for (int i = 0; i < 2; i++) sendto(s, p.data(), (int) p.size(), 0, (struct sockaddr *) &to[i], sizeof to[i]);
		for (int t = 0; t < 20 && !LanAnnounceStop; t++) std::this_thread::sleep_for(std::chrono::milliseconds(100));
		}
	CloseSock(s);
	}

void Field(const char *&p, char *szOut, size_t iSize)
	{
	size_t n = 0;
	while (*p && *p != '\n') { if (n + 1 < iSize) szOut[n++] = *p; p++; }
	szOut[n] = 0;
	if (*p) p++;
	}

void BrowseLoop(SOCKET s)
	{
	char buf[600];
	while (!LanBrowseStop)
		{
		PollFd fd; fd.fd = s; fd.events = POLLIN; fd.revents = 0;
		if (NET_POLL(&fd, 1, SliceMs) <= 0) continue;
		struct sockaddr_in from; SLEN l = sizeof from;
		int n = (int) recvfrom(s, buf, sizeof buf - 1, 0, (struct sockaddr *) &from, &l);
		if (n <= 0) continue;
		buf[n] = 0;
		const char *p = buf;
		char szTag[16], szId[16], szPort[16], szLobby[4];
		PortLanGame G; memset(&G, 0, sizeof G);
		Field(p, szTag, sizeof szTag);
		if (strcmp(szTag, "OPENPLANET1")) continue;
		Field(p, szId, sizeof szId); Field(p, szPort, sizeof szPort); Field(p, szLobby, sizeof szLobby);
		Field(p, G.Name, sizeof G.Name); Field(p, G.Title, sizeof G.Title);
		G.Port = atoi(szPort); G.Lobby = szLobby[0] == '1';
		if (!inet_ntop(AF_INET, &from.sin_addr, G.Address, sizeof G.Address)) continue;
		unsigned id = (unsigned) strtoul(szId, NULL, 10);
		std::lock_guard<std::mutex> lock(LanMutex);
		auto it = LanGames.find(id);
		/* same game via loopback and via the LAN: show the LAN address */
		if (it != LanGames.end() && ntohl(from.sin_addr.s_addr) >> 24 == 127 && strncmp(it->second.Game.Address, "127.", 4))
			strcpy(G.Address, it->second.Game.Address);
		LanGames[id] = { G, std::chrono::steady_clock::now() };
		}
	CloseSock(s);
	}

}

void PortLanAnnounceStart(const char *szName, const char *szTitle, int iPort, bool fLobby)
	{
	NetInit();
	PortLanAnnounceStop();
		{
		std::lock_guard<std::mutex> l(LanMutex);
		LanId = (unsigned) std::chrono::steady_clock::now().time_since_epoch().count() ^ (unsigned) (uintptr_t) &LanId;
		LanName = szName ? szName : ""; LanTitle = szTitle ? szTitle : "";
		for (std::string *s : { &LanName, &LanTitle }) for (char &c : *s) if (c == '\n' || c == '\r') c = ' ';
		LanPort = iPort; LanLobby = fLobby;
		BuildPayload();
		}
	LanAnnounceStop = false;
	LanAnnounceThread = std::thread(AnnounceLoop);
	}

void PortLanAnnounceSetLobby(bool fLobby)
	{
	std::lock_guard<std::mutex> l(LanMutex);
	LanLobby = fLobby;
	BuildPayload();
	}

void PortLanAnnounceStop()
	{
	if (!LanAnnounceThread.joinable()) return;
	LanAnnounceStop = true;
	LanAnnounceThread.join();
	}

bool PortLanBrowseStart()
	{
	if (LanBrowseThread.joinable()) return true;
	NetInit();
	SOCKET s = socket(AF_INET, SOCK_DGRAM, 0);
	if (s == NoSock) return false;
	int one = 1;
	setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (const char *) &one, sizeof one);
#ifdef SO_REUSEPORT
	setsockopt(s, SOL_SOCKET, SO_REUSEPORT, (const char *) &one, sizeof one);
#endif
	struct sockaddr_in sa; memset(&sa, 0, sizeof sa);
	sa.sin_family = AF_INET; sa.sin_addr.s_addr = htonl(INADDR_ANY); sa.sin_port = htons((unsigned short) PortLanPort);
	if (bind(s, (struct sockaddr *) &sa, sizeof sa) != 0) { CloseSock(s); return false; }
		{ std::lock_guard<std::mutex> l(LanMutex); LanGames.clear(); }
	LanBrowseStop = false;
	LanBrowseThread = std::thread(BrowseLoop, s);
	return true;
	}

void PortLanBrowseStop()
	{
	if (!LanBrowseThread.joinable()) return;
	LanBrowseStop = true;
	LanBrowseThread.join();
	}

int PortLanBrowseGet(PortLanGame *pOut, int iMax)
	{
	std::lock_guard<std::mutex> l(LanMutex);
	auto now = std::chrono::steady_clock::now();
	int n = 0;
	for (auto it = LanGames.begin(); it != LanGames.end();)
		{
		unsigned ms = (unsigned) std::chrono::duration_cast<std::chrono::milliseconds>(now - it->second.Seen).count();
		if (ms > 6000) { it = LanGames.erase(it); continue; }
		if (n < iMax) { pOut[n] = it->second.Game; pOut[n].AgeMs = ms; n++; }
		++it;
		}
	return n;
	}

int PortLocalAddresses(char (*pOut)[64], int iMax)
	{
	NetInit();
	int n = 0;
#ifdef _WIN32
	char szHost[256];
	if (gethostname(szHost, sizeof szHost) != 0) return 0;
	struct addrinfo hints; memset(&hints, 0, sizeof hints);
	hints.ai_family = AF_INET; hints.ai_socktype = SOCK_STREAM;
	struct addrinfo *pRes = NULL;
	if (getaddrinfo(szHost, NULL, &hints, &pRes) != 0) return 0;
	for (struct addrinfo *p = pRes; p && n < iMax; p = p->ai_next)
		{
		struct sockaddr_in *sa = (struct sockaddr_in *) p->ai_addr;
		if (ntohl(sa->sin_addr.s_addr) >> 24 == 127) continue;
		if (inet_ntop(AF_INET, &sa->sin_addr, pOut[n], 64)) n++;
		}
	freeaddrinfo(pRes);
#else
	struct ifaddrs *pList = NULL;
	if (getifaddrs(&pList) != 0) return 0;
	for (struct ifaddrs *p = pList; p && n < iMax; p = p->ifa_next)
		{
		if (!p->ifa_addr || p->ifa_addr->sa_family != AF_INET) continue;
		if (p->ifa_flags & IFF_LOOPBACK) continue;
		if (!(p->ifa_flags & IFF_UP)) continue;
		struct sockaddr_in *sa = (struct sockaddr_in *) p->ifa_addr;
		if (inet_ntop(AF_INET, &sa->sin_addr, pOut[n], 64)) n++;
		}
	freeifaddrs(pList);
#endif
	return n;
	}

namespace {
/* threads must not be joinable when the statics above are destroyed */
struct LanGuard { ~LanGuard() { PortLanAnnounceStop(); PortLanBrowseStop(); } } LanGuardInstance;
}

bool PortHostName(char *szBuf, int iSize)
	{
	NetInit();
	char sz[256];
	if (iSize <= 0 || gethostname(sz, sizeof sz) != 0) { if (iSize > 0) szBuf[0] = 0; return false; }
	sz[sizeof sz - 1] = 0;
	if (char *p = strchr(sz, '.')) *p = 0;
	strncpy(szBuf, sz, iSize - 1); szBuf[iSize - 1] = 0;
	return szBuf[0] != 0;
	}
