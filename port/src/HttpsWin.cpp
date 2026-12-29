/* OpenPlanet Engine - HTTPS download, Windows (WinHTTP)
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 * See port/include/PlatformHttps.h. Links winhttp. */
#ifdef _WIN32
#include <PlatformHttps.h>
#include <filesystem>
#include <fstream>
#include <vector>
#include <windows.h>
#include <winhttp.h>

namespace {
struct Handle
	{
	HINTERNET h = NULL;
	~Handle() { if (h) WinHttpCloseHandle(h); }
	};
std::wstring Wide(const std::string &s)
	{
	int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, NULL, 0);
	std::wstring w(n > 0 ? n : 1, L'\0');
	if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], n);
	w.resize(wcslen(w.c_str()));
	return w;
	}
std::string LastError(const char *szWhat) { return std::string(szWhat) + " failed (error " + std::to_string((unsigned long) GetLastError()) + ")"; }
}

bool PortHttpsGet(const std::string &sUrl, const std::string &sOutFile, uint64_t nMax,
                  std::string &rError, const PortDownloadProgress &fnProgress)
	{
	std::wstring wUrl = Wide(sUrl);
	URL_COMPONENTS uc; ZeroMemory(&uc, sizeof uc); uc.dwStructSize = sizeof uc;
	wchar_t szHost[256], szPath[2048];
	uc.lpszHostName = szHost; uc.dwHostNameLength = 256;
	uc.lpszUrlPath = szPath; uc.dwUrlPathLength = 2048;
	if (!WinHttpCrackUrl(wUrl.c_str(), 0, 0, &uc) || uc.nScheme != INTERNET_SCHEME_HTTPS) { rError = "invalid address: " + sUrl; return false; }
	Handle hSession, hConnect, hRequest;
	hSession.h = WinHttpOpen(L"OpenPlanetEngine", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
	if (!hSession.h) /* before Windows 8.1 */
		hSession.h = WinHttpOpen(L"OpenPlanetEngine", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
	if (!hSession.h) { rError = LastError("WinHttpOpen"); return false; }
	WinHttpSetTimeouts(hSession.h, 10000, 10000, 30000, 30000);
	hConnect.h = WinHttpConnect(hSession.h, szHost, uc.nPort, 0);
	if (!hConnect.h) { rError = LastError("WinHttpConnect"); return false; }
	hRequest.h = WinHttpOpenRequest(hConnect.h, L"GET", szPath, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
	if (!hRequest.h) { rError = LastError("WinHttpOpenRequest"); return false; }
	if (!WinHttpSendRequest(hRequest.h, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0)
	    || !WinHttpReceiveResponse(hRequest.h, NULL))
		{ rError = LastError("the connection to the server"); return false; }
	DWORD dwStatus = 0, dwLen = sizeof dwStatus;
	WinHttpQueryHeaders(hRequest.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &dwStatus, &dwLen, WINHTTP_NO_HEADER_INDEX);
	if (dwStatus != 200) { rError = "server answered HTTP " + std::to_string((unsigned long) dwStatus); return false; }

	std::ofstream f(std::filesystem::u8path(sOutFile), std::ios::binary | std::ios::trunc);
	if (!f) { rError = "could not write " + sOutFile; return false; }
	std::vector<char> Buf(1 << 16);
	uint64_t nDone = 0;
	for (;;)
		{
		if (fnProgress && !fnProgress(nDone, nMax)) { rError = "cancelled"; return false; }
		DWORD dwRead = 0;
		if (!WinHttpReadData(hRequest.h, Buf.data(), (DWORD) Buf.size(), &dwRead)) { rError = LastError("reading from the server"); return false; }
		if (!dwRead) break;
		nDone += dwRead;
		if (nDone > nMax) { rError = "the file is larger than expected"; return false; }
		f.write(Buf.data(), dwRead);
		if (!f) { rError = "could not write " + sOutFile; return false; }
		}
	f.close();
	if (!f) { rError = "could not write " + sOutFile; return false; }
	return true;
	}
#endif
