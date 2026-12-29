/* OpenPlanet Engine - network/thread loopback test.
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 * Exercises PortSocket (TCP stream), the C4 wire header codec and the
 * cooperative thread termination. Build: see tools/tests/CMakeLists note in docs/NETWORK.md. */
#include <Platform.h>
#include <PlatformThread.h>
#include <PlatformSocket.h>
#include <atomic>
#include <chrono>
#include <thread>
#include <string>
#include <vector>
#include <stdio.h>

static int g_fail = 0;
static void Sleep_(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
static long Now_() { return (long) std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); g_fail++; } } while (0)

static const int TestPort = 41711;
static std::atomic<int> g_ready{0};

// Wire packet identical to C4Stream::PutPacket / GetPacket
static bool PutPkt(PortSocket &s, int type, int number, const void *data, int size)
	{
	unsigned char h[17]; memcpy(h, "C4PK", 5);
	PortPutLE32(h + 5, type); PortPutLE32(h + 9, size); PortPutLE32(h + 13, number);
	return s.Write(h, 17) && (size == 0 || s.Write(data, size)) && s.Flush();
	}
static bool GetPkt(PortSocket &s, int &type, int &number, std::vector<unsigned char> &d)
	{
	unsigned char h[17];
	if (!s.Read(h, 17) || memcmp(h, "C4PK", 5)) return false;
	type = PortGetLE32(h + 5); int size = PortGetLE32(h + 9); number = PortGetLE32(h + 13);
	d.resize(size); return size == 0 || s.Read(d.data(), size);
	}

static DWORD ServerThread(LPVOID)
	{
	PortSocket listener; listener.Create(TestPort);
	if (!listener.HasSocket()) { printf("server: bind failed (err %d)\n", listener.GetLastError()); g_ready = -1; return 1; }
	g_ready = 1;
	PortSocket *pc = NULL; listener.Listen(&pc);
	if (!pc) return 2;
	// echo: 3 packets, large one included, then goodbye
	for (;;)
		{
		int type, num; std::vector<unsigned char> d;
		if (!GetPkt(*pc, type, num, d)) break;
		if (type == 3) break;
		if (!PutPkt(*pc, type, num, d.data(), (int) d.size())) break;
		}
	delete pc;
	return 0;
	}

static DWORD BlockedAcceptThread(LPVOID)
	{
	PortSocket l; l.Create(TestPort + 1);
	PortSocket *pc = NULL; l.Listen(&pc); // blocks until stop request
	delete pc;
	return 77;
	}

int main()
	{
	// 1. loopback packets
	DWORD tid; HANDLE hSrv = CreateThread(NULL, 0, ServerThread, NULL, 0, &tid);
	CHECK(hSrv != NULL);
	for (int i = 0; i < 200 && !g_ready; i++) Sleep_(10);
	if (g_ready != 1) { printf("SKIP: cannot bind loopback port (sandbox?)\n"); return 2; }
	PortSocket c; c.Open("127.0.0.1", TestPort, PortSocket::Client);
	CHECK(c.Good());
	std::vector<unsigned char> big(300000); for (size_t i = 0; i < big.size(); i++) big[i] = (unsigned char) (i * 31);
	const char *msg = "Hallo Clonk";
	CHECK(PutPkt(c, 2, 0, msg, (int) strlen(msg) + 1));
	CHECK(PutPkt(c, 5, 1, big.data(), (int) big.size()));
	CHECK(PutPkt(c, 9, 2, NULL, 0));
	int type, num; std::vector<unsigned char> d;
	CHECK(GetPkt(c, type, num, d) && type == 2 && num == 0 && !strcmp((char*) d.data(), msg));
	CHECK(GetPkt(c, type, num, d) && type == 5 && num == 1 && d == big);
	CHECK(GetPkt(c, type, num, d) && type == 9 && num == 2 && d.empty());
	char addr[64]; CHECK(c.GetPeerAddress(addr, sizeof addr) && !strcmp(addr, "127.0.0.1"));
	CHECK(c.GetPeerPort() == TestPort);
	CHECK(PutPkt(c, 3, 3, NULL, 0));
	CHECK(WaitForSingleObject(hSrv, 5000) == WAIT_OBJECT_0);
	DWORD ex = 0; GetExitCodeThread(hSrv, &ex); CHECK(ex == 0);
	CloseHandle(hSrv);
	// peer closed: read must fail, stream no longer good
	CHECK(!c.Read(&ex, 1)); CHECK(!c.Good());

	// 2. connection refused
	PortSocket bad; bad.Open("127.0.0.1", TestPort + 5, PortSocket::Client);
	CHECK(!bad.IsOpen());

	// 3. cooperative termination of a thread blocked in accept
	HANDLE hBlk = CreateThread(NULL, 0, BlockedAcceptThread, NULL, 0, &tid);
	Sleep_(300);
	long t0 = Now_();
	CHECK(TerminateThread(hBlk, 999));
	CHECK(Now_() - t0 < 1000);
	CloseHandle(hBlk);

	// 4. header codec endianness
	unsigned char b[4]; PortPutLE32(b, 0x01020304); CHECK(b[0] == 4 && b[3] == 1 && PortGetLE32(b) == 0x01020304);

	printf(g_fail ? "net_test: %d FAILED\n" : "net_test: OK\n", g_fail);
	return g_fail ? 1 : 0;
	}
