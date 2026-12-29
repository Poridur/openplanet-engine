# Wine variant (original Planet.exe under Wine)

Goal: make Clonk Planet 4.65 (freeware, RedWolf Design) run on macOS, Linux and Windows.
The game files are **not** included; they are downloaded from the official freeware mirror.

## Quick start (macOS / Linux)

```sh
brew install --cask wine-stable   # macOS; Linux: Wine from the distribution
wine/install.sh                      # LANG_CP=en wine/install.sh for the English version
wine/install.sh run
```

## What the patch does

| Problem | Solution |
|---|---|
| The installer is a custom RedWolf/GK setup and needs Windows | `tools/extract_installer.py` unpacks it independent of the platform (MD5-checked) |
| `Planet.exe` is packed with ASPack; the stub crashes immediately under Wine (new WoW64 mode, e.g. macOS) | `wine/unaspack.py` unpacks it by CPU emulation (Unicorn) and rebuilds the import table |
| The freeware code has to be entered | `wine/freeware.reg` (name "Freeware Player", code 3400356577, officially released) |

## Status

- [x] Unpack installer (DE + EN)
- [x] Unpack Planet.exe, starts under Wine 11 / macOS arm64 up to the main menu
- [ ] Test a game round (DirectDraw 8-bit, sound, music)
- [ ] Test Linux
- [ ] Test Windows 10/11
- [ ] macOS app bundle

`wine/debugtools/` contains small debug helpers (window list, clicks) for tests under Wine.
