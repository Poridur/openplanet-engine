/* OpenPlanet Engine - HTTPS download, Linux and other Unix systems (libcurl)
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 * See port/include/PlatformHttps.h. libcurl is loaded at run time (dlopen):
 * no build dependency, and without it only the download is unavailable.
 * OPENPLANET_HTTPS_CURL forces this backend (tests on macOS). */
#if (!defined(_WIN32) && !defined(__APPLE__) && !defined(__ANDROID__)) || defined(OPENPLANET_HTTPS_CURL)
#include <PlatformHttps.h>
#include <dlfcn.h>
#include <cstdio>
#include <filesystem>

namespace {
typedef void CURL;
typedef CURL *(*FnInit)();
typedef int (*FnSetopt)(CURL *, int, ...);
typedef int (*FnPerform)(CURL *);
typedef void (*FnCleanup)(CURL *);
typedef int (*FnGetinfo)(CURL *, int, ...);
typedef const char *(*FnStrerror)(int);

/* option numbers from curl.h (stable ABI) */
const int OPT_WRITEDATA = 10001, OPT_URL = 10002, OPT_USERAGENT = 10018, OPT_WRITEFUNCTION = 20011,
          OPT_LOW_SPEED_LIMIT = 19, OPT_LOW_SPEED_TIME = 20, OPT_NOPROGRESS = 43, OPT_FAILONERROR = 45,
          OPT_FOLLOWLOCATION = 52, OPT_XFERINFODATA = 10057, OPT_MAXREDIRS = 68, OPT_CONNECTTIMEOUT = 78,
          OPT_XFERINFOFUNCTION = 20219, INFO_RESPONSE_CODE = 0x200002, E_ABORTED_BY_CALLBACK = 42, E_WRITE_ERROR = 23;

struct Curl
	{
	FnInit Init = nullptr; FnSetopt Setopt = nullptr; FnPerform Perform = nullptr; FnCleanup Cleanup = nullptr;
	FnGetinfo Getinfo = nullptr; FnStrerror Strerror = nullptr;
	bool Load()
		{
		if (Init) return true;
		static const char *Names[] = { "libcurl.so.4", "libcurl-gnutls.so.4", "libcurl-nss.so.4", "libcurl.so", "libcurl.4.dylib" };
		void *h = nullptr;
		for (const char *n : Names) if ((h = dlopen(n, RTLD_NOW | RTLD_LOCAL))) break;
		if (!h) return false;
		Init = (FnInit) dlsym(h, "curl_easy_init"); Setopt = (FnSetopt) dlsym(h, "curl_easy_setopt");
		Perform = (FnPerform) dlsym(h, "curl_easy_perform"); Cleanup = (FnCleanup) dlsym(h, "curl_easy_cleanup");
		Getinfo = (FnGetinfo) dlsym(h, "curl_easy_getinfo"); Strerror = (FnStrerror) dlsym(h, "curl_easy_strerror");
		if (!Init || !Setopt || !Perform || !Cleanup || !Getinfo) { Init = nullptr; return false; }
		return true;
		}
	};

struct Job
	{
	FILE *f = nullptr;
	uint64_t nDone = 0, nMax = 0;
	bool fTooLarge = false, fWriteFailed = false, fCancelled = false;
	const PortDownloadProgress *pProgress = nullptr;
	};

size_t Write(char *p, size_t n, size_t m, void *pUser)
	{
	Job &J = *(Job *) pUser;
	size_t k = n * m;
	if (J.nDone + k > J.nMax) { J.fTooLarge = true; return 0; }
	if (fwrite(p, 1, k, J.f) != k) { J.fWriteFailed = true; return 0; }
	J.nDone += k;
	return k;
	}

int Progress(void *pUser, long long, long long, long long, long long)
	{
	Job &J = *(Job *) pUser;
	if (*J.pProgress && !(*J.pProgress)(J.nDone, J.nMax)) { J.fCancelled = true; return 1; }
	return 0;
	}
}

bool PortHttpsGet(const std::string &sUrl, const std::string &sOutFile, uint64_t nMax,
                  std::string &rError, const PortDownloadProgress &fnProgress)
	{
	static Curl C;
	if (!C.Load()) { rError = "HTTPS needs libcurl (package libcurl4), which was not found"; return false; }
	Job J; J.nMax = nMax; J.pProgress = &fnProgress;
	J.f = fopen(sOutFile.c_str(), "wb");
	if (!J.f) { rError = "could not write " + sOutFile; return false; }
	CURL *c = C.Init();
	if (!c) { fclose(J.f); rError = "curl_easy_init failed"; return false; }
	C.Setopt(c, OPT_URL, sUrl.c_str());
	C.Setopt(c, OPT_USERAGENT, "OpenPlanetEngine");
	C.Setopt(c, OPT_FOLLOWLOCATION, 1L);
	C.Setopt(c, OPT_MAXREDIRS, 5L);
	C.Setopt(c, OPT_FAILONERROR, 1L);
	C.Setopt(c, OPT_CONNECTTIMEOUT, 10L);
	C.Setopt(c, OPT_LOW_SPEED_LIMIT, 1L);
	C.Setopt(c, OPT_LOW_SPEED_TIME, 30L);
	C.Setopt(c, OPT_WRITEFUNCTION, &Write);
	C.Setopt(c, OPT_WRITEDATA, &J);
	C.Setopt(c, OPT_NOPROGRESS, 0L);
	C.Setopt(c, OPT_XFERINFOFUNCTION, &Progress);
	C.Setopt(c, OPT_XFERINFODATA, &J);
	int r = C.Perform(c);
	long iStatus = 0; C.Getinfo(c, INFO_RESPONSE_CODE, &iStatus);
	C.Cleanup(c);
	bool fClosed = fclose(J.f) == 0;
	if (J.fCancelled || r == E_ABORTED_BY_CALLBACK) rError = "cancelled";
	else if (J.fTooLarge) rError = "the file is larger than expected";
	else if (J.fWriteFailed || (r == 0 && !fClosed)) rError = "could not write " + sOutFile;
	else if (r != 0) rError = std::string("download failed: ") + (C.Strerror ? C.Strerror(r) : std::to_string(r)) + (iStatus ? " (HTTP " + std::to_string(iStatus) + ")" : "");
	else if (iStatus != 200) rError = "server answered HTTP " + std::to_string(iStatus);
	else return true;
	(void) E_WRITE_ERROR;
	return false;
	}
#endif
