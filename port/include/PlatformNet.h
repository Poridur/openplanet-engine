/* OpenPlanet Engine - BSD socket layer replacing Winsock 1.1.
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * Include from .cpp files only (StdHTTP). Engine headers use PortSocket
 * (PlatformSocket.h) which needs no system headers. */
#pragma once
#include <Platform.h>
#include <PlatformSocket.h>

#ifdef _WIN32
/* Windows: the real Winsock headers include <windows.h>, whose names clash with
 * Platform.h. PlatformNet.cpp (which does not include Platform.h) wraps them. */
typedef uintptr_t SOCKET;
#define INVALID_SOCKET (~(SOCKET)0)
#define SOCKET_ERROR (-1)
struct WSADATA { WORD wVersion; };
int PortWSAStartup(unsigned short, void *);
int PortCloseSocket(SOCKET s);
#define WSAStartup(v, d) PortWSAStartup((v), (void *)(d))
#define closesocket PortCloseSocket
inline int WSACleanup() { return 0; }
#define MAKEWORD(a, b) ((WORD)(((BYTE)(a)) | ((WORD)((BYTE)(b))) << 8))
#else
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <unistd.h>
#include <errno.h>
typedef int SOCKET;
#define INVALID_SOCKET (-1)
#define SOCKET_ERROR (-1)
#define closesocket close
struct WSADATA { WORD wVersion; };
/* Ignores SIGPIPE once (send on a closed peer must return an error, not kill us). */
int WSAStartup(WORD, WSADATA *);
inline int WSACleanup() { return 0; }
inline int WSAGetLastError() { return errno; }
#define MAKEWORD(a, b) ((WORD)(((BYTE)(a)) | ((WORD)((BYTE)(b))) << 8))
#endif
/* Interruptible helpers (stop request / 30 s idle timeout): -1 / INVALID_SOCKET on failure */
SOCKET PortConnectTcp(const char *szHost, int iPort);
int PortRecv(SOCKET s, void *pBuf, int iSize);
/* like PortRecv, but waits at most iTimeoutMs: -2 on timeout (try again), -1 on error, 0 on EOF */
int PortRecvWait(SOCKET s, void *pBuf, int iSize, int iTimeoutMs);
int PortSend(SOCKET s, const void *pBuf, int iSize);
/* Dotted-quad address of the local end of a connected socket. */
bool PortLocalAddress(SOCKET s, char *szBuf, int iSize);
