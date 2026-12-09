// Writes what Voges Click 1.2 shows for the PSD files it opens flattened
// (CMYK), through the image package it uses for them. CMYK with alpha is not
// here: the image package fails on it. Run from the root of the repository:
//
//   flutter test native/tests/fixtures/psd/flattened_by_1x_test.dart
import 'dart:io';
import 'dart:typed_data';

import 'package:flutter_test/flutter_test.dart';
import 'package:image/image.dart' as img;

const _folder = 'native/tests/fixtures/psd';

void main() {
  test('writes the pixels 1.2 shows for CMYK', () {
    for (final name in [
      'handmade_cmyk8',
      'handmade_cmyk8_rle',
      'handmade_cmyk16',
    ]) {
      final bytes = File('$_folder/$name.psd').readAsBytesSync();
      final img.Image image;
      try {
        image = img.decodeImage(bytes)!.convert(numChannels: 4);
      } catch (error) {
        fail('$name: $error');
      }
      final pixels = Uint8List(image.width * image.height * 4);
      var at = 0;
      for (final pixel in image) {
        pixels[at++] = pixel.r.toInt();
        pixels[at++] = pixel.g.toInt();
        pixels[at++] = pixel.b.toInt();
        pixels[at++] = pixel.a.toInt();
      }
      File('$_folder/${name}_by_1x.rgba').writeAsBytesSync(pixels);
    }
  });
}
