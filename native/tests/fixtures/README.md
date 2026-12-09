# Test fixtures

Each file used by a test, and where it came from.

| File | What it is | Where it came from |
| --- | --- | --- |
| `blend_reference.rgba` | What Voges Click 1.2 shows for each of the 17 blend modes. Raw RGBA, 8 bits per channel, in pictures of 16 × 16 pixels one after the other: the backdrop (one of 16 opaque colors per column), the layer (the same 16 colors, one per row), then for each blend mode in the order of `BlendMode` the result with the layer at 100 %, 60 % and 25 % opacity. | Written by `blend_reference_test.dart`, which draws with the engine of 1.2 the way its compositor does. Flutter 3.41.6, on 2026-12-02. To write it again, from the root of the repository: `flutter test native/tests/fixtures/blend_reference_test.dart` |
| `psd/written_by_1x_*.psd` | What Voges Click 1.2 saves for three pictures: two layers (one moved, hidden, at 50 % in Multiply, with a name outside ASCII), a layer with nothing in it, and a picture that lets the page through. 2.0 must open them and write the same bytes. | Written by `psd/written_by_1x_test.dart` with the PSD writer of 1.2, Flutter 3.41.6, on 2026-12-08: `flutter test native/tests/fixtures/psd/written_by_1x_test.dart` |
| `psd/imagemagick_*.psd`, `psd/imagemagick_*.rgba` | PSD files saved the ways 1.2 does not save: ZIP with and without prediction, 16 bits, grayscale, layers with transparency. The `.rgba` files are the raw pixels each layer must have. | Written by `psd/make_imagemagick_fixtures.sh` with ImageMagick 7.1.2-30, on 2026-12-08 |
| `images/*` | One picture of 6 × 4 with a see-through corner, in every format the app opens: PNG, BMP, GIF, ICO, TIFF, WebP, a JPEG taken with the camera turned (EXIF orientation 6), and TGA in seven kinds (true color, palette and gray, with and without RLE, rows from the top and from the bottom). The `.rgba` files are the raw pixels each must open with. | Written by `images/make_fixtures.sh` with ImageMagick 7.1.2-30 and Python 3, on 2026-12-08 |
