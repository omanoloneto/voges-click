# Test fixtures

Each file used by a test, and where it came from.

| File | What it is | Where it came from |
| --- | --- | --- |
| `blend_reference.rgba` | What Voges Click 1.2 shows for each of the 17 blend modes. Raw RGBA, 8 bits per channel, in pictures of 16 × 16 pixels one after the other: the backdrop (one of 16 opaque colors per column), the layer (the same 16 colors, one per row), then for each blend mode in the order of `BlendMode` the result with the layer at 100 %, 60 % and 25 % opacity. | Written by `blend_reference_test.dart`, which draws with the engine of 1.2 the way its compositor does. Flutter 3.41.6, on 2026-12-02. To write it again, from the root of the repository: `flutter test native/tests/fixtures/blend_reference_test.dart` |
