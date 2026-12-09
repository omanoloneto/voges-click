#!/bin/sh
# Writes the same small picture in every format the app opens, and the pixels
# it must open with, for tst_image_files. Run from this folder: ./make_fixtures.sh
set -eu
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

# 6 × 4, every pixel of its own color, the top right corner see-through
magick -size 6x4 xc: -channel R -fx 'i/5' -channel G -fx 'j/3' -channel B -fx '0.5' +channel \
    -alpha set -channel A -fx 'i>3 && j<1 ? 0.25 : 1' +channel -depth 8 "$work/picture.png"

magick "$work/picture.png" -depth 8 rgba:picture.rgba
magick "$work/picture.png" picture.png
# TGA in the kinds programs save: true color, with a palette, gray, each with
# and without RLE; rows from the bottom, as ImageMagick writes them, and one
# file turned to rows from the top
magick "$work/picture.png" -type TrueColorAlpha -compress None picture.tga
magick "$work/picture.png" -type TrueColorAlpha -compress RLE tga_rle.tga
magick "$work/picture.png" -alpha off -type Palette -compress None tga_palette.tga
magick "$work/picture.png" -alpha off -type Palette -compress RLE tga_palette_rle.tga
magick "$work/picture.png" -alpha off -colorspace Gray -type Grayscale -compress None tga_gray.tga
magick "$work/picture.png" -alpha off -colorspace Gray -type Grayscale -compress RLE tga_gray_rle.tga
magick "$work/picture.png" -alpha off -colorspace Gray -depth 8 -colorspace sRGB rgba:gray.rgba
python3 - picture.tga tga_bottom_up.tga <<'PY'
import sys
data = bytearray(open(sys.argv[1], 'rb').read())
width, height = data[12] | data[13] << 8, data[14] | data[15] << 8
row = width * 4
pixels = data[18:18 + row * height]
rows = [pixels[y * row:(y + 1) * row] for y in range(height)]
data[18:18 + row * height] = b''.join(reversed(rows))
data[17] &= ~0x20 & 0xFF
open(sys.argv[2], 'wb').write(bytes(data))
PY
magick "$work/picture.png" -compress LZW picture.tiff
magick "$work/picture.png" -define webp:lossless=true picture.webp
magick "$work/picture.png" -type TrueColorAlpha -depth 8 picture.ico
# without transparency, for the formats that do not keep it
magick "$work/picture.png" -alpha off -depth 8 rgba:opaque.rgba
magick "$work/picture.png" -alpha off -type TrueColor bmp3:picture.bmp
# a photo taken with the camera turned: the pixels lie on their side and the
# EXIF says to turn them right (Orientation 6); it must open upright, 6 × 4.
# ImageMagick only writes the tag into an EXIF block that exists, so the block
# goes in by hand, right after the start of the file.
magick "$work/picture.png" -alpha off -rotate -90 -quality 100 -sampling-factor 1x1 "$work/turned.jpg"
python3 - "$work/turned.jpg" turned.jpg <<'PY'
import struct, sys
jpeg = open(sys.argv[1], 'rb').read()
tiff = b'MM\x00\x2a' + struct.pack('>I', 8) + struct.pack('>H', 1) \
    + struct.pack('>HHIHH', 0x0112, 3, 1, 6, 0) + struct.pack('>I', 0)
exif = b'Exif\x00\x00' + tiff
open(sys.argv[2], 'wb').write(jpeg[:2] + b'\xff\xe1' + struct.pack('>H', len(exif) + 2) + exif + jpeg[2:])
PY
# GIF keeps one color as see-through, not a quarter: it gets the opaque picture
magick "$work/picture.png" -alpha off picture.gif
