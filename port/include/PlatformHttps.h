/* OpenPlanet Engine - HTTPS download with the TLS stack of the system
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * The engine has no TLS of its own. For https:// downloads (the SoundFont on
 * GitHub) it uses what every platform brings:
 *   macOS, iOS   NSURLSession          (port/src/HttpsApple.mm)
 *   Windows      WinHTTP               (port/src/HttpsWin.cpp)
 *   Android      HttpURLConnection     (port/src/HttpsAndroid.cpp + OpenPlanetActivity.java)
 *   Linux etc.   libcurl via dlopen    (port/src/HttpsCurl.cpp; no build dependency)
 * Only called by PortDownloadFile (InstallerDownload.h), which checks size and
 * SHA-256 of the result. Redirects are followed. Blocking; run it on a worker thread. */
#pragma once
#include <InstallerDownload.h>

/* Writes the body of sUrl to sOutFile (overwritten). Fails if the server does not
   answer 200 or sends more than nMax bytes. rError: English; "cancelled" when the
   progress callback returned false. */
bool PortHttpsGet(const std::string &sUrl, const std::string &sOutFile, uint64_t nMax,
                  std::string &rError, const PortDownloadProgress &fnProgress);
