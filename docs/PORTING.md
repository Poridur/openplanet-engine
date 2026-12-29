# OpenPlanet Engine – Porting Guide

Native port of the Clonk Planet 4.65 engine (RedWolf Design, 2000) to SDL3.
Targets: macOS (arm64/x86_64), Linux, Windows, later iOS/iPadOS and Android.

## Ground rules

1. **Keep the original engine logic.** Replace platform layers behind the
   original interfaces (`standard/inc/*.h`). Change engine files only where
   they touch Win32/DirectX or break on 64 bit.
2. **Sources stay cp1252 + CRLF.** Edit with tools that keep bytes (Python
   on bytes, or an editor that keeps encoding). Never re-encode a file.
3. **Mark changes.** Every modified original line/block gets a short
   `/* port: ... */` comment. Keep RedWolf copyright headers untouched.
4. **New code** goes to `port/` (`port/include`, `port/src`) with the header
   `/* OpenPlanet Engine - <topic>. Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE. */`
5. **One renderer:** SDL3 on every platform (also Windows). No `<windows.h>`
   in engine code; `<Platform.h>` replaces it.
6. **Fixed-width types:** `DWORD` is `uint32_t`. Binary file formats
   (C4Group, BMP, packets) must not depend on `sizeof(long)` or pointers.
7. **No game content, no third-party files of unclear license** in the repo.
   Every new third-party component: add it to `LICENSES/THIRD_PARTY.md`
   (name, version, license, URL, files).
8. `standard/unibase/skstream.*` (John C. Wang, 1995) must not be modified
   (license: distribute only in its entirety). It is being replaced, not edited.
9. Trademark: "Clonk" may only be used to state that this is a port of the
   Clonk Planet Engine. Product name: **OpenPlanet Engine**, version 4.90.x.

## Layout

| Path | Content |
|---|---|
| `engine/`, `standard/` | original RedWolf sources (+ `port:` changes) |
| `port/include/Platform.h` | Win32/CRT replacement types and functions |
| `port/include/PortSurface.h` | 8-bit software surface (`SURFACE`) |
| `port/include/PlatformNet.h` | BSD sockets in Winsock shape |
| `port/src/` | implementations of the platform layer |
| `tools/` | installer extractor (game data import) |
| `wine/` | alternative route: original Planet.exe under Wine |

## Build

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
ninja -C build
```

Compile a single file: `ninja -C build CMakeFiles/openplanet.dir/<path>.cpp.o`.
If CMake on macOS picks up a stale or wrong toolchain (for example inside a sandboxed shell), pass it explicitly
(`-DCMAKE_CXX_COMPILER=$(xcode-select -p)/Toolchains/XcodeDefault.xctoolchain/usr/bin/clang++`,
same for C, plus `-DCMAKE_OSX_SYSROOT=$(xcode-select -p)/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk`).

## Windows

`Platform.h` never includes `<windows.h>` (its `DWORD`, `HWND`, `PostMessage`, ... clash with this
layer). Under `_WIN32` it pulls in the real CRT headers (`io.h`, `direct.h`, `sys/timeb.h`) instead of
emulating `_findfirst`, `_mkdir`, `_chmod`, ... (the emulation in `PlatformFile.cpp` is `#ifndef _WIN32`).
Winsock is wrapped inside `port/src/PlatformNet.cpp`, which must not include `Platform.h`;
engine code uses the `Port*` helpers declared in `PlatformNet.h`. `main()` uses `SDL_MAIN_HANDLED` for the same reason.
Cross build: `cmake/mingw-w64-x86_64.cmake` (see README).

## Running

The engine (original name `clonk.c4x`) is started by the frontend with
`<Scenario.c4s> [<Player.c4p>...] [/Fullscreen]`, working directory = game
data directory (e.g. `game/ClonkPlanet`, extracted with `tools/extract_installer.py`).

## Start menu (port/src/frontend)

Started without a scenario argument, `openplanet` shows its own start menu
(SDL_Renderer, not the 8-bit engine surface; replaces Planet.exe). Menu and
game share one window (`PortRetainMainWindow`); after a round `main()` resets
the engine globals and shows the menu again in the same process. With a
`.c4s` argument (or `OPENPLANET_NO_MENU=1`) the engine starts directly as before.

- `OPENPLANET_WINDOWED=1` forces a window, `OPENPLANET_WINDOW_SIZE=844x390` sets its size.
- `OPENPLANET_MENU_SCRIPT="wait 500; tap 240 180; key Return; shot name; quit"`
  plays back input for tests (commands: see `port/src/frontend/FeScript.h`);
  `shot` writes `$OPENPLANET_SHOT_DIR/<name>.png`. Key names are layout
  dependent (`key Y` on a German layout hits the engine's "Y").
- Tests that start rounds change player files (scores): run them on a copy
  of the game data directory.

## Game data, packaging

- `port/src/DataDir.cpp` (`port/include/DataDir.h`): search order for the game data
  (env, working directory, `openplanet.ini` `[OpenPlanet] DataDir`, next to the program, per-user folder);
  `main()` calls `PortInitDataDir()` unless `--data` was given. `PortUseDataDir()` changes directory,
  `PortSetDataPath()` (PlatformFile.cpp) and optionally remembers the folder.
- `port/src/InstallerExtract.cpp`: C++ port of `tools/extract_installer.py` (bundled zlib, own MD5).
  `tools/tests/installer_test.cpp` unpacks an installer (ctest with `-DOPENPLANET_TEST_INSTALLER=...`);
  compare with `extract_installer.py` by MD5 of all files.
- `port/src/frontend/FeSetup.*` + `DLG_SETUP` in `FeMenu.cpp`: the "Set up game data" dialog
  (SDL file/folder dialogs, worker thread). Test hooks: `OPENPLANET_SETUP_INSTALLER`, `OPENPLANET_SETUP_FOLDER`.
  Run such tests with `HOME=<tmp>` / `OPENPLANET_CONFIG_DIR=<tmp>` and an empty working directory.
- `cmake/Packaging.cmake`: macOS bundle (`cmake/Info.plist.in`, `cmake/MacBundleFixup.cmake`: SDL3 into
  `Contents/Frameworks`, rpath, ad-hoc signature), Windows GUI subsystem + `.rc` (`port/res/openplanet.rc.in`),
  Linux install rules (`port/res/org.openplanet.engine.desktop`, icons), CPack (DMG / ZIP / TGZ).
- Icons are generated: `python3 tools/make_icon.py` writes `port/res/OpenPlanet.icns|.ico|openplanet*.png`
  (own artwork, no game graphics).

## Touch controls (port/src/TouchControls.cpp, TouchGame.cpp)

In game an overlay is drawn over the presented engine image (`PortSetOverlayHook` in
`PlatformWindow.cpp`, SDL_Renderer, same look as the menu). Its event filter
(`PortSetEventFilter` in `PlatformMessages.cpp`) takes the fingers that hit a control; all
other fingers go to the gesture recogniser as before (tap = click, hold = right click, two
fingers = scroll), so mouse controlled players still work.

| Control | Command |
|---|---|
| d-pad left / right / up / down | `CON_Left` / `CON_Right` / `CON_Up` (jump) / `CON_Down` (stop) – sliding into another direction sends it |
| Jump, Throw, Dig, star | `CON_Up`, `CON_Throw`, `CON_Dig`, `CON_Special` |
| `<` `Clonk` `>`, star 2 | `CON_CursorLeft`, `CON_CursorToggle`, `CON_CursorRight`, `CON_Special2` |
| Menu | `CON_Menu` (player menu) |
| Pause | like Esc: halts, own dialog "Continue / End round" (= `J`/`Y`, back to the start menu) |

The inventory, the command symbols and menus are drawn beside the buttons (`PortTouchHudInsets`, display only).

Commands are edge triggered like the keyboard (double press = double command, engine timing);
any number of fingers at once. In menus Throw/Dig are labelled OK/Back; the fullscreen menu
(player join) is driven with the same buttons. With a classic 4:3 mode on phones the small buttons
sit in the letterbox bars, otherwise (also with Auto resolution) above/around the corners.

Visibility: `OPENPLANET_TOUCH_UI` unset = after the first touch on a touch screen (always on
iOS/Android), hidden again by keyboard or mouse clicks; `1` = always, `0` = never,
`mouse` = always and the left mouse button acts as a finger (desktop testing).
Trackpad touches (indirect devices) are ignored.

Scripted tests (`OPENPLANET_MENU_SCRIPT`) also run when a scenario is started directly and
support `hold`, `fdown/fmove/fup <id> <x> <y>` (multi-touch) and `shot` in game (with the overlay):

```sh
OPENPLANET_TOUCH_UI=1 OPENPLANET_WINDOWED=1 OPENPLANET_WINDOW_SIZE=844x390 \
OPENPLANET_MENU_SCRIPT="wait 5000; fdown 1 140 306; fdown 2 790 342; wait 100; shot walkjump; fup 2 790 342; fup 1 140 306; quit" \
  openplanet 'Easy.c4f\Goldmine.c4s' Joki.c4p
```

`OPENPLANET_WINDOW_SIZE` also sizes a window created by a directly started game.
The overlay also has a **Chat** button on touch platforms (message line, on-screen keyboard via
`port/src/AppLifecycle.cpp`) and hides when a game controller is used. iOS build: docs/IOS.md, Android: docs/ANDROID.md.

## Dynamic resolution (port/src/DisplayScale.cpp)

`Graphics.Resolution` (openplanet.ini): 0..3 = the classic modes 320x200 … 1024x768 (letterboxed),
4 = **Auto** (default for new configurations; existing values are kept; start menu Options →
Game resolution). In Auto mode the engine resolution (`Config.Graphics.ResX/ResY`, size of the
8-bit flip chain) follows the window:

- `PortGetAutoScale` (PlatformWindow.cpp): usable area = window pixels minus symmetric horizontal
  safe-area insets (notch; the bottom home indicator inset is ignored). Integer factor k = window
  pixels per game pixel, presented with integer scaling (pixel sharp, remainder < k pixels).
  Smallest k: shorter side ≥ 480 game pixels where possible, a game pixel never smaller than one
  point (phones: iPhone 844x390 pt @3x → 844x390), at most 2048x1536 game pixels. Largest k:
  at least 320x200. Examples (1x displays): 1920x1080 → 960x540, 3440x1440 → 1146x480,
  640x480 → 640x480; 2x: 1440x900 pt → 960x600, iPad 1180x820 pt → 786x546.
  `OPENPLANET_SCALE=<k>` forces the factor (tests).
- Fit to the landscape (`DisplayScale.cpp`): if a viewport (after the splitscreen split of
  `RecalculateViewports`) would be more than 15 % larger than the landscape, k is increased
  (up to the largest k), so small maps fill the screen instead of showing a wide border. What
  remains is drawn as in the original (centred viewport, tiled background).
- `C4FullScreen::Init` sets the size after the window exists; `C4FullScreen::Execute` checks
  every frame (resize, rotation, fullscreen switch, display change, viewport count change).
  `CStdDDraw::PortResize` replaces the pixel buffers of lpPrimary/lpBack in place (all facets keep
  their surface pointers), `C4GraphicsSystem::PortResolutionChanged` redoes the layout like
  `C4Game::Init` (message board line or startup log, `RecalculateViewports`, which also resets
  menu positions, background redraw). Viewport sizes are bound by the back surface instead
  of `MaxResX/MaxResY`. The loader picture is cropped to the screen's aspect ratio instead of
  being stretched (`PortDrawLoader`).
- Determinism: the resolution only changes drawing. Everything that depends on the viewport
  size is local: drawing, menus/regions, object audibility (sound volume, `C4Object::Audible`),
  mouse control coordinates (sent as game coordinates in control packets). Already in the
  original (clients with different resolutions in one network game) one local value depends on
  the viewport size: mouse scrolling (`C4Player::ScrollView`) clamps the player's `ViewX/ViewY`
  by the local viewport and sets `ViewMode` to scrolling, which feeds the fog of war and script
  `GetPlrViewMode`. That is independent of this feature and not new.
- Tests: `OPENPLANET_MENU_SCRIPT` command `resize <w> <h>` changes the window size during the game.

## Developer mode (port/src/console)

`openplanet --editor <Scenario.c4s> [<Player.c4p>...]` or the menu's "Editor" button (adds
`"/Editor"` to the command line, players optional) starts the original console instead of
fullscreen. The original classes (`C4Console`, `C4ToolsDlg`, `C4PropertyDlg`, `C4EditCursor`,
`C4ComponentHost`, viewport windows) are built from the original sources; only their Win32
dialog parts are excluded with `#ifdef PORT_CONSOLE_WINDOWS` and reimplemented in
`port/src/console` (`ConsoleWin.cpp`: the excluded member functions, `ConsoleViewport.cpp`:
`ViewportWinProc` and the viewport window functions, `ConsoleUI.cpp`: the UI).

- One SDL window drawn with Dear ImGui (`port/third_party/imgui`): menu bar (original ids and
  resource strings, menu commands go as `WM_COMMAND` to the original `ConsoleDlgProc`), tool bar
  (play/pause, modes play/edit/draw, properties/tools, object list), status bar (frame, script,
  time/FPS, cursor), movable windows for the console log with script input (history with up/down,
  function list), every viewport, the landscape tools (with brush preview), the object properties
  with script input, the object list (drag into a viewport or double-click: `Game.DropDef`) and the
  component editor (Script/Title/Info, not modal). Layout is stored in `editor.ini` in the config
  directory.
- Viewports are offscreen `PlatformWindow`s (`PortCreateOffscreenWindow`): the engine blits into
  them as before, the UI shows the image (zoom 1x-4x) and sends mouse/keyboard as `WM_*` in
  viewport coordinates. Unlocked viewports scroll over the whole landscape (scroll bars,
  middle mouse button). Without players a scenario gets a viewport without owner.
- UI actions run outside the ImGui frame (`PortConsoleUI::Defer`); frames are drawn from
  `C4Console::UpdateStatusBars` (every `Execute`) at up to 60 Hz.
- File dialogs: `SDL_ShowOpenFileDialog`/`SDL_ShowSaveFileDialog` (synchronous like
  `GetOpenFileName`), messages: `SDL_ShowMessageBox`. `OPENPLANET_EDITOR_NODIALOGS=1` turns
  both off for tests; the menu script command `fileanswer <path>` answers the next file dialog.
- Scripted tests use the menu script commands `click`, `rclick`, `mdown`/`mup`, `drag`,
  `text`, `key`, `fileanswer`, `shot` (screenshot of the console window). Example (copy of the
  game data, saves into a temporary folder):

```sh
SDL_AUDIO_DRIVER=dummy OPENPLANET_EDITOR_NODIALOGS=1 OPENPLANET_SHOT_DIR=/tmp/shots \
OPENPLANET_MENU_SCRIPT="wait 5000; click 222 41; drag 150 200 450 240 600; fileanswer /tmp/x/Test.c4s; click 25 11; click 85 103; wait 3000; shot saved; quit" \
  openplanet --data /tmp/game_copy --editor 'Easy.c4f\Goldmine.c4s'
```

  (coordinates for a 1280x800 window, English texts; `OPENPLANET_WINDOW_SIZE` sets the size.)
- As in the original, "Save scenario" keeps the landscape only for scenarios with
  `ExactLandscape=1` (or a static map); "Save game" always saves the exact landscape.
- Not ported: network client list menu, AVI recording (`DevModeStubs.cpp`).

## Engine font (port/src/StdFontTT.cpp)

The engine builds its 10-colour bitmap font once (`CStdFont::Init`, cell height 16 px for
`RXFontSize` 10, as with GDI). Glyph source (`OPENPLANET_FONT=auto`, the default):

* **(a) Comic Sans MS via FreeType**: the installed system font (regular style, as the original's
  `lfWeight=0`) is searched case-insensitively (macOS `/System/Library/Fonts/Supplemental`,
  `/Library/Fonts`, `~/Library/Fonts`; Windows `%WINDIR%\Fonts`, per-user fonts; Linux
  `/usr/share/fonts/**` incl. `msttcorefonts`, `/usr/local/share/fonts`, `~/.local/share/fonts`,
  `~/.fonts`) and rasterized 1-bit with `FT_LOAD_TARGET_MONO`, i.e. the font's own TrueType
  bytecode hinting like GDI on an 8-bit DC (original look of 2001). In mono mode FreeType's
  interpreter v40 behaves like v35 (backward-compatibility/ClearType tweaks apply only to
  non-mono targets), so the default build already matches GDI. Metrics as GDI: ppem = cell height
  scaled by `unitsPerEm / (usWinAscent + usWinDescent)`, baseline at the scaled `usWinAscent`,
  advances are the hinted (rounded) advances. Comic Sans MS is a Microsoft font and is **not
  shipped**, only loaded at run time.
* **(b) OpenPlanet Pixel** (fallback when Comic Sans MS is not found, e.g. iOS, Android, most
  Linux systems, or the build has no FreeType): a hand-drawn pixel font for the 16 px cell
  (`port/res/fonts/OpenPlanetPixel.txt`, full cp1252, 1-pixel strokes, the engine adds its shadow
  at +1,+1); metrics are close to Comic Sans MS at lfHeight 16 (layouts unchanged). Edit the text
  file and run `ninja pixelfont` (the build checks the generated `port/generated/PixelFont.inc`);
  `gen_pixelfont.py <txt> --preview out.png [scale] [text]` renders a sample sheet. Accented
  letters are composed from base glyph + mark.

At startup one line goes to stderr: `Font: Comic Sans MS (FreeType mono)` or
`Font: OpenPlanet Pixel (fallback)`. `OPENPLANET_FONT=pixel` or `OPENPLANET_FONT_SEARCH_OFF=1`
force (b); `system|embedded|<file>` and `OPENPLANET_FONT_RASTER` (see README) remain for TrueType.

FreeType (CMake option `OPENPLANET_FREETYPE`, default ON except iOS/Android): the build downloads
FreeType 2.13.3 (pinned URL + SHA256, `OPENPLANET_FREETYPE_URL`) and builds a minimal static
library from it (TrueType driver, auto-hinter, mono rasterizer; module list
`port/third_party/freetype/openplanet_ftmodule.h`). `-DOPENPLANET_SYSTEM_FREETYPE=ON` uses the
system library instead; if the download fails the system FreeType is tried, and without any
FreeType the build continues with a CMake warning (pixel font only). Used under the FreeType
License (`LICENSES/FreeType-FTL.txt`).

Design study (Dec 2026): pixel font vs. FreeType/Comic Sans vs. stb grid fit vs. text as an
extra full-resolution layer over the scaled game image. The layer would need every
`StringOut` on the back buffer queued with clip rect and drawn by the presenter
(`PlatformWindow.cpp`, as the touch overlay); problems: text drawn earlier in a frame would
end up above later graphics (menus, cursor), viewport clipping/splitscreen, text on other
surfaces, widths in game pixels vs. fractional TTF advances, and the style break between smooth
text and the chunky sprites. Result: the user chose Comic Sans MS via FreeType as default with the pixel font as fallback.
