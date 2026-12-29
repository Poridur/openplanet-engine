# Contributing

Thank you for helping. A few rules keep the port close to the original engine and the repository clean.

* **No game content.** Never commit files of the Clonk Planet release (`.c4d`, `.c4g`, `.c4s`, `.c4f`, `.c4p`,
  installers), also not in tests, packages or CI artifacts. Tests that need data take it from a local folder.
* **Original sources** (`engine/`, `standard/`) are cp1252 with CRLF line ends. Change them byte-wise only and
  mark every changed line or block with `/* port: ... */`. Keep the RedWolf copyright headers. Details:
  [docs/PORTING.md](docs/PORTING.md).
* **New code** goes to `port/` and carries the ISC header of the project.
* **Determinism.** The simulation must give the same result on every platform (network games and replays):
  no new floating-point math in game logic, no `-ffast-math`, fixed-width types for file formats and packets.
  `tools/tests/sync_compare.py` compares two builds.
* **Pixel art stays authentic:** no smoothing or upscaling filters, integer scale factors only.
* **Third-party code:** only with a clear, compatible license; add it to [LICENSES/THIRD_PARTY.md](LICENSES/THIRD_PARTY.md).
* **Trademark:** "Clonk" is a registered trademark of Matthes Bender and is used only to say which engine this
  is a port of. The product is called OpenPlanet Engine.

Before a pull request: `ninja -C build && ctest --test-dir build`, and for engine changes the scenario smoke test
(`tools/tests/smoke_scenarios.py`, see [docs/TESTING.md](docs/TESTING.md)). Tests stay silent (`SDL_AUDIO_DRIVER=dummy`).
