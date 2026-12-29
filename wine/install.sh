#!/bin/sh
# Clonk Planet 4.65 Freeware: Installation & Start auf macOS/Linux (via Wine)
#   ./install.sh          Installer laden, entpacken, Planet.exe entpacken, Wine-Prefix anlegen
#   ./install.sh run      Spiel starten
# Variablen: LANG_CP=de|en (Standard de), GAME_DIR, WINEPREFIX
set -eu
WINE_DIR=$(cd "$(dirname "$0")" && pwd)
ROOT=$(dirname "$WINE_DIR")
LANG_CP=${LANG_CP:-de}
GAME_DIR=${GAME_DIR:-$ROOT/game/ClonkPlanet}
export WINEPREFIX=${WINEPREFIX:-$ROOT/game/prefix}
export WINEDEBUG=${WINEDEBUG:--all} MVK_CONFIG_LOG_LEVEL=${MVK_CONFIG_LOG_LEVEL:-0}

if [ "${1:-}" = run ]; then
    cd "$GAME_DIR" && exec wine Planet.exe
fi

command -v wine >/dev/null || { echo "Wine fehlt (macOS: brew install --cask wine-stable)"; exit 1; }
case $LANG_CP in de) SETUP=cp465_free.exe ;; en) SETUP=cp465us_free.exe ;; *) echo "LANG_CP=de|en"; exit 1 ;; esac

mkdir -p "$ROOT/downloads"
[ -f "$ROOT/downloads/$SETUP" ] || curl -fL -o "$ROOT/downloads/$SETUP" "http://www.clonkx.de/planet/$SETUP"

python3 -I "$ROOT/tools/extract_installer.py" "$ROOT/downloads/$SETUP" "$GAME_DIR"

VENV=$ROOT/work/venv
[ -x "$VENV/bin/python" ] || { python3 -m venv "$VENV" && "$VENV/bin/pip" install -q unicorn pefile; }
"$VENV/bin/python" -I "$WINE_DIR/unaspack.py" "$GAME_DIR/Planet.exe" "$GAME_DIR/Planet.unpacked.exe"
mv "$GAME_DIR/Planet.exe" "$GAME_DIR/Planet.aspack.exe"
mv "$GAME_DIR/Planet.unpacked.exe" "$GAME_DIR/Planet.exe"

wineboot -i >/dev/null 2>&1 || true
wineserver -w
wine regedit /S "$WINE_DIR/freeware.reg"
wineserver -w
echo "Fertig. Start mit: wine/install.sh run"
