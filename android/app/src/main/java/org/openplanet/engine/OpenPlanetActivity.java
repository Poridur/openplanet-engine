// Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
package org.openplanet.engine;

import org.libsdl.app.SDLActivity;

import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;

/** SDL3 activity: loads libSDL3.so and libmain.so (the engine) and calls its SDL_main. */
public class OpenPlanetActivity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] { "SDL3", "main" };
    }

    /** Progress of httpsDownload (port/src/HttpsAndroid.cpp); false cancels. */
    private static native boolean nativeDownloadProgress(long done, long total);

    /**
     * HTTPS download for the engine (port/include/PlatformHttps.h), called from a native worker
     * thread. Writes the body of url to path. Returns null on success, else an error (English).
     */
    public static String httpsDownload(String url, String path, long max) {
        HttpURLConnection con = null;
        try {
            con = (HttpURLConnection) new URL(url).openConnection();
            con.setConnectTimeout(10000);
            con.setReadTimeout(30000);
            con.setInstanceFollowRedirects(true);
            con.setRequestProperty("User-Agent", "OpenPlanetEngine");
            int status = con.getResponseCode();
            if (status != 200) return "server answered HTTP " + status;
            long done = 0;
            try (InputStream in = con.getInputStream(); OutputStream out = new FileOutputStream(path)) {
                byte[] buf = new byte[65536];
                for (;;) {
                    if (!nativeDownloadProgress(done, max)) return "cancelled";
                    int n = in.read(buf);
                    if (n < 0) break;
                    done += n;
                    if (done > max) return "the file is larger than expected";
                    out.write(buf, 0, n);
                }
            }
            return null;
        } catch (Exception e) {
            return "download failed: " + e;
        } finally {
            if (con != null) con.disconnect();
        }
    }
}
