# Audio (sound and music)

* Effects: `standard/src/DSoundX.cpp` (DirectSound API, callable unchanged) -> software mixer
  `port/src/PlatformAudio.cpp` (SDL3 `SDL_AudioStream`, 44.1 kHz float stereo; WAV 8/16 bit,
  mono/stereo, any sample rate is converted on load via `SDL_ConvertAudioSamples`).
* Music: `standard/src/Midi.cpp` -> TinySoundFont/TinyMidiLoader (`port/third_party/tinysoundfont`).
  Songs are played directly from the group in memory (no temp file).
* Song end: `PostMessage(hwnd, MM_MCINOTIFY, MCI_NOTIFY_SUCCESSFUL, 0)` from the audio thread,
  plus polling in `C4MusicSystem::Execute` (`MidiEnded()`).
* Start menu: plays `Frontend.mid` from `Music.c4g` in a loop (`FeMenu::UpdateMenuMusic`), follows the
  Music option; it opens the audio device itself and closes it again before a round starts.
* Test without an audio device: `ninja -C build audio_test`, then
  `build/audio_test effect.wav song.mid soundfont.sf2 out.wav` (test data via `tools/c4group_extract.py`).

## SoundFont (not in the repository)
Without a SoundFont, music is off (effects still work). Search order: `PlatformMidiSetSoundFont()`,
environment variable `OPENPLANET_SOUNDFONT`, then `soundfont.sf2` / `GeneralUser-GS.sf2` in the
SDL pref path (`SDL_GetPrefPath("OpenPlanet","OpenPlanetEngine")`), program directory, current directory.

Recommendation: **GeneralUser GS 2.0.3** (S. Christian Collins), approx. 32 MB,
https://github.com/mrbumpy409/GeneralUser-GS (file `GeneralUser-GS.sf2`).
License "GeneralUser GS License v2.0": free to use, including commercially, redistribution/modification allowed,
the license text must be included; the author describes the origin of the samples as not 100% certain.
Alternatives: FluidR3_GM (MIT, 141 MB, too large), TimGM6mb (GPL, unsuitable).
The repository does not ship the file; it is an optional download (include the license text when redistributing).
The start menu downloads it on request from the author's repository, pinned to commit 9704918 (v2.0.3,
32319396 bytes, SHA-256 in `PortMusicSoundFont()`, port/src/InstallerDownload.cpp), into the SDL pref path.
HTTPS goes through the system: port/include/PlatformHttps.h. `build/download_test --net <dir>` tests it for real.

## Third-party (for LICENSES/THIRD_PARTY.md)
| TinySoundFont tsf.h, TinyMidiLoader tml.h | master (2023) | MIT, (c) Bernhard Schelling | https://github.com/schellingb/TinySoundFont | port/third_party/tinysoundfont/ |
| GeneralUser GS (optional download, NOT in repo) | 2.0.3 | GeneralUser GS License v2.0 | https://github.com/mrbumpy409/GeneralUser-GS | - |
