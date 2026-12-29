# OpenPlanet Engine – Android

Status: the debug APK (arm64-v8a, optionally x86_64) builds and runs in the Android emulator
(API 35, arm64): start menu, game data, rounds with the on-screen touch controls, forced
landscape, immersive fullscreen. Not yet tried on real hardware; release signing is prepared.

App ID `org.openplanet.engine`, minSdk 24, targetSdk 35. The project lives in `android/`
(Gradle wrapper, SDL3's Java classes in `app/src/main/java/org/libsdl/app`, our
`OpenPlanetActivity`). Gradle drives the repository's CMake project (`cmake/android.cmake`):
SDL3 is built from source as `libSDL3.so`, the engine becomes `libmain.so`.

## Requirements

* JDK 17, Android SDK with `platforms;android-35`, `build-tools;35.0.0`,
  `ndk;27.2.12479018`, `cmake;3.31.6` (+ `platform-tools`, `emulator`,
  `system-images;android-35;google_apis;arm64-v8a` for testing)
* SDL3 **source** (release tarball 3.4.x), unpacked outside the repository (see docs/IOS.md)

## Build

```sh
export ANDROID_HOME=$HOME/android-sdk
export OPENPLANET_SDL3_SOURCE=$HOME/src/SDL3-3.4.22     # or -POPENPLANET_SDL3_SOURCE=...
cd android
./gradlew assembleDebug                                  # -> app/build/outputs/apk/debug/app-debug.apk
./gradlew assembleDebug -POPENPLANET_ABIS=arm64-v8a,x86_64   # also for x86_64 emulators
```

Launcher icons come from `port/res/openplanet-512.png` (`tools/make_android_icons.sh`, macOS).

## Install and run

```sh
adb install -r app/build/outputs/apk/debug/app-debug.apk
adb shell am start -n org.openplanet.engine/.OpenPlanetActivity
```

Emulator without window: `emulator -avd <name> -no-window -no-audio`; screenshots with
`adb exec-out screencap -p > shot.png`.

## Game data

No game data is included. Two ways:

1. In the app: **Set up game data > Choose installer...** and pick the downloaded
   `cp465_free.exe` / `cp465us_free.exe` (system file dialog; the `content://` URI is read via
   SDL_IO). It is unpacked into the app's private storage. The "choose folder" button is
   hidden on Android (the dialog returns tree URIs, not paths).
2. Copy the extracted game files into the app's external folder
   `/sdcard/Android/data/org.openplanet.engine/files/` (USB / file manager / adb). Put the
   files **directly** into `files/` (`adb push ClonkPlanet/. /sdcard/Android/data/org.openplanet.engine/files/`);
   a `ClonkPlanet` subfolder is also recognised but a subfolder created by `adb push` is
   owned by the shell user and not readable by the app.

## Release signing

```sh
keytool -genkeypair -v -keystore openplanet.jks -alias openplanet -keyalg RSA -keysize 4096 -validity 10000
./gradlew assembleRelease -POPENPLANET_KEYSTORE=/path/openplanet.jks \
  -POPENPLANET_KEYSTORE_PASSWORD=... -POPENPLANET_KEY_ALIAS=openplanet
```

Never check keystores into the repository (`android/.gitignore`).

## Notes / open points

* Android code changes outside build files are small: `timespec_get` fallback
  (PlatformFile.cpp), `errno` include in the bundled zlib, `-Wno-format-security`,
  `SDL_HINT_ORIENTATIONS` (landscape only), installer read via SDL_LoadFile.
* The on-screen keyboard is only opened for the message line (`PortTextInputSet`), not at the start of a round.
* Back button (`SDL_HINT_ANDROID_TRAP_BACK_BUTTON`, arrives as `SDLK_AC_BACK`): one step back in the menu; in a round it
  closes a menu, the message line or the pause question, otherwise it pauses. Desktop test: script command `key AC Back`.
* The installer file dialog has no type filter (file apps disagree about the MIME type of `.exe`).
* Open: these three points on a device, audio latency, performance, x86_64 ABI built but not run.
* CI: `android` job in `.github/workflows/build.yml`.
