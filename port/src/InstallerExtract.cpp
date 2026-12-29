/* OpenPlanet Engine - extractor for the Clonk Planet 4.65 freeware installer
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 * See port/include/InstallerExtract.h and tools/extract_installer.py. */
#include <InstallerExtract.h>
#include "../../standard/zlib/zlib.h"
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <vector>
#include <map>
#include <fstream>
#include <filesystem>
#ifdef __ANDROID__
#include <SDL3/SDL.h> /* content:// URIs of the Android file dialog are opened with SDL_IO */
#endif

namespace fs = std::filesystem;
typedef std::vector<uint8_t> Bytes;

/* ---------------------------------------------------------------- MD5 --- */
namespace {
struct Md5
	{
	uint32_t a = 0x67452301, b = 0xefcdab89, c = 0x98badcfe, d = 0x10325476;
	static uint32_t Rol(uint32_t x, int n) { return (x << n) | (x >> (32 - n)); }
	void Block(const uint8_t *p)
		{
		static const uint32_t K[64] = {
			0xd76aa478,0xe8c7b756,0x242070db,0xc1bdceee,0xf57c0faf,0x4787c62a,0xa8304613,0xfd469501,
			0x698098d8,0x8b44f7af,0xffff5bb1,0x895cd7be,0x6b901122,0xfd987193,0xa679438e,0x49b40821,
			0xf61e2562,0xc040b340,0x265e5a51,0xe9b6c7aa,0xd62f105d,0x02441453,0xd8a1e681,0xe7d3fbc8,
			0x21e1cde6,0xc33707d6,0xf4d50d87,0x455a14ed,0xa9e3e905,0xfcefa3f8,0x676f02d9,0x8d2a4c8a,
			0xfffa3942,0x8771f681,0x6d9d6122,0xfde5380c,0xa4beea44,0x4bdecfa9,0xf6bb4b60,0xbebfbc70,
			0x289b7ec6,0xeaa127fa,0xd4ef3085,0x04881d05,0xd9d4d039,0xe6db99e5,0x1fa27cf8,0xc4ac5665,
			0xf4292244,0x432aff97,0xab9423a7,0xfc93a039,0x655b59c3,0x8f0ccc92,0xffeff47d,0x85845dd1,
			0x6fa87e4f,0xfe2ce6e0,0xa3014314,0x4e0811a1,0xf7537e82,0xbd3af235,0x2ad7d2bb,0xeb86d391 };
		static const int R[64] = { 7,12,17,22,7,12,17,22,7,12,17,22,7,12,17,22, 5,9,14,20,5,9,14,20,5,9,14,20,5,9,14,20,
			4,11,16,23,4,11,16,23,4,11,16,23,4,11,16,23, 6,10,15,21,6,10,15,21,6,10,15,21,6,10,15,21 };
		uint32_t m[16];
		for (int i = 0; i < 16; i++) m[i] = p[i*4] | p[i*4+1] << 8 | p[i*4+2] << 16 | (uint32_t) p[i*4+3] << 24;
		uint32_t A = a, B = b, C = c, D = d;
		for (int i = 0; i < 64; i++)
			{
			uint32_t f; int g;
			if (i < 16) { f = (B & C) | (~B & D); g = i; }
			else if (i < 32) { f = (D & B) | (~D & C); g = (5 * i + 1) & 15; }
			else if (i < 48) { f = B ^ C ^ D; g = (3 * i + 5) & 15; }
			else { f = C ^ (B | ~D); g = (7 * i) & 15; }
			uint32_t t = D; D = C; C = B;
			B = B + Rol(A + f + K[i] + m[g], R[i]);
			A = t;
			}
		a += A; b += B; c += C; d += D;
		}
	void Digest(const uint8_t *p, size_t n, uint8_t out[16])
		{
		size_t i = 0;
		for (; i + 64 <= n; i += 64) Block(p + i);
		uint8_t t[128] = {0};
		size_t r = n - i;
		memcpy(t, p + i, r);
		t[r] = 0x80;
		size_t tl = r < 56 ? 64 : 128;
		uint64_t bits = (uint64_t) n * 8;
		for (int k = 0; k < 8; k++) t[tl - 8 + k] = (uint8_t) (bits >> (8 * k));
		Block(t); if (tl == 128) Block(t + 64);
		uint32_t v[4] = { a, b, c, d };
		for (int k = 0; k < 16; k++) out[k] = (uint8_t) (v[k / 4] >> (8 * (k % 4)));
		}
	};

uint32_t U32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t) p[3] << 24; }

/* zlib stream -> bytes; trailing data after the stream end is ignored */
bool Inflate(const uint8_t *p, size_t n, Bytes &rOut, size_t iHint)
	{
	z_stream z; memset(&z, 0, sizeof z);
	if (inflateInit(&z) != Z_OK) return false;
	rOut.assign(iHint ? iHint + 16 : n * 4 + 1024, 0);
	z.next_in = (Bytef *) p; z.avail_in = (uInt) n;
	size_t iOut = 0;
	int rc;
	for (;;)
		{
		if (iOut == rOut.size()) rOut.resize(rOut.size() * 2);
		z.next_out = rOut.data() + iOut; z.avail_out = (uInt) (rOut.size() - iOut);
		rc = inflate(&z, Z_NO_FLUSH);
		iOut = rOut.size() - z.avail_out;
		if (rc == Z_STREAM_END) break;
		if (rc != Z_OK && rc != Z_BUF_ERROR) break;
		if (rc == Z_BUF_ERROR && z.avail_in == 0 && z.avail_out != 0) break;
		}
	inflateEnd(&z);
	rOut.resize(iOut);
	return rc == Z_STREAM_END;
	}

std::string CName(const uint8_t *p, size_t n)
	{
	size_t l = 0;
	while (l < n && p[l]) l++;
	return std::string((const char *) p, l);
	}

/* a path element from the archive: no separators, no "..", no drive letters */
bool SafeName(const std::string &s)
	{
	return !s.empty() && s != "." && s != ".." && s.find_first_of("/\\:") == std::string::npos;
	}

bool EndsWithNoCase(const std::string &s, const char *sz)
	{
	size_t n = strlen(sz);
	if (s.size() < n) return false;
	for (size_t i = 0; i < n; i++)
		if (tolower((unsigned char) s[s.size() - n + i]) != tolower((unsigned char) sz[i])) return false;
	return true;
	}
}

bool PortExtractInstaller(const std::string &sInstaller, const std::string &sOutDir,
                          PortInstallResult &R, bool fKeepPlayers, const PortInstallProgress &fnProgress)
	{
	R = PortInstallResult();
	auto Fail = [&](const char *s) { R.Error = s; return false; };
	Bytes data;
		{
#ifdef __ANDROID__
		if (sInstaller.compare(0, 10, "content://") == 0)
			{
			size_t n = 0;
			void *p = SDL_LoadFile(sInstaller.c_str(), &n);
			if (!p) return Fail("cannot open installer");
			data.assign((uint8_t *) p, (uint8_t *) p + n);
			SDL_free(p);
			}
		else
#endif
			{
			std::ifstream f(fs::u8path(sInstaller), std::ios::binary);
			if (!f) return Fail("cannot open installer");
			data.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
			}
		}
	/* stage 1: zlib stream behind the "SETUP.EXE" descriptor of the stub */
	static const char Mark[] = "SETUP.EXE";
	size_t iMark = std::string::npos;
	for (size_t i = 0x8000; i + sizeof Mark <= data.size(); i++)
		if (memcmp(&data[i], Mark, sizeof Mark) == 0) { iMark = i; break; } /* includes the 0 byte */
	if (iMark == std::string::npos) return Fail("not a Clonk Planet installer (stage 1 marker missing)");
	size_t iZ = std::string::npos;
	for (size_t i = iMark; i + 1 < data.size(); i++)
		if (data[i] == 0x78 && data[i + 1] == 0x9c) { iZ = i; break; }
	if (iZ == std::string::npos) return Fail("not a Clonk Planet installer (no data stream)");
	Bytes blob;
	if (!Inflate(&data[iZ], data.size() - iZ, blob, 0)) return Fail("installer data is damaged (stage 1)");
	data.clear(); data.shrink_to_fit();
	/* container: [name:260][size:u32][pad:u32][data]... */
	std::map<std::string, std::pair<size_t, size_t>> Parts;
	for (size_t o = 0; o + 268 <= blob.size();)
		{
		std::string n = CName(&blob[o], 260);
		if (n.empty()) break;
		size_t sz = U32(&blob[o + 260]);
		if (o + 268 + sz > blob.size()) sz = blob.size() - o - 268;
		Parts[n] = { o + 268, sz };
		o += 268 + sz;
		}
	auto it = Parts.find("SETUP.DA_");
	if (it == Parts.end() || it->second.second < 8) return Fail("installer has no SETUP.DA_");
	Bytes raw;
	size_t iRawSize = U32(&blob[it->second.first + 4]);
	if (!Inflate(&blob[it->second.first + 8], it->second.second - 8, raw, iRawSize) || raw.size() != iRawSize)
		return Fail("installer data is damaged (SETUP.DA_)");
	blob.clear(); blob.shrink_to_fit();
	/* group table */
	struct Group { std::string Name; size_t Start; };
	std::vector<Group> Groups;
	for (size_t o = 0x72; o + 0x30 <= raw.size() && raw[o]; o += 0x30)
		Groups.push_back({ CName(&raw[o], 32), U32(&raw[o + 0x28]) });
	if (Groups.empty()) return Fail("installer has no file groups");
	std::error_code ec;
	fs::path Out = fs::u8path(sOutDir);
	fs::create_directories(Out, ec);
	if (ec) return Fail("cannot create the target folder");
	double fTotal = (double) raw.size();
	std::vector<std::string> Cwd;
	size_t o = Groups[0].Start;
	while (o + 320 <= raw.size() && raw[o])
		{
		std::string name = CName(&raw[o], 260);
		std::string group;
		for (const Group &g : Groups) if (g.Start <= o) group = g.Name;
		uint32_t attr = U32(&raw[o + 260]);
		if (group != "NORMAL") break; /* SYSTEM only holds the uninstaller */
		if (name == "..") { if (!Cwd.empty()) Cwd.pop_back(); o += 320; continue; }
		if (!SafeName(name)) return Fail("installer contains an unsafe file name");
		fs::path Dir = Out;
		for (const std::string &c : Cwd) Dir /= fs::u8path(c);
		if (attr & 0x10)
			{
			Cwd.push_back(name);
			fs::create_directories(Dir / fs::u8path(name), ec);
			o += 320; continue;
			}
		size_t size = U32(&raw[o + 288]), packed = U32(&raw[o + 300]);
		if (o + 320 + packed > raw.size()) return Fail("installer data is truncated");
		const uint8_t *pPay = &raw[o + 320];
		Bytes Payload;
		const uint8_t *pData = pPay; size_t nData = packed;
		if (packed != size)
			{
			if (!Inflate(pPay, packed, Payload, size) ) return Fail("a file in the installer is damaged");
			pData = Payload.data(); nData = Payload.size();
			}
		uint8_t md5[16];
		Md5().Digest(pData, nData, md5);
		if (memcmp(md5, &raw[o + 304], 16) != 0) R.BadMd5++;
		fs::path Dest = Dir / fs::u8path(name);
		if (fnProgress && !fnProgress((double) o, fTotal, name)) return Fail("cancelled");
		if (fKeepPlayers && EndsWithNoCase(name, ".c4p") && fs::exists(Dest, ec)) R.Skipped++;
		else
			{
			fs::create_directories(Dir, ec);
			std::ofstream f(Dest, std::ios::binary | std::ios::trunc);
			if (f) f.write((const char *) pData, (std::streamsize) nData);
			if (!f) return Fail("cannot write a file (is the target folder writable?)");
			R.Files++;
			}
		o += 320 + packed;
		}
	if (fnProgress) fnProgress(fTotal, fTotal, "");
	if (R.Files + R.Skipped == 0) return Fail("the installer contains no files");
	if (R.BadMd5) { R.Error = "some files failed the checksum test"; return false; }
	return true;
	}
