/* OpenPlanet Engine - download of the Clonk Planet 4.65 freeware installer
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 * See port/include/InstallerDownload.h. */
#include <InstallerDownload.h>
#include <PlatformHttps.h>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <filesystem>
#include <chrono>
#include <vector>
#include <PlatformNet.h> /* after the C++ headers: Platform.h maps fopen and friends */

namespace fs = std::filesystem;

const PortInstallerSource &PortOfficialInstaller(bool fEnglish)
	{
	static const PortInstallerSource De = { "http://www.clonkx.de/planet/cp465_free.exe", "cp465_free.exe", 11341277,
		"4f54a76f517075c516ce74c97c320858c542ab50fe38ac755d07bffcb6b3df30" };
	static const PortInstallerSource Us = { "http://www.clonkx.de/planet/cp465us_free.exe", "cp465us_free.exe", 11312552,
		"0e438cd214b80739472f7071b29091143e8ff75c65609a290718a4b877f9e8b2" };
	return fEnglish ? Us : De;
	}

const PortInstallerSource &PortMusicSoundFont()
	{
	static const PortInstallerSource Sf = {
		"https://raw.githubusercontent.com/mrbumpy409/GeneralUser-GS/97049183643d5fc5a9322a69c5b09efb667c6c3a/GeneralUser-GS.sf2",
		"GeneralUser-GS.sf2", 32319396, "9575028c7a1f589f5770fccc8cff2734566af40cd26ed836944e9a5152688cfe" };
	return Sf;
	}

/* ------------------------------------------------------------- SHA-256 --- */

namespace {
struct Sha256
	{
	uint32_t H[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
	uint8_t Buf[64]; size_t nBuf = 0; uint64_t nTotal = 0;
	static uint32_t Rot(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }
	void Block(const uint8_t *p)
		{
		static const uint32_t K[64] = {
			0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,
			0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
			0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,
			0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
			0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,
			0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2 };
		uint32_t w[64];
		for (int i = 0; i < 16; i++) w[i] = (uint32_t) p[4 * i] << 24 | (uint32_t) p[4 * i + 1] << 16 | (uint32_t) p[4 * i + 2] << 8 | p[4 * i + 3];
		for (int i = 16; i < 64; i++)
			{
			uint32_t s0 = Rot(w[i - 15], 7) ^ Rot(w[i - 15], 18) ^ (w[i - 15] >> 3);
			uint32_t s1 = Rot(w[i - 2], 17) ^ Rot(w[i - 2], 19) ^ (w[i - 2] >> 10);
			w[i] = w[i - 16] + s0 + w[i - 7] + s1;
			}
		uint32_t a = H[0], b = H[1], c = H[2], d = H[3], e = H[4], f = H[5], g = H[6], h = H[7];
		for (int i = 0; i < 64; i++)
			{
			uint32_t t1 = h + (Rot(e, 6) ^ Rot(e, 11) ^ Rot(e, 25)) + ((e & f) ^ (~e & g)) + K[i] + w[i];
			uint32_t t2 = (Rot(a, 2) ^ Rot(a, 13) ^ Rot(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
			h = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
			}
		H[0] += a; H[1] += b; H[2] += c; H[3] += d; H[4] += e; H[5] += f; H[6] += g; H[7] += h;
		}
	void Add(const void *pData, size_t n)
		{
		const uint8_t *p = (const uint8_t *) pData;
		nTotal += n;
		while (n)
			{
			size_t k = 64 - nBuf; if (k > n) k = n;
			memcpy(Buf + nBuf, p, k); nBuf += k; p += k; n -= k;
			if (nBuf == 64) { Block(Buf); nBuf = 0; }
			}
		}
	std::string Hex()
		{
		uint64_t nBits = nTotal * 8;
		uint8_t pad = 0x80; Add(&pad, 1);
		uint8_t zero = 0; while (nBuf != 56) Add(&zero, 1);
		uint8_t len[8]; for (int i = 0; i < 8; i++) len[i] = (uint8_t) (nBits >> (56 - 8 * i));
		Add(len, 8);
		static const char *Dig = "0123456789abcdef";
		std::string s;
		for (uint32_t v : H) for (int i = 28; i >= 0; i -= 4) s += Dig[(v >> i) & 15];
		return s;
		}
	};
}

std::string PortSha256Hex(const void *pData, size_t nSize)
	{
	Sha256 h; h.Add(pData, nSize); return h.Hex();
	}

std::string PortFileSha256(const std::string &sFile)
	{
	std::ifstream f(fs::u8path(sFile), std::ios::binary);
	if (!f) return "";
	Sha256 h; std::vector<char> b(1 << 16);
	while (f) { f.read(b.data(), b.size()); if (f.gcount() > 0) h.Add(b.data(), (size_t) f.gcount()); }
	if (f.bad()) return "";
	return h.Hex();
	}

/* ---------------------------------------------------------------- HTTP --- */

namespace {
struct Url { std::string Host, Path; int Port = 80; };

bool ParseUrl(const std::string &s, Url &u)
	{
	const char *pre = "http://";
	if (s.compare(0, 7, pre) != 0) return false;
	std::string rest = s.substr(7);
	size_t sl = rest.find('/');
	std::string hp = rest.substr(0, sl);
	u.Path = sl == std::string::npos ? "/" : rest.substr(sl);
	size_t c = hp.find(':');
	u.Host = hp.substr(0, c);
	if (c != std::string::npos) { u.Port = atoi(hp.c_str() + c + 1); if (u.Port <= 0 || u.Port > 65535) return false; }
	return !u.Host.empty();
	}

std::string Lower(std::string s) { for (char &c : s) if (c >= 'A' && c <= 'Z') c += 32; return s; }
std::string Trim(const std::string &s)
	{
	size_t a = s.find_first_not_of(" \t"), b = s.find_last_not_of(" \t\r");
	return a == std::string::npos ? "" : s.substr(a, b - a + 1);
	}

struct Sock
	{
	SOCKET s = INVALID_SOCKET;
	~Sock() { if (s != INVALID_SOCKET) closesocket(s); }
	};

const int IdleLimitMs = 30000, SliceMs = 250;

/* receives into p; 0 = EOF, -1 = error/idle limit, -3 = cancelled */
int Recv(SOCKET s, void *p, int n, const PortDownloadProgress &fn, uint64_t nDone, uint64_t nTotal)
	{
	auto tStart = std::chrono::steady_clock::now();
	for (;;)
		{
		if (fn && !fn(nDone, nTotal)) return -3;
		int r = PortRecvWait(s, p, n, SliceMs);
		if (r != -2) return r < 0 ? -1 : r;
		if (std::chrono::steady_clock::now() - tStart > std::chrono::milliseconds(IdleLimitMs)) return -1;
		}
	}
}

bool PortDownloadFile(const std::string &sUrl, uint64_t nSize, const std::string &sSha256,
                      const std::string &sOutFile, std::string &rError, const PortDownloadProgress &fnProgress)
	{
	rError.clear();
	std::error_code ec;
	fs::path Out = fs::u8path(sOutFile), Part = fs::u8path(sOutFile + ".part");
	if (fs::exists(Out, ec))
		{
		if (fs::file_size(Out, ec) == nSize && PortFileSha256(sOutFile) == sSha256) return true;
		fs::remove(Out, ec);
		}
	if (Out.has_parent_path()) fs::create_directories(Out.parent_path(), ec);

	if (sUrl.compare(0, 8, "https://") == 0)
		{
		bool fOk = PortHttpsGet(sUrl, Part.u8string(), nSize, rError, fnProgress);
		if (fOk && (fs::file_size(Part, ec) != nSize || ec)) { rError = "unexpected file size"; fOk = false; }
		if (fOk && PortFileSha256(Part.u8string()) != sSha256) { rError = "the downloaded file does not match the expected one (SHA-256)"; fOk = false; }
		if (fOk) { fs::rename(Part, Out, ec); if (ec) { rError = "could not rename " + Part.u8string() + ": " + ec.message(); fOk = false; } }
		if (fOk && fnProgress) fnProgress(nSize, nSize);
		if (!fOk) fs::remove(Part, ec);
		return fOk;
		}

	std::string sCur = sUrl;
	for (int iHop = 0; iHop < 6; iHop++)
		{
		Url u;
		if (!ParseUrl(sCur, u)) { rError = "unsupported address: " + sCur; return false; }
		Sock c; c.s = PortConnectTcp(u.Host.c_str(), u.Port);
		if (c.s == INVALID_SOCKET) { rError = "could not connect to " + u.Host; return false; }
		std::string sReq = "GET " + u.Path + " HTTP/1.1\r\nHost: " + u.Host + (u.Port != 80 ? ":" + std::to_string(u.Port) : "")
		                 + "\r\nUser-Agent: OpenPlanetEngine\r\nAccept: */*\r\nConnection: close\r\n\r\n";
		if (PortSend(c.s, sReq.data(), (int) sReq.size()) != (int) sReq.size()) { rError = "could not send the request"; return false; }

		/* header */
		std::string sHead; char b[1 << 16]; std::string sRest;
		for (;;)
			{
			int r = Recv(c.s, b, sizeof b, fnProgress, 0, nSize);
			if (r == -3) { rError = "cancelled"; return false; }
			if (r <= 0) { rError = "no answer from " + u.Host; return false; }
			sHead.append(b, r);
			size_t e = sHead.find("\r\n\r\n");
			if (e != std::string::npos) { sRest = sHead.substr(e + 4); sHead.resize(e + 2); break; }
			if (sHead.size() > 32768) { rError = "invalid answer from " + u.Host; return false; }
			}
		int iStatus = 0;
		if (sscanf(sHead.c_str(), "HTTP/%*d.%*d %d", &iStatus) != 1) { rError = "invalid answer from " + u.Host; return false; }
		std::string sLocation, sEncoding; long long nLength = -1;
		for (size_t p = sHead.find("\r\n") + 2; p < sHead.size(); )
			{
			size_t e = sHead.find("\r\n", p);
			std::string l = sHead.substr(p, e - p); p = e + 2;
			size_t c2 = l.find(':'); if (c2 == std::string::npos) continue;
			std::string k = Lower(Trim(l.substr(0, c2))), v = Trim(l.substr(c2 + 1));
			if (k == "location") sLocation = v;
			else if (k == "transfer-encoding") sEncoding = Lower(v);
			else if (k == "content-length") nLength = atoll(v.c_str());
			}
		if (iStatus == 301 || iStatus == 302 || iStatus == 303 || iStatus == 307 || iStatus == 308)
			{
			if (sLocation.empty()) { rError = "redirect without target"; return false; }
			if (sLocation[0] == '/') sLocation = "http://" + u.Host + (u.Port != 80 ? ":" + std::to_string(u.Port) : "") + sLocation;
			if (Lower(sLocation).compare(0, 8, "https://") == 0) { rError = "the server redirects to HTTPS, which is not supported: " + sLocation; return false; }
			sCur = sLocation;
			continue;
			}
		if (iStatus != 200) { rError = "server answered HTTP " + std::to_string(iStatus) + " for " + sCur; return false; }
		if (!sEncoding.empty() && sEncoding != "identity") { rError = "unsupported transfer encoding: " + sEncoding; return false; }
		if (nLength >= 0 && (uint64_t) nLength != nSize)
			{ rError = "unexpected file size " + std::to_string(nLength) + " (expected " + std::to_string(nSize) + ")"; return false; }

		/* body */
		bool fOk = false;
			{
			std::ofstream f(Part, std::ios::binary | std::ios::trunc);
			if (!f) { rError = "could not write " + Part.u8string(); return false; }
			Sha256 h; uint64_t nDone = 0;
			auto Put = [&](const char *p, size_t n) {
				if (nDone + n > nSize) return false;
				h.Add(p, n); f.write(p, (std::streamsize) n); nDone += n; return (bool) f; };
			bool fPut = Put(sRest.data(), sRest.size());
			while (fPut && nDone < nSize)
				{
				int r = Recv(c.s, b, sizeof b, fnProgress, nDone, nSize);
				if (r == -3) { rError = "cancelled"; break; }
				if (r <= 0) { rError = "the connection broke off after " + std::to_string(nDone) + " bytes"; break; }
				fPut = Put(b, (size_t) r);
				}
			if (rError.empty())
				{
				if (!fPut || nDone != nSize) rError = f ? "unexpected file size" : "could not write " + Part.u8string();
				else if (h.Hex() != sSha256) rError = "the downloaded file does not match the official installer (SHA-256)";
				else { f.close(); fOk = (bool) f; if (!fOk) rError = "could not write " + Part.u8string(); }
				}
			if (fOk && fnProgress) fnProgress(nDone, nSize);
			}
		if (fOk)
			{
			fs::rename(Part, Out, ec);
			if (ec) { rError = "could not rename " + Part.u8string() + ": " + ec.message(); fOk = false; }
			}
		if (!fOk) fs::remove(Part, ec);
		return fOk;
		}
	rError = "too many redirects";
	return false;
	}
