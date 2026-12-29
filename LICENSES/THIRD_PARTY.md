# Third-party components

| Component | Version | License | Files | Source | Notes |
|---|---|---|---|---|---|
| zlib | 1.4 (2026-11-04) | zlib License | `standard/zlib/` (LICENSE inside) | https://zlib.net (zlib-1.4.tar.gz, SHA256 02dd1597…ad584) | Built and linked. Only the files needed. Three marked changes (`port:` in inflate.c, gzread.c, deflate.c): gzip files are written with the C4Group magic `1e 8c` and read with old and new magic. Replaces the zlib 1.0.4 of cp465src.zip. |
| skstream | 1995/96 | custom (John C. Wang): source distribution only in its entirety; binaries need an acknowledgement | `standard/unibase/skstream.*` | part of cp465src.zip | Kept unmodified for reference, **not built** (replaced by `port/src/PlatformNet.cpp`). |
| SDL3 | 3.x | zlib License | linked, not in repo | https://libsdl.org | |
| TinySoundFont (tsf.h), TinyMidiLoader (tml.h) | master 2023 | MIT, (c) Bernhard Schelling | `port/third_party/tinysoundfont/` | https://github.com/schellingb/TinySoundFont | MIDI software synthesizer |
| stb_truetype.h | 1.28 | Public Domain or MIT (dual), Sean Barrett | `port/third_party/stb_truetype.h` | https://github.com/nothings/stb | TrueType rasterizer for the engine font |
| Comic Neue Bold | 2.x | SIL Open Font License 1.1 (`port/third_party/fonts/ComicNeue-OFL.txt`) | `port/third_party/fonts/ComicNeue-Bold.ttf` (+ generated `.ttf.h`) | https://github.com/crozynski/comicneue | Embedded fallback for "Comic Sans MS" |
| Dear ImGui | 1.93.1 | MIT, (c) Omar Cornut (`port/third_party/imgui/LICENSE.txt`) | `port/third_party/imgui/` (core, SDL3 + SDL_Renderer3 backends) | https://github.com/ocornut/imgui | UI of the developer mode (`port/src/console`) |
| FreeType | 2.13.3 | FreeType License (FTL) or GPLv2, used under the FTL (`LICENSES/FreeType-FTL.txt`). Credit: "Portions of this software are copyright (c) The FreeType Project (www.freetype.org). All rights reserved." | **not in repo**; the CMake build downloads the pinned source archive (SHA256 checked) and links it statically (`libopenplanet_freetype`, modules: TrueType, auto-hinter, mono rasterizer; no libpng/harfbuzz/brotli/bzip2, no external zlib) | https://freetype.org | Hinted monochrome rasterization of the system font "Comic Sans MS" (default engine font). Not built for iOS/Android; `-DOPENPLANET_FREETYPE=OFF` disables it (pixel font only). **Comic Sans MS is a Microsoft font and is not shipped**, it is only loaded from the system at run time. |
| fdlibm (sin, cos, atan, atan2, sqrt kernels) | 5.3 | Sun Microsystems permissive notice ("Permission to use, copy, modify, and distribute this software is freely granted, provided that this notice is preserved") | `port/src/PortMath.cpp` (adapted, notice kept in the file) | https://www.netlib.org/fdlibm/ | Platform-independent math for the lockstep simulation |
| GeneralUser GS SoundFont | 2.0.3 | GeneralUser GS License v2.0 (free use incl. commercial, redistribution allowed, license text must accompany it) | **not in repo**, optional download | https://github.com/mrbumpy409/GeneralUser-GS | needed for music; without it music is off |
| SDL3 Android Java classes (SDLActivity etc.) | 3.4.22 | zlib License | `android/app/src/main/java/org/libsdl/app/` | https://libsdl.org | Copied unmodified from SDL's `android-project/`; required by the Android build. |

Components added by the port (fonts, MIDI synthesizer, ...) are listed
below as they are merged.

Own work of the port (ISC, see LICENSE): the engine pixel font OpenPlanet Pixel
(`port/res/fonts/OpenPlanetPixel.txt`, drawn by hand, not derived from another
font; generated table `port/generated/PixelFont.inc`).
