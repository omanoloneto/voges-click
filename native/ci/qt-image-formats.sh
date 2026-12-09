#!/bin/sh
# Compiles Qt Image Formats with the libtiff and libwebp that come inside it and
# installs the plugins into a Qt for Linux.
#
#   ci/qt-image-formats.sh <Qt folder, e.g. ~/Qt/6.10.3/gcc_64> <Qt version>
#
# O Qt oficial para Linux liga o plugin de TIFF na libtiff.so.5 do sistema, que
# o Ubuntu 24.04 e o Debian 13 não têm mais: sem isto, TIFF não abre.
set -eu

qt="$1"
version="$2"
# o checksum que o Qt publica ao lado do arquivo; versão nova pede o dela
case "$version" in
6.10.3) sha256=84605dd91037482b5b7c7ecc5c27aee8acc1cd7f1fe77bc564777ddf365d7d28 ;;
*) echo "no checksum for Qt Image Formats $version" >&2; exit 1 ;;
esac

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
archive="qtimageformats-everywhere-src-$version.tar.xz"
series=$(echo "$version" | cut -d. -f1-2)
curl -sSfL -o "$work/$archive" \
    "https://download.qt.io/official_releases/qt/$series/$version/submodules/$archive"
echo "$sha256  $work/$archive" | sha256sum -c -
tar -xf "$work/$archive" -C "$work"

"$qt/bin/qt-cmake" -S "$work/qtimageformats-everywhere-src-$version" -B "$work/build" -G Ninja \
    -DFEATURE_system_tiff=OFF -DFEATURE_system_webp=OFF
cmake --build "$work/build"
cmake --install "$work/build"
