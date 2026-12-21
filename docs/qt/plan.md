# Rewriting Voges Click in C++ and Qt

Voges Click 1.x is a Flutter app. It works, and after the work in [performance.md](../performance.md) it paints at the pace of the display on an 8192 × 8192 picture with 24 layers. It still does not feel like a desktop image editor: the window, menus, panels and dialogs are drawn by Flutter instead of the system, every pixel operation runs in Dart, and pen pressure, docking panels and native menus would all have to be built by hand.

Version 2.0 is the same editor written in C++ with Qt 6. This page is the plan: the decisions, what must not change for the people who already use it, the milestones and what ends each one. The rules for the code itself are in [engineering-rules.md](engineering-rules.md).

## Goals

1. **Feel native on the three systems.** System menus (including the macOS menu bar), docking panels, the system's file dialogs, its shortcuts and its high-DPI handling.
2. **Be faster than 1.2 everywhere it is measured**, starting with the steps of [performance.md](../performance.md), and also on the low-end Intel Chromebooks of the Escola Celita fleet, not only on an M1 Pro.
3. **Lose nothing.** Everything 1.2.1 does, 2.0 does, and files saved by one open in the other.
4. **Code that stays easy to change** as the [roadmap](../roadmap.md) grows: layers that depend in one direction, tests on every rule, and tools that keep it that way without anyone having to remember.

Not a goal: new features. Until 2.0 ships, the roadmap waits; 1.x only gets bug fixes.

## Decisions

Each decision says what was chosen and why. Changing one means editing this section first.

| # | Decision | Why |
| --- | --- | --- |
| D1 | **C++23 and Qt 6 Widgets**, Qt 6.8 LTS or newer | Widgets is the toolkit of the desktop editors that feel at home on each system (Krita is Qt). Docks, toolbars, native menus, model/view and `QTabletEvent` for pen pressure and tilt come with it. C++23 only as far as the three compilers in CI agree (`std::expected`, `std::to_underlying`, `std::span`); CI is the judge. |
| D2 | **Same repository, in `native/`**, next to the Flutter app until 2.0 | The tests, the benchmark, the release workflow and the history stay in one place, and the Dart tests can be read as the specification while porting. At the switch, the Flutter folders are deleted and `native/` stays where it is. |
| D3 | **Qt ships inside the package on all three systems**, including the Linux `.deb` | One Qt version everywhere, no distribution matrix. Debian 12 and Ubuntu 24.04 carry Qt 6.4, too old for D5. This is what the `.deb` already does with the Flutter engine. |
| D4 | **The canvas draws on the GPU through `QRhiWidget`** (Qt 6.7+), behind one adapter class | Metal on macOS, Direct3D on Windows, OpenGL or Vulkan on Linux, from one code path. `QRhi` has a weaker compatibility promise than the rest of Qt, so only the canvas adapter may include it. |
| D5 | **Layers are stored as tiles of 256 × 256 straight RGBA, 8 bits per channel**; the compositor also gives straight RGBA, and the canvas adapter premultiplies what goes to the display | Straight alpha loses nothing when a pixel is erased to nearly transparent and painted back, and matches PSD. Premultiplied is what the GPU blends. The pixel type is one alias, so 16 and 32 bits (roadmap phase 5) change one place. Changed on 2026-12-02: the compositor was going to give premultiplied tiles, but flattening, merging down and saving need straight pixels, and a see-through layer alone must come out with its exact color. |
| D6 | **The updater stays the shared Voges Updater app**, launched as a separate program on all three systems | The whole suite updates from one place, with the Ed25519-signed `SHA256SUMS.txt` it already checks. Click itself only reads the latest version number. The three packages embed separate executables built from the same pinned `voges-word` package. Click supplies the Windows and Linux entry point in a clean build directory. |
| D7 | **Qt Linguist for the interface languages** (English, Portuguese, Spanish), with the system language by default and the choice in the File menu, as now | The standard Qt path: `lupdate` finds the strings, `.ts` files are reviewed like code. |
| D8 | **Qt Test for every test**; the domain and application tests compile without linking Qt into the code under test | One framework, the one the Qt community uses, and the layering stays honest (see the rules). |
| D9 | **Version 2.0.0**, released with the same names and identities as 1.x (below) | People on 1.2 get 2.0 through the updater they already have. |
| D10 | **zlib 1.3.1, vendored in `native/third_party/zlib`**, only the part that decompresses (added on 2026-12-08) | PSD files keep channels as ZIP, mostly at 16 bits. Qt does not export its copy of zlib on every system, and the system zlib does not exist on Windows. Decompressing straight into a buffer of the layer's size is also what keeps a malicious file from unpacking into gigabytes. |

## What must not change

A 1.x installation updates to 2.0 in place, and nothing a person set up is lost. Before 2.0 ships, each line below is checked on a real machine of that system.

| What | Value to keep |
| --- | --- |
| macOS bundle identifier | `com.omanoloneto.vogesClick`, sandboxed, with Voges Updater in `Contents/Helpers` |
| Windows installer | Inno Setup `AppId` `{00510662-5D67-44D0-A644-09B03720C65D}`, per-user install without administrator rights, the same "Open with" registration that never takes over as the default program |
| Linux package | name `voges-click`, desktop file `com.omanoloneto.voges_click.desktop` |
| Release assets | `VogesClick-macos.dmg`, `VogesClick-windows-setup.exe`, `voges-click-linux-amd64.deb`, `SHA256SUMS.txt` and `SHA256SUMS.txt.sig` with the same signing key |
| Files | every format 1.2.1 opens and saves; a `.psd` saved by 1.2.1 opens in 2.0 with the same pixels, and the other way round |
| Settings | the chosen interface language, read once from the 1.x preferences and written to `QSettings` |
| Privacy | nothing is sent anywhere except the request for the latest version number |

## Architecture in one picture

```
            app (main.cpp: wires everything, nothing else)
             │
     ┌───────┴────────┐
     ui               infrastructure
  (Qt Widgets)     (Qt Gui, Network: files, PSD, clipboard,
     │              settings, update check, GPU canvas)
     └───────┬────────┘
        application
   (use cases, commands, undo, ports)
             │
          domain
 (document, layers, tiles, blending, selection,
  flood fill, transforms: plain C++, no Qt)
```

Arrows point to what a layer may use; nothing points up. Each box is a CMake library, so a forbidden include is a compile error, not a review comment. The details are in [engineering-rules.md](engineering-rules.md#architecture).

## Milestones

Each milestone ends when all of its exit criteria hold, in CI where they can be. Work starts on the next one only then; M3 can stop the whole rewrite.

### M0: skeleton

- `native/` with `CMakeLists.txt`, `CMakePresets.json` (debug, release, asan for each system) and the five libraries of the picture above, empty.
- `.clang-format`, `.clang-tidy` and the clazy checks of the rules; warnings are errors.
- A CI workflow that builds and tests on Windows, macOS and Linux, plus a Linux job with AddressSanitizer and UndefinedBehaviorSanitizer.
- An empty main window with a menu bar, in the three languages.

**Exit:** CI is green on the three systems; a test proves that a domain file including a Qt header does not compile.

Done on 2026-12-01, in [#12](https://github.com/omanoloneto/voges-click/pull/12). CI pins Qt 6.10.3: the open-source 6.8 line ended at 6.8.3, which does not link against the current macOS SDK, and the installer tool used in CI does not find 6.11 for Windows yet.

### M1: the engine

- Tiles, tiled image, layer, document, the 17 blend modes, opacity, the compositor for a dirty region, flood fill, color matrices, opaque bounds, free transform math.
- Undo and redo as whole pictures kept one per step, as in 1.2: the steps share the tiles they did not change, so a step costs only the tiles the current picture no longer shows. The same memory budget as 1.2.
- Each Dart test of these parts (`tiled_image_test`, `history_test`, `color_matrix_test`, `flood_fill_test`, `opaque_bounds_test`, `free_transform_test`) ported first, then the code that passes it. Reference images for each blend mode, compared with a tolerance of one step per channel.
- A headless benchmark: composite the 8192 × 8192, 24-layer picture of `benchmark/large_picture.dart` and repaint a 400 px brush dab.

**Exit:** ported tests pass; the benchmark runs in CI and its numbers are written in `docs/qt/benchmarks.md`.

Done on 2026-12-02, in [#13](https://github.com/omanoloneto/voges-click/pull/13) to [#18](https://github.com/omanoloneto/voges-click/pull/18). The numbers are in [benchmarks.md](benchmarks.md). Three things turned out different from what was written:

- The reference images of the blend modes come from the engine of 1.2 itself. Sixteen modes match it within one step per channel; Normal is within two, because Skia does that one in 8 bits and is itself up to two steps from the exact value, which 2.0 keeps.
- Two tests of `tiled_image_test` were not ported: they are about settling a tile on the graphics card, which the domain does not have.
- ThreadSanitizer on the compositor and history tests waits for the first thread: the domain and the application have none, and the thread pool comes with the canvas in M3.

### M2: files

- PSD reader and writer (layers, opacity, blend modes, visibility, names), ported from `psd_reader.dart` and `psd_writer.dart` with `psd_test` first.
- PNG, JPEG, BMP, GIF, WebP, TIFF, TGA and ICO through `QImageReader` and `QImageWriter` (Qt Image Formats for WebP, TIFF and TGA).
- A fuzz target for the PSD reader (libFuzzer, Linux), run in CI for a fixed time on every pull request and longer every night.
- A folder of real `.psd` files saved by Photoshop, GIMP, Photopea, Krita and Affinity (roadmap phase 0, item 2), each opened in a test. The folder stays outside the repository, which is public: the files are the work of whoever saved them. `tst_real_psd` reads it from `CLICK_REAL_PSD_DIR`.

**Exit:** every file of 1.2.1's tests and of the real-file folder opens with the expected pixels; a picture saved by 2.0 opens in 1.2.1 and in Photopea; one hour of fuzzing without a crash or a sanitizer report.

In progress since 2026-12-08, in [#19](https://github.com/omanoloneto/voges-click/pull/19) to [#23](https://github.com/omanoloneto/voges-click/pull/23):

- Done:
  - the PSD reader and writer;
  - CMYK opened flattened, as 1.x did;
  - the formats of Qt, with a TGA reader of its own, because the one of Qt opens one kind of TGA only;
  - the fuzz targets;
  - the files of 1.2.1's tests and those saved by 1.2.1 open with the pixels 1.x shows;
  - what 2.0 saves is byte for byte what 1.2.1 saves, so 1.2.1 opens it;
  - one hour of fuzzing the PSD reader on a Mac: 1.48 million inputs, no crash.
- Open:
  - a PSD saved by 2.0 opened in Photopea, by hand;
  - the real-file folder: two files saved by Photoshop so far, none from GIMP, Photopea, Krita or Affinity;
  - the first nightly hour of fuzzing in CI, which starts once this is on `main`.
- Not ported, because 1.2.1 does not open them either: Lab, 32 bits and PSB.

### M3: canvas go/no-go

- The canvas adapter on `QRhiWidget`: tiles uploaded once and updated by region, zoom and pan, the brush and the eraser on a layer, undo.
- The steps of `performance.md` that only need these parts (brush, pencil, eraser, undo, redo, opacity slider, zoom, pan), measured the same way: frame pacing and memory on the 8192 × 8192 picture.

**Exit, all of them:** on the M1 Pro, every measured step is at least as good as the "Now" column of `performance.md`; on a Celita Chromebook (Intel, Linux) painting keeps the pace of the display at "fit on screen"; pen pressure changes size and opacity on a tablet on each system.

**If it does not pass,** the rewrite stops here and the numbers go to this page with what was tried. Everything up to M3 is small enough to throw away; everything after it is not.

In progress since 2026-12-09, in [#24](https://github.com/omanoloneto/voges-click/pull/24) to [#29](https://github.com/omanoloneto/voges-click/pull/29). The canvas composites the layers on the graphics card, with the opacity and blend mode of each; the numbers so far are in [benchmarks.md](benchmarks.md#the-window-m3), measured on a Mac in use.

- **At the pace of the display**, as 1.x, with the whole picture on the screen and at 100%: every brush, the pencil, the eraser, undo and redo, the opacity slider, zoom and pan.
- **Memory is above 1.x**, 1322 to 1390 MB against 1195: every tile is kept both in memory and on the graphics card. On macOS the freed images of opening also stay with the allocator unless `MallocLargeCache=0` is set; reading straight into tiles removes them.
- **Pen pressure** multiplies the width and the strength of the ink at each point of a stroke, and changes little by little between two points; the mouse gives full pressure and paints as before.
- **Open**: measuring on an idle Mac and on a Celita Chromebook, and trying the pressure with a tablet on each system.

The 2026-12-21 [measurements](benchmarks.md#tile-memory-and-switching-pictures-2026-12-21) cover two further changes. Identical tiles within a layer now share storage. Importing a flat picture copies decoded rows directly into the tiles. Under the default macOS allocator the large document used 1301 MiB after opening, down from 1744 MiB in a paired run. A simulated tablet stroke changes both size and strength. Physical pressure and the low-end hardware measurements remain open.

### M4: the editor

Everything in the parity checklist below, with the layout of 1.2.1 rebuilt from Qt parts: tools in a toolbar on the left, the options bar on top, color and layers as dock widgets on the right, pictures as tabs.

In 1.x Skia draws the brush, the pencil, the eraser, the shapes, the gradient and the text, and resamples the pixels of a free transform or a resize. None of that comes with the port, so each one is written here: the drawing and the resampling as pixel kernels in the domain, each with reference images from 1.2 as the blend modes have; the text through a port that infrastructure implements with `QPainter`, because shaping and rasterizing fonts is not something to write by hand.

**Exit:** every line of the checklist is ticked, each one with a test (unit for the rule, `QTest` for the interaction); the README's shortcut table works key for key.

In progress since 2026-12-14, started before M3 ended by the owner's choice: the measurements left in M3 need a person and a Celita Chromebook, and wait for them. If the Chromebook fails M3, what M4 built goes with the rewrite.

- **Save and save as** (`Ctrl+S`, `Ctrl+Shift+S`), with the rules of 1.2.1: a file opened whole is saved over itself; a GIF, WebP, TIFF, TGA or ICO, a PSD that did not open whole, and a flat file that got layers ask for a new file; a layered picture saved as PNG, JPEG or BMP is a flat copy, and the picture stays unsaved. The file is written next to the old one and only takes its place at the end, so a full disk leaves the old file as it was.
- **Unsaved changes**: the system's mark in the title bar, and the question before closing the window or opening another file over them.
- **Layers**: a dock on the right with the stack, top first, as in 1.2.1: choose the active layer, show or hide it, rename it with a double click, drag it to another place, and its opacity and blend mode. The Layer menu does the same, with the keys of 1.2.1 (`Ctrl+Shift+N`, `Ctrl+J`, `Ctrl+E`, `Ctrl+[` and `Ctrl+]` with and without Shift, `Alt+[`, `Alt+]`, `Ctrl+,`), plus delete, rename and flatten. Merge down and flatten are domain functions, checked against what the two layers looked like before. `Ctrl+J` copies the whole layer until selections exist.
- **Tabs**: several pictures, each with its own undo history, zoom and place, as in 1.2.1. `Ctrl+N` asks the size of a new white picture; a file opens in a new tab, or in the place of the start picture if nobody touched it, and a file already open only comes to the front; `Ctrl+W` and the tab's button close a picture, asking first about changes, and the last one leaves a fresh start picture; `Ctrl+Tab` and `Ctrl+Shift+Tab` (the real Control key on macOS too) go to the next and previous picture. Closing the window asks about each picture with changes, showing each one first. One canvas shows the picture in front: a large picture brought back to the front reaches the screen over some frames, instead of each tab keeping its tiles on the graphics card.
- **Colors and tool options**: foreground and background colors, the 20 ready-made colors of 1.2.1 (click for the foreground, right click for the background), the system color dialog for the two colors, the color picker (`I`; with `Alt` it takes the background color), `X` to swap and `D` for black and white. An options bar on top has the size, the opacity and the hardness; the digits set the opacity as in 1.2.1 (`1` is 10 %, `0` is 100 %). The tool, its options and the colors live in `application::ToolSettings`, the same for every picture. New layers in an opened file are numbered after the layers it brought.
- **Paint bucket** (`G`): fills the area joined to the clicked pixel of the active layer, with colors up to the tolerance (32 by default, as in 1.2.1) from the clicked one, in the foreground color and the opacity of the tool. Only the active layer counts, as in 1.2.1; a layer smaller than the picture grows to take the fill. The area is found away from the interface thread, and a change to the picture meanwhile drops it.
- **Gradient, line, rectangle and ellipse** (`G` and `U`, the letters taking turns with and without `Shift` as in 1.2.1): drawn by dragging, from the foreground to the background color for the gradient, with the size as the width and an outline or filled shape; `Shift` keeps lines at steps of 45° and shapes square, and the ends land on whole pixels as in 1.2.1. `Alt` + click picks a color with any painting tool. The shapes and the gradient are domain kernels (`domain/marks`) checked by their geometry, not yet against reference images of 1.2; each move of the drag paints the mark again over the pixels from before it, tile by tile, and only the last move waiting is drawn, so a gradient on a large picture follows the pointer with a delay instead of piling up.
- **Text** (`T`): a click asks the text, its size in pixels (4 to 1000) and bold, keeping the last size and bold for the session, as in 1.2.1; `Enter` confirms and `Shift+Enter` starts a new line. The text goes on a new layer above the active one, in the foreground color, with its top left corner at the click, named after its first line. Shaping and drawing letters is behind the `application::TextRenderer` port, which infrastructure implements with `QPainter` in the system's interface font.
- **Selection** (`M` for the rectangle and the ellipse, taking turns, `L` for the lasso): dragging selects, `Shift` adds to the selection and `Alt` takes away from it, a click without dragging deselects, as in 1.2.1; `Ctrl+A`, `Ctrl+D` and `Ctrl+Shift+I` select all, deselect and invert. The selection is a mask of how much of each pixel is inside (`domain::Selection`), soft at the edge of ellipses and lassos and on whole pixels for rectangles, kept per picture and not in the undo history, as in 1.2.1. The brush, the pencil, the eraser, the shapes, the gradient and the bucket paint only inside it, and the bucket does nothing from a click outside. `Delete` erases what is selected; `Alt+Delete` (or `Shift+F5`) and `Ctrl+Delete` fill the selection, or the whole layer without one, with the foreground and the background color. Its edge is drawn as marching ants over the canvas, by a widget on top of it that lets the mouse through. 
- **Copy, cut and paste** (`Ctrl+C`, `Ctrl+X`, `Ctrl+V`): copying takes the selected part of the active layer, or what the picture shows of it, to the system clipboard as a picture any app can paste; pasting puts a picture on a new layer above the active one, back where it came from when it is this app's last copy, or at the top left corner of the part of the picture in sight otherwise, as in 1.2.1. The clipboard is behind the `application::ImageClipboard` port, which marks this app's copies with a type of its own. `Ctrl+J` makes a new layer of the selection, or copies the layer without one; **Crop to selection**, in the new Image menu, cuts the picture down to the box of the selection, keeping in the layers what falls outside, and the selection, made for the old size, goes away.
- **Tool bar, hand and zoom**: the tools in a vertical bar on the left, in the order of 1.2.1, each with its key in the tip; the pictures are drawn with `QPainter` in the color of the interface text. The hand (`H`) drags the picture around and the zoom (`Z`) zooms in with a click and out with `Alt` + click, around the point clicked. Each tool shows its cursor over the canvas: a cross for the painting tools, an open hand, a magnifier, the text bar, a pointing hand for the bucket and the color picker.
- **Move** (`V`): dragging moves the active layer by whole pixels, along one axis with `Shift`; with the move tool the arrows move it by 1 px, by 10 px with `Shift`, as in 1.2.1. While dragging only the place of the layer changes, so the graphics card sends nothing new.
- **Crop and the Image menu**: the crop tool (`C`) drags a box on whole pixels, darkens what it takes away, and `Enter` cuts the picture to it, `Esc` lets it go. **Resize…** (`Ctrl+Alt+I`) asks the width and the height, keeping the proportions unless asked not to, and stretches every layer with them, or, without stretching, changes only the sheet from the top left corner, as in 1.2.1. **Rotate left and right** and **flip horizontally and vertically** turn the whole picture with all its layers. Stretching is a domain kernel (`domain/resampling`): a tent filter that is bilinear when growing and averages the area when shrinking, like the medium filter Skia used in 1.2.1, in premultiplied color; it is checked by its rules, not yet against reference images of 1.2.
- **Free transform** (`Ctrl+T`): lifts the selected part of the active layer, or all it has, into a box with eight handles, as in 1.2.1: a handle scales, outside the box rotates, inside moves; `Shift` changes the proportions from a corner, rotates in steps of 15° and moves along one axis; `Alt` scales around the middle; the arrows move it by 1 px or 10 px. `Enter` applies it as one undo step and the selection goes along; `Esc` puts it back, and with nothing to give up `Esc` deselects; picking another tool or picture applies it, and any other change to the picture drops it. While dragging the piece is drawn with the nearest pixel, to follow the pointer, and with the four neighbours mixed once it stops; the matrix and handles are the domain's `FreeTransform` from M1.

- **Editor layout and view** (2026-12-21). The workspace follows the system's light or dark appearance. The toolbar names the current tool and shows only its options. The color panel shows both colors with their hex values. Each visible layer row has an eye for visibility and a thumbnail showing where the layer sits on the sheet. The status bar shows the picture dimensions and zoom, with the same zoom commands as the View menu. A new picture fits the canvas as the window takes shape. Resizing keeps it fitted until a manual zoom or pan.

- **Color adjustments** (2026-12-21). Brightness and contrast, hue and saturation, invert and grayscale affect the active layer within the selection. The two interactive dialogs render from the original pixels on a worker, keep the newest pending change and let Escape cancel. Applying the preview makes one undo step. The shortcuts are `Ctrl+U`, `Ctrl+I` and `Ctrl+Shift+U`.
- **Opening and shortcuts** (2026-12-21). The picker, command line and Finder feed one queue. Errors leave the remaining files in order. Duplicate files activate their tab, and a modal dialog keeps its picture until it closes. Number keys select layer opacity when the tool has none. The size, hardness, zoom and Alt shortcuts follow the 1.x behavior.
- **Closing and saving** (2026-12-21). A pending free transform is included in the decision to save. Exporting a flat copy of a layered picture leaves the editor open. A document changed while the updater is starting needs confirmation again.

### M5: packages and updates

- `.dmg`, Inno Setup installer and `.deb`, each with Qt inside (`macdeployqt`, `windeployqt`, and a deploy step for Linux), built by the release workflow.
- Voges Updater as a standalone program on Windows and Linux (work in `voges-word`), shipped inside each package as on macOS.
- The `.deb` inside `celita-os-completo`: measured size, and the dependencies it needs from Debian 13. Its Qt Image Formats plugins are built from source with their own libtiff and libwebp (`native/ci/qt-image-formats.sh`): the official ones need a libtiff that Debian 13 does not have.

The [packaging instructions](../../native/README.md#installers-and-upgrades) cover the 2.x path in the existing release workflow. The 1.x path still builds the maintenance app. Qt checks the latest release with a single HTTPS HEAD request. A newer version opens the shared updater after the unsaved changes prompts. An unavailable helper offers the website instead. On the first run the editor imports `flutter.app_language` once from the 1.x preference store. Returning to the system language clears the Qt choice without reviving that old preference.

The macOS upgrade check ran on an isolated copy of 1.2.1 on 2026-12-21. The pinned updater test passed all 27 checks with a local feed and a disposable signing key, including replacement in place, sandbox entitlements, helper startup and rejection of invalid downloads. The release key was not used.

On the same day a Debian 13 amd64 container under emulation installed the 42.8 MiB Qt package over 1.2.1. The desktop entry passed validation. Under Xvfb the installed editor loaded its bundled Qt libraries, imported Spanish from a 1.x preferences file and switched between two PNGs with Ctrl+Tab. The separate updater opened with the update lock held. This checks the desktop package independently of the Celita image.

**Exit:** on a real machine of each system, an installed 1.2.1 updates itself to a 2.0 release candidate, keeps its language setting and still opens `.psd` from "Open with"; the Celita image boots with 2.0 and opens the editor.

### M6: 2.0

Release 2.0.0. In the same pull request, the Flutter folders (`lib`, `test`, `linux`, `macos`, `windows`, `benchmark`, `pubspec.*`, `l10n.yaml`, `analysis_options.yaml`) are deleted, the README is rewritten for the new build, and the roadmap continues from phase 0.

## Parity checklist

From the "What it does" list of the README for 1.2.1. A line is ticked when it works and has its test.

| Area | What 2.0 must do |
| --- | --- |
| Layout ✓ | Tools left, tool options on top, color and layers panels right, picture in the middle |
| Tabs ✓ | Several pictures, each with its zoom, place and undo history; copy in one, paste in another; closing with unsaved changes asks |
| Layers | Add, duplicate, rename, delete, hide, reorder, merge down, flatten, opacity, 17 blend modes |
| Painting | Brush (size, hardness, opacity), pencil, eraser, paint bucket with tolerance, gradient, line, rectangle, ellipse, text with size and bold, foreground and background colors, color picker |
| Selecting | Rectangle, ellipse, lasso; painting stays inside; invert, fill, copy, cut, paste as a new layer, crop to it |
| Moving | Move tool and arrow-key nudge |
| Free transform | Handles to move, scale, flip and rotate a layer or a selection |
| Picture | Crop, resize, rotate, flip |
| Adjustments ✓ | Brightness/contrast and hue/saturation with live preview, invert, grayscale |
| Editing | Undo and redo for every change |
| Files | Open PSD, PNG, JPEG, BMP, GIF, WebP, TIFF, TGA, ICO, several at once; save PSD with layers, PNG, JPEG, BMP; "Open with" from the system without becoming the default |
| View ✓ | Zoom and hand tools, zoom and picture size in the status bar |
| Languages ✓ | English, Portuguese, Spanish; system language by default, choice in the File menu |
| Updates | Check on start, status in the status bar, ask about unsaved changes, close and open Voges Updater |
| Shortcuts ✓ | Every line of the README's keyboard table |

## Risks

| Risk | What is done about it |
| --- | --- |
| The GPU canvas is slower than Flutter's on weak machines | M3 measures it on a Celita Chromebook before the editor is built, and can stop the rewrite |
| A malicious `.psd` crashes the app or worse | Bounds-checked reader, limits on sizes, fuzzing in CI (rules: [security](engineering-rules.md#security)) |
| 1.x leaned on Skia for more than blending (found in M1): brush, shapes, gradient, text and resampling have no Dart code to port | Written as domain kernels in M4, checked against reference images from 1.2; text comes from `QPainter` behind a port. M3 already needs the brush and the eraser, so their cost is known before the editor is built |
| The rewrite drags on while 1.x needs fixes | 1.x stays buildable on `main` until M6; fixes go there with a test, and the same test is ported |
| The official Qt for Linux loads TIFF through the system's `libtiff.so.5`, which Ubuntu 24.04 and Debian 13 no longer have (found in M2) | The Linux package ships Qt Image Formats built from source with its own libtiff and libwebp, as `native/ci/qt-image-formats.sh` does for CI; M5 checks that a TIFF opens on the Celita image |
| Bundled Qt makes the Celita package too big for its apt repository | Measured in M5; the Celita side already has a size budget to check against |
| `QRhi` changes between Qt releases | Only the canvas adapter includes it, and Qt is pinned per release |
| Updating from 1.x breaks for someone | The compatibility table above, checked on real machines in M5 |

## How this page changes

When a milestone ends, its section gets the date and a link to the pull request that closed it. A decision that changes is edited in place with the date and the reason, never silently.
