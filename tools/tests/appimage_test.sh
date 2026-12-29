#!/bin/sh
# OpenPlanet Engine - start an AppImage without game data on a display of its own and check the menu is drawn.
# Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
# Usage: tools/tests/appimage_test.sh <OpenPlanet-x86_64.AppImage>   (needs Xvfb and ImageMagick identify)
set -e
APP=$(readlink -f "${1:?AppImage}")
T=$(mktemp -d); trap 'kill $XP 2>/dev/null; rm -rf "$T"' EXIT
mkdir -p "$T/data" "$T/cfg"; printf 'wait 2500\nshot menu\nwait 300\nquit\n' > "$T/menu.txt"
unset WAYLAND_DISPLAY PULSE_SERVER
Xvfb :97 -screen 0 1024x768x24 >/dev/null 2>&1 & XP=$!
sleep 2; cd "$T/data"
DISPLAY=:97 SDL_AUDIO_DRIVER=dummy OPENPLANET_DATA="$T/data" OPENPLANET_CONFIG_DIR="$T/cfg" \
	OPENPLANET_MENU_SCRIPT=@"$T/menu.txt" APPIMAGE_EXTRACT_AND_RUN=1 timeout -s KILL 20 "$APP" >/dev/null 2>&1 </dev/null || true
[ -f menu.png ] || { echo "FAIL: no picture of the menu"; exit 1; }
C=$(identify -format %k menu.png)
[ "$C" -gt 100 ] || { echo "FAIL: menu picture has only $C colours"; exit 1; }
echo "ok: AppImage without game data shows the menu ($C colours)"
