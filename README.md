# OpenPlanet Engine

A native, cross-platform port of the **Clonk Planet 4.65 engine** (RedWolf Design, 2000).

<p align="center">
  <img src="docs/images/menu.png" width="49%" alt="Start menu: scenario list with description">
  <img src="docs/images/game.png" width="37%" alt="A round of Settlement, the mouse shows what a double click does">
</p>
<p align="center">
  <img src="docs/images/touch.png" width="37%" alt="On-screen controls for phones and tablets">
</p>
<p align="center"><sub>Start menu, a round with mouse hints, touch controls. Scenario graphics in the pictures:
Clonk Planet freeware release, (c) RedWolf Design (not part of this repository).</sub></p>

## Quick start

1. Download the package for your system from the [releases](../../releases) and start it.
2. On the first start the menu offers to **download the game data** (the official freeware release, 11 MB) and,
   for the music, a **SoundFont** (32 MB). Both happen only when you click.
3. Pick a scenario, press **Let's go**. Keyboard: the original layout or **WASD + mouse** (Options > Keyboard).

The rest of this page: details on installing, building and running.
The engine logic is the original C++ source; the Windows/DirectX layer is replaced by
[SDL3](https://libsdl.org) (window, input, audio, 8-bit software renderer), a small
platform layer (`port/`), and a built-in software MIDI synthesizer for the music.

* Targets: macOS (arm64/x86_64), Linux (also as AppImage), Windows (x86_64), iOS/iPadOS (Simulator tested, see
  [docs/IOS.md](docs/IOS.md)), Android (emulator tested, see [docs/ANDROID.md](docs/ANDROID.md)).
* Touch screens: on-screen d-pad and action buttons in game (docs/PORTING.md, "Touch controls").
* Keyboard: the original layout (Q W E / A S D / Y X C, tap to walk) or, under Options > Keyboard, **WASD + mouse**:
  A/D walk while held, W or Space jump, S stop/down, Q throw, E dig, R/F special, 1/3 switch clonk, 2 select,
  Tab player menu; the mouse works as in the original (click walks there, double click takes/grabs/enters,
  drag throws, right click context menu). It applies to the player on the first keyboard set.
* Deterministic simulation (fixed-width types, `-fwrapv`, no fast-math) so that network games
  and replays stay in sync across platforms.
* This repository contains **no game content**. You download the official freeware release;
  the program unpacks it itself (menu "Set up game data", see below) or you use the script in `tools/`.

"Clonk" is a registered trademark of Matthes Bender; it is used only to state that this project
uses the Clonk Planet Engine. OpenPlanet Engine is not affiliated with RedWolf Design.

## Two ways to play

| | Native port (main route) | Wine variant (`wine/`) |
|---|---|---|
| What runs | `openplanet` built from this source | the original `Planet.exe` under Wine |
| Needs | C++17 compiler, CMake, SDL3 | Wine, Python 3 |
| Status | playable (own start menu) | main menu reached |

The Wine variant is a fallback and a reference for comparisons; see [wine/](wine/) (`wine/install.sh`).

## 1. Install and get the game data

Binary packages are attached to the [GitHub releases](../../releases) (built by `.github/workflows/build.yml`):
`OpenPlanet` DMG (macOS), ZIP (Windows), TGZ (Linux), debug APK (Android). They contain the program only, no game content.

| | Install |
|---|---|
| macOS | open the DMG, drag `OpenPlanet.app` to Applications. The app is signed ad hoc, not notarized: on first start use right-click > Open (or `xattr -dr com.apple.quarantine OpenPlanet.app`). |
| Windows | unpack the ZIP anywhere, start `openplanet.exe` (GUI program, no console window; log: `Clonk4.log` in `%APPDATA%\OpenPlanetEngine`). |
| Linux | unpack the TGZ and run `bin/openplanet`; or `cmake --install build --prefix ~/.local` (installs the binary, `org.openplanet.engine.desktop` and icons); or build an AppImage with `tools/make_appimage.sh <build-dir> <output>` (needs `appimagetool`, build with `-DOPENPLANET_BUNDLE_SDL=ON`). |

**Game data.** The Clonk Planet 4.65 freeware installers are published at <http://www.clonkx.de/planet/>
(`cp465_free.exe` German, `cp465us_free.exe` English). The freeware registration data
is officially published, too. Without game data the start menu opens the dialog **"Set up game data"**
(later also: Options > Game data > Set up...). **"Download game data"** there fetches the official installer
from clonkx.de (11 MB, only on that click; the version follows the menu language), checks it against the pinned size and SHA-256
(the server only offers plain HTTP) and unpacks it. Or choose an installer you downloaded yourself: the program unpacks it itself
(C++ port of the extractor, no Windows and no Python needed, files are MD5-checked) into the per-user game folder
and remembers it. Or choose a folder in which the game is already unpacked.

Where the program looks for the game data (first folder that contains `Objects.c4d` wins):

1. environment `OPENPLANET_DATA`
2. the working directory (`--data <dir>` changes it before)
3. the folder chosen in the menu (stored in `openplanet.ini`, `[OpenPlanet] DataDir`)
4. next to the program: its folder, or `ClonkPlanet`, `Game`, `data` inside it (macOS: next to `OpenPlanet.app`)
5. the per-user folder: `~/Library/Application Support/OpenPlanetEngine/Game` (macOS),
   `%APPDATA%\OpenPlanetEngine\Game` (Windows), `~/.local/share/openplanet/game` (Linux, `$XDG_DATA_HOME/openplanet/game`)

Alternatively `tools/extract_installer.py` unpacks the installer with Python 3 only:

```sh
curl -LO http://www.clonkx.de/planet/cp465_free.exe      # or cp465us_free.exe
python3 tools/extract_installer.py cp465_free.exe game/ClonkPlanet
```

`game/` is ignored by git. The resulting directory (it contains `Objects.c4d`, `Graphics.c4g`,
`Easy.c4f`, `Joki.c4p`, ...) is the *data directory*.

## 2. Build

Requirements: CMake >= 3.24, Ninja (or another generator), a C++17 compiler, SDL3 (tested with 3.4).
zlib is bundled (`standard/zlib`); no other dependencies.

### macOS

```sh
brew install sdl3 cmake ninja
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
ninja -C build openplanet
```

The result is `build/OpenPlanet.app` (bundle id `org.openplanet.engine`, own icon, SDL3 copied to
`Contents/Frameworks`, signed ad hoc; `build/openplanet` is a symlink to the binary inside). `cpack -G DragNDrop`
(in `build/`) makes the DMG.

If `xcrun` misbehaves (for example inside sandboxes), pass the toolchain explicitly:
`CC=$(xcode-select -p)/Toolchains/XcodeDefault.xctoolchain/usr/bin`,
`-DCMAKE_C_COMPILER=$CC/clang -DCMAKE_CXX_COMPILER=$CC/clang++` and
`-DCMAKE_OSX_SYSROOT=$(xcode-select -p)/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk`.

### Linux

Install SDL3 from your distribution if it has it (`libsdl3-dev`), otherwise build it from the
[release tarball](https://github.com/libsdl-org/SDL/releases) (`cmake --install` into a prefix, then
`-DCMAKE_PREFIX_PATH=<prefix>`; see `.github/workflows/build.yml` for the exact package list).

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
ninja -C build openplanet
cmake --install build --prefix ~/.local     # optional: binary, .desktop file, icons
```

`cpack -G TGZ` makes a relocatable archive; with `-DOPENPLANET_BUNDLE_SDL=ON` it contains `lib/libSDL3.so*`
(rpath `$ORIGIN/../lib`).

### Windows

MinGW-w64 (MSYS2 `mingw64` shell) is the supported toolchain; the code never includes
`<windows.h>` in engine files. MSVC has not been tried yet.

```sh
pacman -S mingw-w64-x86_64-{gcc,cmake,ninja,python,SDL3}
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
ninja -C build openplanet        # SDL3.dll is copied next to openplanet.exe
```

`openplanet.exe` is a GUI program (no console window) with icon and version information (`port/res/`);
`cpack -G ZIP` makes the package (exe, SDL3.dll, licenses).

Cross-compiling from macOS/Linux: download `SDL3-devel-<version>-mingw.tar.gz` from the SDL releases and run

```sh
cmake -S . -B build-win -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64-x86_64.cmake \
      -DCMAKE_PREFIX_PATH=<unpacked>/SDL3-<version>/x86_64-w64-mingw32
ninja -C build-win openplanet
```

The cross build runs under Wine as well.

### Tests

```sh
ninja -C build                                            # builds the program and all test programs
ctest --test-dir build                                    # no game data needed
cmake -S . -B build -DOPENPLANET_TEST_INSTALLER=downloads/cp465_free.exe && ctest --test-dir build   # also unpacks the installer
cmake -S . -B build -DOPENPLANET_TEST_DATA=game/ClonkPlanet && ctest --test-dir build   # with C4Group tests
```

More checks need the game data and a (virtual) screen; each script explains itself with `--help` or in its first lines:

| Script (`tools/tests/`) | What it checks |
|---|---|
| `smoke_scenarios.py` | starts all scenarios for a few seconds (use a sanitizer build) |
| `rounds.py` | plays rounds to their end in the developer mode: goal, evaluation, player file, second round, save and resume |
| `sync_compare.py` | two builds (or Wine) play the same round and must show the same checksums |
| `net_play.py`, `net_fuzz.py` | network rounds with several clients; broken packets |
| `file_fuzz.py` | damaged player, scenario and object files must not crash |
| `script_test.py`, `quit_test.py` | script safety limits; clean exit on SIGTERM and `quit` |
| `appimage_test.sh` | the AppImage starts without game data |

Tests stay silent: set `SDL_AUDIO_DRIVER=dummy` (under Wine `OPENPLANET_AUDIO_DRIVER=dummy`).

GitHub Actions (`.github/workflows/build.yml`) builds and tests macOS (arm64), Linux and Windows, builds the Android APK
and uploads the packages as artifacts; a tag `v*` creates a draft release with them. More in [docs/TESTING.md](docs/TESTING.md).

## 3. Run

Start `OpenPlanet.app` / `openplanet.exe` / `openplanet`: the start menu appears (scenarios, players, options).
For tests and scripts the original command line still works and skips the menu:

```sh
build/openplanet --data game/ClonkPlanet "Easy.c4f\Goldmine.c4s" Joki.c4p
```

Arguments are the original ones: a scenario (`.c4s`, path inside the data directory, `\` or `/`),
then player files (`.c4p`). `--data <dir>` selects the data directory (alternatively `OPENPLANET_DATA`).

Developer mode (the original editor console: edit landscape and objects, run scripts, save scenarios):

```sh
build/openplanet --data game/ClonkPlanet --editor "Easy.c4f\Goldmine.c4s" [Joki.c4p ...]
```

or the "Editor" button next to "Let's go" in the start menu (players optional). Details:
[docs/PORTING.md](docs/PORTING.md#developer-mode-portsrcconsole).

Environment variables:

| Variable | Effect |
|---|---|
| `OPENPLANET_DATA` | game data directory (default: search order in section 1) |
| `OPENPLANET_WINDOWED=1` | start in a window instead of fullscreen |
| `OPENPLANET_WINDOW_SIZE=WxH` | size of the window (mainly for tests and pictures) |
| `OPENPLANET_TOUCH_UI=1` | show the touch buttons also on a computer (for testing) |
| `OPENPLANET_VIDEO_DRIVER`, `OPENPLANET_AUDIO_DRIVER` | SDL drivers (`dummy` for tests without screen or sound) |
| `OPENPLANET_MENU_SCRIPT=@file` | test hook: replay key, mouse, touch and text commands (`FeScript.cpp`) in menu, game and developer mode |
| `OPENPLANET_CONFIG_DIR` | directory for `openplanet.ini` (replaces the Windows registry); default `~/Library/Application Support/OpenPlanetEngine`, `$XDG_CONFIG_HOME/openplanet` (`~/.config/openplanet`), `%APPDATA%\OpenPlanetEngine` |
| `OPENPLANET_LANG` | `DE` or `US` (default: from the system locale) |
| `OPENPLANET_SOUNDFONT` | path of a SoundFont (`.sf2`) for the music |
| `OPENPLANET_FONT` | engine font: `auto` (default: the installed system font "Comic Sans MS" rasterized like Windows GDI via FreeType, else the built-in pixel font OpenPlanet Pixel), `pixel` (always the pixel font), `system` (installed Comic Sans MS, else embedded), `embedded` (Comic Neue Bold) or the path of a `.ttf` |
| `OPENPLANET_FONT_SEARCH_OFF=1` | skip the system font search of `auto` (forces the pixel font) |
| `OPENPLANET_FONT_RASTER` | 1-bit rasterizer for TrueType engine fonts: `auto` (default), `freetype` (hinted like GDI), `autohint`, `stbfit` (stb_truetype snapped to the pixel grid), `stb` (unhinted) |
| `OPENPLANET_FONT_THRESHOLD` | glyph threshold (default 80) of the unhinted `stb` rasterizer |
| `OPENPLANET_SETUP_INSTALLER`, `OPENPLANET_SETUP_FOLDER` | test hooks: the "Set up game data" dialog uses this path instead of opening a file/folder dialog |
| `OPENPLANET_EDITOR_NODIALOGS=1` | developer mode: no message boxes / file dialogs (automated tests; queries answer OK, file dialogs cancel unless a script `fileanswer` is queued) |
| `OPENPLANET_SHOT_DIR`, `OPENPLANET_SHOT_INTERVAL` | debug: write the presented frame as `shot_NNN.png` every N ms (default 2000) |

### Music

Sound effects work out of the box. Music (MIDI) needs a SoundFont, which is not part of the
repository. Recommended: [GeneralUser GS](https://github.com/mrbumpy409/GeneralUser-GS)
(free, redistributable with its license text). Put `GeneralUser-GS.sf2` (or `soundfont.sf2`) next to
`openplanet`, in the user config directory, or point `OPENPLANET_SOUNDFONT` to it. Without a
SoundFont the music stays off. The start menu offers to download it (GeneralUser GS 2.0.3 from the author's
GitHub, 32 MB, pinned size and SHA-256): as a checkbox when the game data is set up, once at start when the game
data is there but the music is silent, and in Options ("Get music sounds..."). HTTPS uses the system
(NSURLSession on macOS/iOS, WinHTTP on Windows, HttpURLConnection on Android, libcurl on Linux, loaded at run time).
Details: [docs/AUDIO.md](docs/AUDIO.md).

## Documentation

* [docs/PORTING.md](docs/PORTING.md): ground rules (keep cp1252/CRLF sources, mark changes with `/* port: ... */`), developer mode, touch, fonts
* [docs/TESTING.md](docs/TESTING.md): unit tests, test scripts, what was checked on which platform
* [docs/IOS.md](docs/IOS.md), [docs/ANDROID.md](docs/ANDROID.md): mobile builds, game data on the device
* [docs/AUDIO.md](docs/AUDIO.md), [docs/NETWORK.md](docs/NETWORK.md)
* [CONTRIBUTING.md](CONTRIBUTING.md), [CHANGELOG.md](CHANGELOG.md)

## Status and roadmap

Done and checked by running (macOS arm64; Linux x86_64 with GCC and with Clang + ASan/UBSan; Windows build under Wine;
iOS Simulator):

* all 53 scenarios of the freeware release start and run with one and two players, also in the sanitizer build;
* own start menu in German and English with game data setup, player creation, options, touch layout;
* rounds reach their end: goal, game over message, evaluation, score and played rounds in the player file, a
  second round with the same player, save and resume (`tools/tests/rounds.py`);
* network: lobby, one to four clients stay in sync, damaged packets are rejected;
* damaged game files do not crash the program; script limits stop endless loops;
* developer mode (editor console with viewports, landscape tools, properties; SDL3 + Dear ImGui);
* Linux AppImage, Windows build (MinGW; native on Windows 11 and under Wine), Android APK (emulator), iOS Simulator;
* network games between different machines and systems (macOS host, Linux and Windows clients) stay in sync.

Not checked yet:

* the MSVC build, iOS and Android on real devices, internet games through NAT/port forwarding;
* real mouse clicks in the developer mode window (scripted and headless only), a notarized macOS app,
  a Windows installer, Flatpak.

Details per platform: [docs/TESTING.md](docs/TESTING.md).

## License

* New code of this project (`port/`, `tools/`, `wine/`, `docs/`, build files and all lines marked
  `port:` in `engine/` and `standard/`): **ISC License**, (c) 2026 OpenPlanet Engine contributors.
* Clonk Planet 4.65 engine source (`engine/`, `standard/`): (c) Matthes Bender, RedWolf Design, under the
  Clonk Source Code License (ISC) and the original package terms: [LICENSES/RedWolf-ISC.txt](LICENSES/RedWolf-ISC.txt),
  [engine/license.txt](engine/license.txt).
* Portions of this software are copyright (c) The FreeType Project (www.freetype.org). All rights reserved.
  The font "Comic Sans MS" is a Microsoft font and is **not** part of this project; if it is installed
  on your system it is used for the text, otherwise the built-in pixel font OpenPlanet Pixel.
* Third-party components (SDL3, TinySoundFont, stb_truetype, FreeType, Comic Neue, bundled zlib 1.4, ...):
  [LICENSES/THIRD_PARTY.md](LICENSES/THIRD_PARTY.md).
* Trademark: "Clonk" is a registered trademark of Matthes Bender, used only to say that the
  Clonk Planet Engine is used. Not affiliated with or endorsed by RedWolf Design.
* **Game content is not included** and is not covered by these licenses. It comes from the official
  Clonk Planet freeware release, which you download yourself.

Overview: [LICENSE](LICENSE).

---

## Kurzfassung (Deutsch)

OpenPlanet Engine ist ein nativer Port der Clonk-Planet-4.65-Engine (RedWolf Design) auf SDL3 für
macOS, Linux, Windows, iOS/iPadOS und Android. Spieldaten sind nicht enthalten. Pakete (GitHub-Releases): `OpenPlanet.app` (DMG), ZIP, TGZ, APK.
Beim ersten Start ohne Spieldaten öffnet das Startmenü "Spieldaten einrichten": "Spieldaten herunterladen" lädt den
offiziellen Freeware-Installer von <http://www.clonkx.de/planet/> (11 MB, nur auf diesen Klick hin, SHA-256-geprüft) und
entpackt ihn. Oder einen selbst geladenen Installer (`cp465_free.exe` deutsch, `cp465us_free.exe` englisch) auswählen,
das Programm entpackt ihn selbst (ohne Python/Windows), oder einen schon entpackten Ordner wählen.
Gesucht wird in dieser Reihenfolge: `OPENPLANET_DATA`, Arbeitsverzeichnis, im Menü gewählter Ordner (`openplanet.ini`),
neben dem Programm (`ClonkPlanet`, `Game`, `data`), Benutzerordner
(`~/Library/Application Support/OpenPlanetEngine/Game`, `%APPDATA%\OpenPlanetEngine\Game`, `~/.local/share/openplanet/game`).
Steuerung: Optionen > Tastatur wechselt den ersten Tastensatz von der Original-Belegung (Y/C laufen los, X hält an)
auf WASD + Maus (A/D laufen, solange gedrückt, W/Leertaste springen, S anhalten, Q werfen, E graben, Tab Menü).
Musik: Die MIDI-Lieder brauchen eine SoundFont. Das Startmenü bietet sie zum Download an (GeneralUser GS, 32 MB):
als Häkchen beim Einrichten der Spieldaten, einmalig beim Start, wenn die Musik stumm wäre, und unter Optionen.
Selbst bauen: CMake + SDL3.
Als Alternative gibt es den Wine-Weg in `wine/`.

Stand: Durch Ausführen geprüft auf macOS, Linux (auch AppImage), Windows 11 (nativ und unter Wine), im iOS-Simulator
und im Android-Emulator: alle 53 Szenarien laufen, Runden lassen sich bis zum Ende spielen (Ziel, Auswertung, Punkte und
Runden in der Spielerdatei, Speichern und Fortsetzen), Netzwerkspiele zwischen verschiedenen Rechnern und Systemen bleiben
im Takt, beschädigte Dateien lassen das Programm nicht abstürzen. Menü, Spielerverwaltung und Touch-Bedienung gibt es auf
Deutsch und Englisch. Noch nicht geprüft: MSVC, iOS und Android auf echten Geräten, Internetspiele über NAT.
Die Tests stehen in `tools/tests/` und in [docs/TESTING.md](docs/TESTING.md).
