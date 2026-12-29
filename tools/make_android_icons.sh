#!/bin/sh
# Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
# Generates the Android launcher icons (android/app/src/main/res/mipmap-*) from
# port/res/openplanet-512.png. macOS only (sips). Usage: tools/make_android_icons.sh
set -e
cd "$(dirname "$0")/.."
src=port/res/openplanet-512.png
for d in mdpi:48 hdpi:72 xhdpi:96 xxhdpi:144 xxxhdpi:192; do
  dir=android/app/src/main/res/mipmap-${d%%:*}
  mkdir -p "$dir"
  sips -z "${d##*:}" "${d##*:}" "$src" --out "$dir/ic_launcher.png" >/dev/null
done
