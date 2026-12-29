# Testing

All tests run without sound. Set `SDL_AUDIO_DRIVER=dummy` (under Wine `OPENPLANET_AUDIO_DRIVER=dummy`,
plus `WINEDLLOVERRIDES="winecoreaudio.drv=d;mmdevapi=d"`); without a screen also `SDL_VIDEO_DRIVER=dummy`.

## Unit tests (no game data)

```sh
ninja -C build                 # program and all test programs
ctest --test-dir build         # compiler_test, net_test, download_test, input_test, group_test, gfx_test
```

`net_test` binds a loopback port and is skipped where that is not allowed; `download_test` then only checks SHA-256
(its HTTP cases need the loopback server too; with a path to `cp465*_free.exe` it also checks the pinned hash;
`download_test --net <dir>` downloads the SoundFont over HTTPS with the system's TLS stack). `group_test` needs a writable
temporary folder (`$TMPDIR` must exist).

## Game data for the other tests

Download `cp465_free.exe` (German) or `cp465us_free.exe` (English) from <http://www.clonkx.de/planet/> and unpack it:

```sh
python3 tools/extract_installer.py cp465_free.exe game/ClonkPlanet     # game/ is ignored by git
```

Always test on a **copy**: the engine writes into player files (`.c4p`) and scenarios.

```sh
cp -R game/ClonkPlanet $TMPDIR/mg; mkdir -p $TMPDIR/shots; cd $TMPDIR/mg
OPENPLANET_CONFIG_DIR=$TMPDIR/cfg SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy OPENPLANET_SHOT_DIR=$TMPDIR/shots \
  timeout 10 <repo>/build/openplanet 'Easy.c4f\Goldmine.c4s' Joki.c4p
```

Expected: "Game started." and "Font: ..." in the log, pictures as `shot_NNN.png`.
Menu and developer mode can be driven with `OPENPLANET_MENU_SCRIPT` (commands in `port/src/frontend/FeScript.cpp`:
`wait`, `click`, `drag`, `key`, `text`, `tap`, `swipe`, `shot`, `resize`, `quit`, ...).

## Scripts (`tools/tests/`, each explains itself with `--help`)

| Script | What it checks |
|---|---|
| `smoke_scenarios.py` | every scenario starts and runs for N seconds (best with a sanitizer build, one or two players) |
| `rounds.py --case NAME` | rounds played to their end in the developer mode: goal, evaluation, player file, second round, save and resume |
| `sync_compare.py` | two builds (or a Windows build under Wine, `--wine-b`) play the same round with the same checksums |
| `net_play.py` | network round with 1 to 4 clients (`--lobby`, `--wine`); needs at least 15 s |
| `net_fuzz.py` | damaged network packets |
| `file_fuzz.py` | damaged player, scenario and object files |
| `script_test.py`, `quit_test.py` | script safety limits; clean exit on SIGTERM and `quit` |
| `appimage_test.sh` | the AppImage starts without game data |

`net_play.py` and `net_fuzz.py` use port 11111: never run them at the same time.

Sanitizer build: `cmake -S . -B build-asan -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined"
-DCMAKE_C_FLAGS="-fsanitize=address,undefined"`. With `ASAN_OPTIONS=hard_rss_limit_mb=1500` fuzz runs cannot fill the memory.

## What was checked before the first release (4.90.0)

| Platform | Checked by running |
|---|---|
| macOS arm64 (Apple Clang) | `ctest`; all 53 scenarios with two players; first start without data (installer unpacked from the menu); app bundle and DMG; developer mode (headless: modes, landscape tools, object list, properties, console, components, save and reopen scenario and game) |
| Linux x86_64 (GCC 15, Clang + ASan/UBSan) | `ctest`; all 53 scenarios with one and two players, also with sanitizers; rounds to the end; network with up to 4 clients; file and packet fuzzing; two-hour run without memory growth; AppImage |
| Windows 11 x86_64 (MinGW cross build) | native on a Windows PC as network client of a macOS host; under Wine: `group_test.exe`, `compiler_test.exe`, same checksums as Linux (`sync_compare --wine-b`), Linux host + Wine client |
| Network between machines | macOS arm64 host with a Linux x86_64 client and with a native Windows client over a routed network (VPN): identical state for over 1000 frames, no synchronization loss |
| iOS Simulator | start menu, round with touch controls |
| Android emulator (arm64) | APK installs, start menu, game data via `adb push`, round with touch controls |

Not checked yet: MSVC, iOS and Android on real devices, the developer mode with real mouse clicks in a window,
internet games through NAT/port forwarding, a notarized macOS app.

Note: an unoptimized Windows build (no build type) was flagged by Windows Defender as a false positive; Release
builds (the default and what the CI packages) were scanned clean.

## Pitfalls

* The original sources are cp1252 with CRLF line ends: change them byte-wise only (see `docs/PORTING.md`).
* Do not leave runs of `build/openplanet` open while building (the file is replaced).
* `DecompileStructure` frees the buffer it gets: it must come from `new char[]`.
* An old `build/` cache may contain `OPENPLANET_FREETYPE=OFF`: reconfigure with `-DOPENPLANET_FREETYPE=ON`.
