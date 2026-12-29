# Changelog

## 4.90.0 (first public release)

Native port of the Clonk Planet 4.65 engine to SDL3.

* Platforms: macOS (app bundle, DMG), Linux (TGZ, AppImage), Windows (MinGW, ZIP), iOS/iPadOS (Simulator, own
  Xcode build for devices), Android (APK).
* Own start menu (German and English): scenarios, player creation and editing, options, game data setup that
  downloads the official freeware installer on request (size and SHA-256 checked) and unpacks it itself.
* Touch controls (d-pad, action buttons, menus) for phones and tablets; gamepad and keyboard navigation.
* Music: the start menu plays the original menu song (Frontend.mid) and offers the SoundFont (GeneralUser GS) as a download (HTTPS through the system's TLS).
* Optional WASD + mouse keyboard layout (Options > Keyboard): walking only while A/D is held, Space jumps.
* Mouse captions name the matching key (e.g. "Taste: E" when hovering ground to dig).
* Developer mode: the original editor console (landscape tools, object list, properties, script console,
  component editor) rebuilt with Dear ImGui.
* Network game over LAN or direct IP with a lobby; deterministic simulation across platforms.
* Engine font: the installed Comic Sans MS rendered 1-bit like Windows GDI (FreeType), otherwise the built-in pixel
  font "OpenPlanet Pixel".
* Music with a built-in software MIDI synthesizer and a SoundFont of your choice.
* Hardening: damaged game files and network packets, script limits against endless recursion, 64-bit safe file
  formats, zlib 1.4.
