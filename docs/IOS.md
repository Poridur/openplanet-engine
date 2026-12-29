# OpenPlanet Engine – iOS / iPadOS

Status: builds for the iOS Simulator (arm64) and runs there: start menu, game data from the
app's Documents folder, rounds with the on-screen touch controls. Device builds need a signing
identity (see below) and have not been tried on hardware yet.

## Requirements

* Xcode with the iOS SDK and an iOS Simulator runtime (`xcrun simctl list runtimes`)
* CMake >= 3.24, Ninja
* SDL3 **source** (release tarball, 3.4.x), unpacked outside the repository, e.g.

```sh
mkdir -p ~/src && cd ~/src
curl -LO https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-3.4.22.tar.gz
tar xzf SDL3-3.4.22.tar.gz
```

SDL3 is built as a static library inside the app build (`add_subdirectory`, see `cmake/ios.cmake`).
SDL3 is zlib-licensed; nothing of it is checked in.

## Simulator build

```sh
cmake -S . -B build-ios-sim -G Ninja \
  -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphonesimulator \
  -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=14.0 \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DOPENPLANET_SDL3_SOURCE=$HOME/src/SDL3-3.4.22
ninja -C build-ios-sim openplanet          # -> build-ios-sim/openplanet.app (ad hoc signed)
```

If `xcrun` misbehaves (sandboxes), pass the SDK path and compilers explicitly:
`-DCMAKE_OSX_SYSROOT=$(xcode-select -p)/Platforms/iPhoneSimulator.platform/Developer/SDKs/iPhoneSimulator.sdk`,
`-DCMAKE_C_COMPILER=$(xcode-select -p)/Toolchains/XcodeDefault.xctoolchain/usr/bin/clang` (same for `clang++`).

Run it:

```sh
xcrun simctl boot "iPhone 17"                       # or any device from: xcrun simctl list devices
xcrun simctl install booted build-ios-sim/openplanet.app
# game data into the app's Documents folder (see below)
DOCS=$(xcrun simctl get_app_container booted org.openplanet.engine data)/Documents
mkdir -p "$DOCS/ClonkPlanet" && cp -R game/ClonkPlanet/ "$DOCS/ClonkPlanet/"
xcrun simctl launch booted org.openplanet.engine
open -a Simulator                                   # to look at it
```

Automated tests work as on the desktop; environment variables reach the app with the
`SIMCTL_CHILD_` prefix (screenshots land on the host, the simulator shares the file system):

```sh
SIMCTL_CHILD_OPENPLANET_SHOT_DIR=/tmp/shots \
SIMCTL_CHILD_OPENPLANET_MENU_SCRIPT="wait 3000; tap 760 349; wait 1500; shot menu" \
  xcrun simctl launch booted org.openplanet.engine
xcrun simctl io booted screenshot /tmp/screen.png
```

Coordinates are window points (iPhone 17 landscape: 874x402).

## Game data on the device

The app has no data of its own (no game content in the repository). It uses its **Documents**
folder (`UIFileSharingEnabled`, `LSSupportsOpeningDocumentsInPlace`), which appears as
*On My iPhone/iPad › OpenPlanet* in the Files app and under the device's *Files* tab in the
Finder (macOS) or iTunes (Windows). Copy the extracted game directory (README step 1,
`tools/extract_installer.py`) there – either its contents directly or the whole `ClonkPlanet`
folder; both are found (`PortGetDataPath`, `port/src/PlatformFile.cpp`). Without data the start
menu explains this. Config and log (`Clonk4.log`) go to `Library/Application Support`
(`SDL_GetPrefPath`); player files and scores are written into the data folder.

## App on a real iPhone/iPad with a free Apple ID (step by step)

No paid developer account is needed. With a free Apple ID the app is signed for 7 days, then you
rebuild/reinstall it from Xcode (your game data stays on the device).

1. **Prepare once.** Install Xcode from the Mac App Store, start it once and accept the licence.
   Install CMake (`brew install cmake`) and download SDL3 as described under *Requirements*.
2. **Generate the Xcode project** (Terminal, in the repository folder; use your own app name in
   the bundle id, it must be unique, e.g. `com.yourname.openplanet`):

   ```sh
   cmake -S . -B build-ios -G Xcode -DCMAKE_SYSTEM_NAME=iOS \
     -DOPENPLANET_SDL3_SOURCE=$HOME/src/SDL3-3.4.22 \
     -DOPENPLANET_IOS_BUNDLE_ID=com.yourname.openplanet
   open build-ios/OpenPlanetEngine.xcodeproj
   ```
3. **Add your Apple ID** in Xcode: *Xcode > Settings > Accounts > + > Apple ID*.
4. **Choose the target and signing.** In the project navigator select *OpenPlanetEngine*, then the
   target **openplanet**, tab *Signing & Capabilities*: tick *Automatically manage signing* and
   pick your name under *Team* ("Personal Team"). If Xcode complains about the bundle id, change
   it to something unique.
5. **Connect the iPhone** with a cable, unlock it, tap *Trust*. On iOS 16+ enable
   *Settings > Privacy & Security > Developer Mode* (restarts the phone).
6. **Run**: pick your iPhone in the device list at the top of Xcode (instead of a simulator),
   select the scheme **openplanet** and press the Play button. The first start says
   "Untrusted developer": on the phone open *Settings > General > VPN & Device Management*, tap
   your Apple ID and *Trust*, then start the app again.
7. **Game data**: copy the extracted game folder (README step 1) into the app. Easiest: Finder,
   select the iPhone in the sidebar, tab *Files*, drag the `ClonkPlanet` folder onto
   *OpenPlanet*. Or use the *Files* app on the phone (*On My iPhone > OpenPlanet*), e.g. from
   iCloud Drive/AirDrop.

Notes: simulator and device builds are separate (`-DCMAKE_OSX_SYSROOT=iphonesimulator` makes a
simulator project). Xcode 26/27 needs iOS 15 or newer as deployment target (the default here).
The generated project was verified to build for `iphoneos` (`xcodebuild -scheme openplanet
-sdk iphoneos CODE_SIGNING_ALLOWED=NO build`); signing with your own team and running on
hardware was not tried by the authors. Generating the project takes a few minutes (SDL3 checks).

Command line only (Ninja): `-DCMAKE_OSX_SYSROOT=iphoneos -DOPENPLANET_IOS_BUNDLE_ID=<your.id>
-DOPENPLANET_IOS_SIGN_IDENTITY="Apple Development: Name (TEAMID)"` plus an
`embedded.mobileprovision` copied into the bundle before signing (not automated); the Xcode route
above is much easier.

## Eigenes iPhone/iPad mit kostenloser Apple-ID (Schritt fuer Schritt, Deutsch)

Ein bezahlter Entwickler-Account ist nicht noetig. Mit der kostenlosen Apple-ID ist die App 7 Tage
gueltig; danach in Xcode einfach erneut auf "Run" druecken (Spieldaten bleiben erhalten).

1. **Einmalig vorbereiten:** Xcode aus dem Mac App Store installieren, einmal starten und die
   Lizenz bestaetigen. CMake installieren (`brew install cmake`), SDL3 laden (siehe *Requirements*).
2. **Xcode-Projekt erzeugen** (Terminal im Repository-Ordner; die Bundle-ID muss weltweit eindeutig
   sein, z. B. `com.deinname.openplanet`):

   ```sh
   cmake -S . -B build-ios -G Xcode -DCMAKE_SYSTEM_NAME=iOS \
     -DOPENPLANET_SDL3_SOURCE=$HOME/src/SDL3-3.4.22 \
     -DOPENPLANET_IOS_BUNDLE_ID=com.deinname.openplanet
   open build-ios/OpenPlanetEngine.xcodeproj
   ```
3. **Apple-ID eintragen:** Xcode > Einstellungen > Accounts > + > Apple-ID.
4. **Signieren:** links *OpenPlanetEngine* waehlen, Target **openplanet**, Reiter
   *Signing & Capabilities*: "Automatically manage signing" anhaken, unter *Team* den eigenen
   Namen ("Personal Team") waehlen. Bei Meldungen zur Bundle-ID eine andere, eindeutige ID setzen.
5. **iPhone per Kabel anschliessen**, entsperren, "Diesem Computer vertrauen". Ab iOS 16:
   *Einstellungen > Datenschutz & Sicherheit > Entwicklermodus* einschalten (Neustart).
6. **Starten:** oben in Xcode das iPhone als Ziel waehlen, Schema **openplanet**, Play-Taste.
   Beim ersten Start meldet iOS "Nicht vertrauenswuerdiger Entwickler": am iPhone
   *Einstellungen > Allgemein > VPN & Geraeteverwaltung* > eigene Apple-ID > "Vertrauen", dann die
   App erneut oeffnen.
7. **Spieldaten:** den entpackten Spieleordner (README Schritt 1) in die App kopieren. Am
   einfachsten im Finder: iPhone in der Seitenleiste waehlen, Reiter *Dateien*, Ordner
   `ClonkPlanet` auf *OpenPlanet* ziehen. Alternativ in der *Dateien*-App unter
   *Auf meinem iPhone > OpenPlanet* (z. B. ueber iCloud Drive oder AirDrop).

## Controls

See "Touch controls" in `docs/PORTING.md`. On iOS the overlay is always shown in game. Hardware
keyboards and game controllers work as on the desktop (the overlay then hides until the next touch).

## App lifecycle, keyboard, audio, controllers

* **Background/foreground** (`port/src/AppLifecycle.cpp`, SDL `WILL_ENTER_BACKGROUND` etc., the same
  events on Android): a running round is halted like the pause button (the "Continue / End round"
  panel waits after the return), the audio device is paused (sounds and MIDI continue where they
  stopped), the config is saved (also on `LOW_MEMORY` / `TERMINATING`). Coming back resumes audio and
  redraws. Tested in the simulator by switching to another app; screen lock sends the same events.
* **On-screen keyboard**: only shown when needed. Menu: *New player* name field. In game: the
  **Chat** button in the overlay (next to Menu) opens the message line (like F2; also for script
  commands typed as `return(...)`); the keyboard appears, the view is lifted so the message line
  stays visible, Return sends, the **Cancel** button (bottom right) closes it. Umlauts and other
  Latin-1/cp1252 characters are converted from UTF-8 (`PlatformMessages.cpp`).
* **Audio session**: SDL category hint `ambient` by default: mixes with music of other apps and
  follows the silent switch. `OPENPLANET_AUDIO_CATEGORY=playback` (environment, e.g.
  `SIMCTL_CHILD_` in the simulator) takes over the audio instead (ignores the switch).
* **Game controllers** (MFi/Xbox/PlayStation, `GCSupportedGameControllers`): SDL_Gamepad is used by
  menu and game; connecting a controller or pressing a button hides the touch overlay, the next
  touch shows it again.

## Open points

* Resolution: "Auto" (default) fills the screen in any aspect ratio, see "Dynamic resolution"
  in docs/PORTING.md; the controls lie semi-transparent over the corners of the image. With
  a classic 4:3 mode the image is letterboxed and the controls sit in the side bars.
* Hardware test on iPhone/iPad (signing was only checked up to project generation), signing
  automation for Ninja builds
* Hardware controller and silent-switch behaviour could not be tried in the simulator
