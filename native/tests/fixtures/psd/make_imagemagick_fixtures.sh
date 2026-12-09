#!/bin/sh
# Writes the PSD files that ImageMagick saves, and the pixels each layer must
# have, for tst_psd_reader. Run from this folder: ./make_imagemagick_fixtures.sh
set -eu
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

# every pixel of its own color, so that ImageMagick keeps the file in RGB, not indexed
magick -size 12x8 xc: -channel R -fx 'i/11' -channel G -fx 'j/7' -channel B -fx '(i*j)/77' \
    +channel -type TrueColor -depth 8 "$work/rgb.png"
magick -size 12x8 xc: -fx '(i+j*12)/95' -colorspace Gray -type Grayscale -depth 8 "$work/gray.png"
magick -size 5x4 xc:'rgba(255,0,0,0.5)' -depth 8 "$work/dot.png"

magick "$work/rgb.png" -type TrueColor -depth 8 -compress RLE imagemagick_rgb8_rle.psd
magick "$work/rgb.png" -type TrueColor -depth 8 -compress Zip imagemagick_rgb8_zip.psd
magick "$work/rgb.png" -type TrueColor -depth 16 -compress RLE imagemagick_rgb16_rle.psd
magick "$work/rgb.png" -type TrueColor -depth 16 -compress Zip imagemagick_rgb16_zip.psd
magick "$work/gray.png" -type Grayscale -depth 8 -compress RLE imagemagick_gray8.psd
# a picture with two layers: the first image is the finished picture
magick "$work/rgb.png" "$work/dot.png" -geometry +6+3 -composite "$work/merged.png"
magick "$work/merged.png" \( "$work/rgb.png" -repage +0+0 -set label Ground \) \
    \( "$work/dot.png" -repage +6+3 -set label Dot \) \
    -type TrueColorAlpha -depth 8 -compress RLE imagemagick_layers.psd

magick "$work/rgb.png" -depth 8 rgba:imagemagick_rgb.rgba
magick "$work/gray.png" -depth 8 -colorspace sRGB rgba:imagemagick_gray.rgba
magick "$work/dot.png" -depth 8 rgba:imagemagick_dot.rgba

# CMYK, which 1.2 opens flattened through the image package; what it shows
# for these files is written by flattened_by_1x_test.dart. They are made here
# by hand, holding only the finished picture after an empty layer section:
# the CMYK layers ImageMagick saves have no alpha channel, which the image
# package cannot read. Lab is not here: 1.2 never opened it.
python3 - <<'PY'
import struct

WIDTH, HEIGHT = 12, 8
CMYK = 4

def plane(value):
    return [value(x, y) for y in range(HEIGHT) for x in range(WIDTH)]

def write(name, depth, compression, planes):
    sample = (lambda v: struct.pack('>H', v * 257)) if depth == 16 else (lambda v: bytes([v]))
    if compression == 0:
        data = b''.join(sample(v) for p in planes for v in p)
    else:
        # PackBits with only literal blocks: every row fits in one
        rows = []
        for p in planes:
            for y in range(HEIGHT):
                row = b''.join(sample(v) for v in p[y * WIDTH:(y + 1) * WIDTH])
                rows.append(bytes([len(row) - 1]) + row)
        data = b''.join(struct.pack('>H', len(r)) for r in rows) + b''.join(rows)
    header = b'8BPS' + struct.pack('>H', 1) + bytes(6) \
        + struct.pack('>HIIHH', len(planes), HEIGHT, WIDTH, depth, CMYK)
    layers = struct.pack('>I', 8) + struct.pack('>II', 0, 0)
    open(name, 'wb').write(header + struct.pack('>II', 0, 0) + layers
                           + struct.pack('>H', compression) + data)

# CMYK keeps the ink inverted: 255 is no ink
cmyk = [plane(lambda x, y: 255 - x * 20), plane(lambda x, y: 255 - y * 30),
        plane(lambda x, y: x * 20), plane(lambda x, y: 255 - (x + y) * 8)]
alpha = plane(lambda x, y: 255 if x < 6 else 128)

write('handmade_cmyk8.psd', 8, 0, cmyk)
write('handmade_cmyk8_rle.psd', 8, 1, cmyk)
write('handmade_cmyk16.psd', 16, 0, cmyk)
write('handmade_cmyk8_alpha.psd', 8, 1, cmyk + [alpha])
PY
