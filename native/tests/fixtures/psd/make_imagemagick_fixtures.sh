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
