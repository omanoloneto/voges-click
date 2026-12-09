// Writes the PSD files that Voges Click 1.2 saves, for tst_psd. Run from the
// root of the repository:
//
//   flutter test native/tests/fixtures/psd/written_by_1x_test.dart
//
// The pictures are the ones of test/psd_test.dart; tst_psd builds the same
// ones and checks that 2.0 reads these files and writes the same bytes.
import 'dart:io';
import 'dart:typed_data';

import 'package:flutter_test/flutter_test.dart';
import 'package:voges_click/painting/psd_writer.dart';
import 'package:voges_click/painting/rgba_image.dart';

RgbaImage _filled(int width, int height, int Function(int x, int y) argb) {
  final image = RgbaImage(width, height);
  for (var y = 0; y < height; y++) {
    for (var x = 0; x < width; x++) {
      final color = argb(x, y), i = (y * width + x) * 4;
      image.pixels[i] = color >> 16 & 0xFF;
      image.pixels[i + 1] = color >> 8 & 0xFF;
      image.pixels[i + 2] = color & 0xFF;
      image.pixels[i + 3] = color >> 24 & 0xFF;
    }
  }
  return image;
}

PsdLayerSource _plain(String name, RgbaImage image) => PsdLayerSource(
  name: name,
  left: 0,
  top: 0,
  image: image,
  opacity: 255,
  blendKey: 'norm',
  visible: true,
);

void _write(String name, Uint8List bytes) =>
    File('native/tests/fixtures/psd/$name').writeAsBytesSync(bytes);

void main() {
  test('writes the PSD files of 1.2', () {
    final background = _filled(
      40,
      30,
      (x, y) => 0xFF000000 | (x * 6) << 16 | (y * 8) << 8 | 0x40,
    );
    final dot = _filled(
      10,
      10,
      (x, y) => x >= 2 && x < 8 && y >= 3 && y < 9 ? 0x80FF0000 : 0,
    );
    _write(
      'written_by_1x_sample.psd',
      writePsd(background, [
        _plain('Background', background),
        PsdLayerSource(
          name: 'Ação ✓',
          left: 25,
          top: -4,
          image: dot,
          opacity: 128,
          blendKey: 'mul ',
          visible: false,
        ),
      ]),
    );

    final paper = _filled(8, 8, (x, y) => 0xFFFFFFFF);
    _write(
      'written_by_1x_empty_layer.psd',
      writePsd(paper, [
        _plain('Paper', paper),
        _plain('Empty', RgbaImage(8, 8)),
      ]),
    );

    // a picture that lets the white of the page through: the merged image
    // takes a fourth channel and the count of layers turns negative
    final glass = _filled(6, 4, (x, y) => x < 3 ? 0xFF2050A0 : 0x40FFFFFF);
    _write(
      'written_by_1x_transparent.psd',
      writePsd(glass, [_plain('Glass', glass)]),
    );
  });
}
