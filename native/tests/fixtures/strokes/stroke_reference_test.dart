// Writes what the engine of Voges Click 1.2 paints for the pencil, the brush
// and the eraser, for tst_pen_stroke. Run from the root of the repository:
//
//   flutter test native/tests/fixtures/strokes/stroke_reference_test.dart
//
// Each case is one file of straight RGBA, side × side pixels; the cases are
// listed in README.md next to this file, and tst_pen_stroke draws the same.
import 'dart:io';
import 'dart:ui' as ui;

import 'package:flutter/painting.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:voges_click/canvas/marks.dart';

const _wavy = [Offset(10, 12), Offset(80, 30), Offset(40, 85), Offset(90, 90)];

typedef _Case = ({
  String name,
  int side,
  PenKind kind,
  int color,
  double width,
  double hardness,
  List<Offset> points,
  int? under,
});

const List<_Case> _cases = [
  (
    name: 'pencil_1',
    side: 100,
    kind: PenKind.pencil,
    color: 0xFFE02020,
    width: 1,
    hardness: 1,
    points: _wavy,
    under: null,
  ),
  (
    name: 'pencil_12',
    side: 100,
    kind: PenKind.pencil,
    color: 0xFFE02020,
    width: 12,
    hardness: 1,
    points: _wavy,
    under: null,
  ),
  (
    name: 'pencil_dot_2',
    side: 100,
    kind: PenKind.pencil,
    color: 0xFFE02020,
    width: 2,
    hardness: 1,
    points: [Offset(30.4, 40.6)],
    under: null,
  ),
  (
    name: 'brush_12_hard',
    side: 100,
    kind: PenKind.brush,
    color: 0xFFE02020,
    width: 12,
    hardness: 1,
    points: _wavy,
    under: null,
  ),
  (
    name: 'brush_24_half',
    side: 100,
    kind: PenKind.brush,
    color: 0xFF2040E0,
    width: 24,
    hardness: 0.5,
    points: _wavy,
    under: null,
  ),
  (
    name: 'brush_24_soft',
    side: 100,
    kind: PenKind.brush,
    color: 0xFF2040E0,
    width: 24,
    hardness: 0,
    points: _wavy,
    under: null,
  ),
  (
    name: 'brush_40_soft_faint',
    side: 100,
    kind: PenKind.brush,
    color: 0x8020A040,
    width: 40,
    hardness: 0,
    points: _wavy,
    under: null,
  ),
  (
    name: 'brush_dot_20',
    side: 100,
    kind: PenKind.brush,
    color: 0xFF202020,
    width: 20,
    hardness: 0.3,
    points: [Offset(50, 50)],
    under: null,
  ),
  (
    name: 'brush_160_soft',
    side: 320,
    kind: PenKind.brush,
    color: 0xFFE0A020,
    width: 160,
    hardness: 0,
    points: [Offset(60, 160), Offset(260, 170)],
    under: null,
  ),
  (
    name: 'eraser_20_half',
    side: 100,
    kind: PenKind.eraser,
    color: 0xFF000000,
    width: 20,
    hardness: 0.5,
    points: _wavy,
    under: 0xFF3060C0,
  ),
];

void main() {
  test('writes the stroke references', () async {
    for (final c in _cases) {
      final mark = PenMark(
        c.kind,
        Color(c.color),
        c.width,
        c.hardness,
        c.points.first,
      );
      c.points.skip(1).forEach(mark.add);
      final recorder = ui.PictureRecorder();
      final canvas = Canvas(recorder);
      final area = Rect.fromLTWH(0, 0, c.side.toDouble(), c.side.toDouble());
      // como o 1.x pinta na camada: os pixels dela primeiro, a marca por cima
      canvas.saveLayer(area, Paint());
      if (c.under != null) {
        canvas.drawRect(area, Paint()..color = Color(c.under!));
      }
      mark.paint(canvas);
      canvas.restore();
      final image = await recorder.endRecording().toImage(c.side, c.side);
      final data = await image.toByteData(
        format: ui.ImageByteFormat.rawStraightRgba,
      );
      File(
        'native/tests/fixtures/strokes/${c.name}.rgba',
      ).writeAsBytesSync(data!.buffer.asUint8List());
    }
  });
}
