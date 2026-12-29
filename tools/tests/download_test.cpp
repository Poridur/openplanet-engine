/* OpenPlanet Engine - installer download test (InstallerDownload.h).
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 * SHA-256 test vectors and PortDownloadFile against a small HTTP server on
 * 127.0.0.1 (redirects, errors, size/hash checks, cancel). Optional argument:
 * a downloaded cp465*_free.exe, checked against the pinned size and hash. */
#include <InstallerDownload.h>
#include <PlatformSocket.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>
#include <stdio.h>
#include <string.h>

namespace fs = std::filesystem;
static int g_fail = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); g_fail++; } } while (0)

static const int TestPort = 41731;
static std::string g_payload;

static void Serve(PortSocket *pl, int nConnections)
	{
	PortSocket &l = *pl;
	for (int i = 0; i < nConnections; i++)
		{
		PortSocket *pc = NULL; l.Listen(&pc);
		if (!pc) return;
		std::string req; char ch;
		while (req.find("\r\n\r\n") == std::string::npos && pc->Read(&ch, 1)) req += ch;
		std::string path = req.substr(4, req.find(' ', 4) - 4);
		std::string ans;
		std::string len = std::to_string(g_payload.size());
		if (path == "/file" || path == "/slow")
			ans = "HTTP/1.1 200 OK\r\nContent-Length: " + len + "\r\nContent-Type: application/x-msdownload\r\n\r\n" + g_payload;
		else if (path == "/nolength") ans = "HTTP/1.0 200 OK\r\n\r\n" + g_payload;
		else if (path == "/redir") ans = "HTTP/1.1 302 Found\r\nLocation: /file\r\nContent-Length: 0\r\n\r\n";
		else if (path == "/https") ans = "HTTP/1.1 301 Moved\r\nLocation: https://example.invalid/file\r\n\r\n";
		else if (path == "/short") ans = "HTTP/1.1 200 OK\r\nContent-Length: " + len + "\r\n\r\n" + g_payload.substr(0, 1000);
		else if (path == "/chunked") ans = "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n0\r\n\r\n";
		else ans = "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\n\r\n";
		if (path == "/slow")
			{
			/* header and a part, then wait so the client can cancel */
			pc->Write(ans.data(), ans.size() - g_payload.size() + 5000); pc->Flush();
			std::this_thread::sleep_for(std::chrono::milliseconds(1500));
			}
		else { pc->Write(ans.data(), ans.size()); pc->Flush(); }
		delete pc;
		}
	}

static std::string Url(const char *path) { return "http://127.0.0.1:" + std::to_string(TestPort) + path; }

int main(int argc, char **argv)
	{
	/* FIPS 180-2 vectors */
	CHECK(PortSha256Hex("", 0) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
	CHECK(PortSha256Hex("abc", 3) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
	const char *s448 = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
	CHECK(PortSha256Hex(s448, strlen(s448)) == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
	std::string sMillion(1000000, 'a');
	CHECK(PortSha256Hex(sMillion.data(), sMillion.size()) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");

	for (bool f : { false, true })
		{
		const PortInstallerSource &S = PortOfficialInstaller(f);
		CHECK(strncmp(S.Url, "http://www.clonkx.de/planet/", 28) == 0 && strlen(S.Sha256) == 64 && S.Size > 10000000);
		}

	/* local server */
	for (int i = 0; i < 300000; i++) g_payload += (char) (i * 7 + i / 251);
	std::string sHash = PortSha256Hex(g_payload.data(), g_payload.size());
	fs::path Dir = fs::temp_directory_path() / "openplanet_download_test";
	std::error_code ec; fs::remove_all(Dir, ec);
	std::string sOut = (Dir / "sub" / "inst.exe").u8string();
	auto Leftover = [&]() { return fs::exists(fs::u8path(sOut), ec) || fs::exists(fs::u8path(sOut + ".part"), ec); };

	PortSocket listener; listener.Create(TestPort);
	if (!listener.HasSocket())
		printf("SKIP: cannot bind loopback port (sandbox?)\n");
	else
	{
	std::thread srv(Serve, &listener, 10);
	std::string err; uint64_t nLast = 0;
	auto Prog = [&](uint64_t d, uint64_t) { nLast = d; return true; };

	CHECK(PortDownloadFile(Url("/file"), g_payload.size(), sHash, sOut, err, Prog)); /* 1 */
	CHECK(err.empty() && nLast == g_payload.size());
	CHECK(PortFileSha256(sOut) == sHash && fs::file_size(fs::u8path(sOut)) == g_payload.size());
	CHECK(!fs::exists(fs::u8path(sOut + ".part"), ec));
	/* already there and correct: no connection */
	CHECK(PortDownloadFile(Url("/none"), g_payload.size(), sHash, sOut, err));
	fs::remove(fs::u8path(sOut), ec);

	CHECK(PortDownloadFile(Url("/redir"), g_payload.size(), sHash, sOut, err)); /* 2, 3 */
	fs::remove(fs::u8path(sOut), ec);
	CHECK(PortDownloadFile(Url("/nolength"), g_payload.size(), sHash, sOut, err)); /* 4 */
	fs::remove(fs::u8path(sOut), ec);

	std::string sWrong(64, '0');
	CHECK(!PortDownloadFile(Url("/file"), g_payload.size(), sWrong, sOut, err) && err.find("SHA-256") != std::string::npos); /* 5 */
	CHECK(!Leftover());
	CHECK(!PortDownloadFile(Url("/https"), g_payload.size(), sHash, sOut, err) && err.find("HTTPS") != std::string::npos); /* 6 */
	CHECK(!PortDownloadFile(Url("/missing"), g_payload.size(), sHash, sOut, err) && err.find("404") != std::string::npos); /* 7 */
	CHECK(!PortDownloadFile(Url("/short"), g_payload.size(), sHash, sOut, err) && err.find("broke off") != std::string::npos); /* 8 */
	CHECK(!Leftover());
	int nCalls = 0;
	CHECK(!PortDownloadFile(Url("/slow"), g_payload.size(), sHash, sOut, err, [&](uint64_t d, uint64_t) { return ++nCalls < 3 || d == 0; }) /* 9 */
	      && err == "cancelled");
	CHECK(!Leftover());
	CHECK(!PortDownloadFile(Url("/file"), g_payload.size() + 1, sHash, sOut, err) && err.find("size") != std::string::npos); /* 10 */
	CHECK(!PortDownloadFile("https://www.clonkx.de/", 1, sHash, sOut, err));
	srv.join();
	fs::remove_all(Dir, ec);
	}

	/* --net <dir>: real HTTPS download of the SoundFont (system TLS stack), cancel first */
	if (argc > 2 && !strcmp(argv[1], "--net"))
		{
		const PortInstallerSource &S = PortMusicSoundFont();
		std::string sOut = (fs::u8path(argv[2]) / S.FileName).u8string();
		fs::remove(fs::u8path(sOut), ec);
		std::string err;
		CHECK(!PortDownloadFile(S.Url, S.Size, S.Sha256, sOut, err, [](uint64_t d, uint64_t) { return d < 1000000; }) && err == "cancelled");
		CHECK(!fs::exists(fs::u8path(sOut), ec) && !fs::exists(fs::u8path(sOut + ".part"), ec));
		uint64_t nLast = 0; int nCalls = 0;
		bool ok = PortDownloadFile(S.Url, S.Size, S.Sha256, sOut, err, [&](uint64_t d, uint64_t) { nLast = d; nCalls++; return true; });
		if (!ok) printf("download: %s\n", err.c_str());
		CHECK(ok && nLast == S.Size && nCalls > 2);
		CHECK(PortFileSha256(sOut) == S.Sha256);
		std::string sWrong(64, 'a');
		CHECK(!PortDownloadFile(S.Url, S.Size, sWrong, sOut + "x", err) && err.find("SHA-256") != std::string::npos);
		if (g_fail) printf("download_test --net: %d FAILED\n", g_fail); else printf("download_test --net: passed (%s)\n", sOut.c_str());
		return g_fail ? 1 : 0;
		}
	if (argc > 1)
		{
		const PortInstallerSource &S = PortOfficialInstaller(strstr(argv[1], "us_free") != NULL);
		CHECK(fs::file_size(fs::u8path(argv[1]), ec) == S.Size);
		CHECK(PortFileSha256(argv[1]) == S.Sha256);
		}
	printf(g_fail ? "download_test: %d FAILED\n" : "download_test: all passed\n", g_fail);
	return g_fail ? 1 : 0;
	}
