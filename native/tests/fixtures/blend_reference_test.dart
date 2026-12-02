// Writes blend_reference.rgba: what the engine of Voges Click 1.2 (Flutter)
// shows for each blend mode. Run from the root of the repository:
//
//   flutter test native/tests/fixtures/blend_reference_test.dart
//
// The layout of the file is in README.md, next to this one.
import 'dart:async';
import 'dart:io';
import 'dart:typed_data';
import 'dart:ui' as ui;

import 'package:flutter_test/flutter_test.dart';
import 'package:voges_click/document/layer.dart';

const _colors = [
  0x000000, 0xFFFFFF, 0x808080, 0x404040, 0xC0C0C0, 0xFF0000, 0x00FF00, //
  0x0000FF, 0xFFFF00, 0x00FFFF, 0xFF00FF, 0x2B4A6F, 0xE8C28A, 0x7A1F5C, //
  0x10E0A0, 0xF06010,
];
const _side = 16;
const _opacities = [1.0, 0.6, 0.25];

Uint8List _grid(int Function(int x, int y) colorAt) {
  final bytes = Uint8List(_side * _side * 4);
  for (var y = 0; y < _side; y++) {
    for (var x = 0; x < _side; x++) {
      final color = colorAt(x, y), at = (y * _side + x) * 4;
      bytes[at] = color >> 16;
      bytes[at + 1] = (color >> 8) & 0xFF;
      bytes[at + 2] = color & 0xFF;
      bytes[at + 3] = 0xFF;
    }
  }
  return bytes;
}

Future<ui.Image> _image(Uint8List bytes) {
  final completer = Completer<ui.Image>();
  ui.decodeImageFromPixels(
    bytes,
    _side,
    _side,
    ui.PixelFormat.rgba8888,
    completer.complete,
  );
  return completer.future;
}

void main() {
  test('writes the blend reference', () async {
    final backdropBytes = _grid((x, _) => _colors[x]);
    final sourceBytes = _grid((_, y) => _colors[y]);
    final backdrop = await _image(backdropBytes);
    final source = await _image(sourceBytes);
    final out = BytesBuilder()
      ..add(backdropBytes)
      ..add(sourceBytes);
    for (final blend in LayerBlend.values) {
      for (final opacity in _opacities) {
        final recorder = ui.PictureRecorder();
        final canvas = ui.Canvas(recorder);
        const area = ui.Rect.fromLTWH(0, 0, 16, 16);
        // as paintLayers does: the modes mix inside a layer of their own
        canvas
          ..saveLayer(area, ui.Paint())
          ..drawImage(backdrop, ui.Offset.zero, ui.Paint())
          ..drawImage(
            source,
            ui.Offset.zero,
            ui.Paint()
              ..color = ui.Color.fromRGBO(0, 0, 0, opacity)
              ..blendMode = blend.mode,
          )
          ..restore();
        final shown = await recorder.endRecording().toImage(_side, _side);
        final data = await shown.toByteData(format: ui.ImageByteFormat.rawRgba);
        out.add(data!.buffer.asUint8List());
      }
    }
    File(
      'native/tests/fixtures/blend_reference.rgba',
    ).writeAsBytesSync(out.takeBytes());
  });
}
