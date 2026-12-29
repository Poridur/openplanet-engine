#!/bin/sh
# OpenPlanet Engine - build an AppImage (no game data inside; the game asks for it on first start).
# Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
#
# Usage: tools/make_appimage.sh <build dir> <output dir>
#   <build dir>   configured with -DOPENPLANET_BUNDLE_SDL=ON (SDL3 is installed next to the program)
#   APPIMAGETOOL  path of appimagetool (default: appimagetool from PATH)
set -e
BUILD=${1:?build dir}; OUT=${2:?output dir}
TOOL=${APPIMAGETOOL:-appimagetool}
mkdir -p "$OUT"; APPDIR=$(cd "$OUT" && pwd)/OpenPlanet.AppDir
rm -rf "$APPDIR"
cmake --install "$BUILD" --prefix "$APPDIR/usr" >/dev/null
cp "$APPDIR/usr/share/applications/org.openplanet.engine.desktop" "$APPDIR/openplanet.desktop"
cp "$APPDIR/usr/share/icons/hicolor/256x256/apps/openplanet.png" "$APPDIR/openplanet.png"
cat > "$APPDIR/AppRun" <<'R'
#!/bin/sh
HERE=$(dirname "$(readlink -f "$0")")
exec "$HERE/usr/bin/openplanet" "$@"
R
chmod +x "$APPDIR/AppRun"
# never ship game data, Windows programs or the system font
if find "$APPDIR" \( -iname '*.exe' -o -iname '*.c4g' -o -iname '*.c4f' -o -iname '*.c4d' -o -iname 'comic*' \) | grep -q .; then
	echo "forbidden file in the AppDir" >&2; exit 1
fi
ARCH=x86_64 "$TOOL" --appimage-extract-and-run "$APPDIR" "$OUT/OpenPlanet-x86_64.AppImage" >/dev/null 2>&1 \
	|| ARCH=x86_64 "$TOOL" "$APPDIR" "$OUT/OpenPlanet-x86_64.AppImage"
echo "$OUT/OpenPlanet-x86_64.AppImage"
