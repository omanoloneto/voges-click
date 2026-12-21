#!/usr/bin/env bash
set -euo pipefail
source_png="${1:?path to icon_macos.png}"
output="${2:?path to Click.icns}"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
iconset="$work/Click.iconset"
mkdir "$iconset"
for size in 16 32 128 256 512; do
    name="$iconset/icon_${size}x${size}"
    /usr/bin/sips -Z "$size" "$source_png" --out "$name.png" >/dev/null
    /usr/bin/sips -Z "$((size * 2))" "$source_png" --out "$name@2x.png" >/dev/null
done
/usr/bin/iconutil -c icns "$iconset" -o "$output"
