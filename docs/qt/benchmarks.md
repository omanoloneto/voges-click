# Engine benchmark

What the C++ engine of Voges Click costs on a large picture, measured without a window. This is the exit of M1 in the [plan](plan.md); the canvas on the screen is measured in M3.

## What is measured

`native/benchmarks/large_picture.cpp` builds the picture of the 1.x benchmark ([performance.md](../performance.md)): 8192 × 8192 pixels, an opaque background of the full size, three layers of 4096 px and twenty of 512 to 2047 px scattered over it. Every fifth layer is at 60 % opacity and every eighth blends with Multiply. The picture is the same on every system: the program ends with a checksum of everything it composited, and the three systems of CI print the same one.

| Step | What it does |
| --- | --- |
| Composite the whole picture | Every tile of 256 × 256 of the picture, one at a time, through `composite`, as the canvas will ask for them |
| Brush dab | One pointer move of a soft brush of 400 px on a layer of 4096 px: read the pixels under the dab, paint it, put the changed tiles back in the layer and composite only the area that changed. 61 dabs along a wavy stroke; average, 90th percentile and worst |

Only `click_domain` runs: one thread, no Qt, no GPU.

## How to run

```sh
cd native
cmake --preset release && cmake --build --preset release
cmake --build --preset release --target benchmark
```

## Numbers

On 2026-12-02, at the commit that closed M1.

| Machine | Whole picture | Megapixels a second | Dab, average | Dab, 90 % | Dab, worst |
| --- | --- | --- | --- | --- | --- |
| MacBook Pro, M1 Pro | 274 ms | 245 | 2.4 ms | 3.3 ms | 4.0 ms |
| CI, macOS (`macos-latest`) | 289 ms | 233 | 2.6 ms | 3.6 ms | 4.3 ms |
| CI, Linux (`ubuntu-24.04`, GCC) | 576 ms | 117 | 5.9 ms | 8.5 ms | 10.2 ms |
| CI, Windows (`windows-latest`, MSVC) | 769 ms | 87 | 7.6 ms | 11.3 ms | 13.7 ms |

The picture holds 2059 tiles, 514 MB.

A dab fits in a frame of 16.7 ms on the four machines, with the compositor on one thread and no hand-written vector code. On the slowest one the worst dab leaves 3 ms of the frame, and this is before the canvas uploads anything to the GPU: M3 is where that is decided, on a Celita Chromebook.

## What these numbers are not

- **Not comparable with 1.x.** [performance.md](../performance.md) measures frames of the real window, where Skia composites on the GPU. Here the CPU does all of it and nothing is shown.
- **Not the low-end machine.** No Celita Chromebook was measured yet; that is an exit criterion of M3.

## In CI

The benchmark runs on the three systems in every run of the `Native` workflow, after the tests, and its lines are in the log of the build job. A run with a picture of 1024 px is one of the tests, so the same path goes through the sanitizers.

The check the [engineering rules](engineering-rules.md#performance) ask for, failing a pull request that makes a step more than 10 % slower than `main`, is **not automated yet**. The shared runners vary about that much between two runs of the same code (the whole picture took 533 and 576 ms on Linux, 322 and 289 ms on macOS), so a gate on these numbers would fail at random. Until there is a steadier way to measure, the numbers are compared by hand in the pull request that changes the engine.

## The window (M3)

`native/benchmarks/canvas_bench.cpp` (`bench_canvas`) opens the real window with the same picture and drives it the way the benchmark of 1.x does: one pointer move per frame, then the button let go. It prints, for each step, the time between frames (average, 90th percentile, worst) and the `phys_footprint` of the process, which on a Mac counts the memory of the graphics card too. `bench_canvas check` compares what the screen shows at 100% with what the compositor of the domain makes: they agree within one step per channel.

```sh
cmake --preset release && cmake --build --preset release
MallocLargeCache=0 ./build/release/benchmarks/bench_canvas fit actual view    # with the window in front
```

`MallocLargeCache=0` turns off the cache macOS keeps of large blocks after they are freed. Opening a picture builds a whole image for each layer and then cuts it into tiles; on macOS 26 the allocator keeps those freed images (346 MB with the benchmark picture) and `malloc_zone_pressure_relief` does not give them back. Without the variable the footprint after opening is 1728 MB instead of 1322 MB; the fix that needs no variable is reading straight into tiles.

On 2026-12-14, MacBook Pro M1 Pro, 1280 × 860 at 1x on a 60 Hz display, Metal. **The Mac was in use while it ran** (Godot, a sync and other apps, load average 18 to 25), so these are not the numbers that decide M3; they show where the work stands. Average time from one frame to the next in ms; 16.7 is the pace of the display. With that load a step has an odd slow frame now and then (up to 75 ms once), which the averages hide; the idle Mac will say whether they are the load or the canvas.

| Step | 1.x "Now", whole picture | 2.0, whole picture | 1.x "Now", 100% | 2.0, 100% |
| --- | --- | --- | --- | --- |
| Brush, 40 px soft, small layer | 16.5 | 16.7 | 16.5 | 16.7 |
| Brush, 400 px soft, 4096 px layer | 16.5 | 16.7 | 16.5 | 18.1 |
| Pencil, 12 px, background | 16.5 | 16.9 | 16.5 | 16.7 |
| Eraser, 80 px hard, background | 16.5 | 16.7 | 16.5 | 16.6 |
| Undo, four times | 14.9 | 16.3 | 15.1 | 16.7 |
| Redo, four times | 15.0 | 16.7 | 14.8 | 16.7 |
| Layer opacity slider | 16.4 | 16.6 | 16.4 | 16.6 |
| Letting go of a stroke | 37 to 54 ms | 50 ms | 37 to 53 ms | 50 ms |
| Zoom from the whole picture to 100% | 17.8 | 16.4 | | |
| Pan at 100% | 16.5 | 16.7 | | |
| Zoom 100% to 800% | 15.5 | 16.6 | | |
| Zoom 800% back to the whole picture | 16.3 | 16.8 | | |
| Footprint with the picture open | 1195 MB | 1322 to 1390 MB | | |

How the canvas got here:

- **Compositing on the CPU was the wall.** The first canvas composited the layers on the CPU and sent the composited tiles to the graphics card: the opacity slider took 504 ms a frame, undo 259 ms, the 400 px brush 33 ms.
- **The graphics card composites now.** Every tile of every layer is a texture, sent once and again only when that tile changes. The slider went to 16.7 ms.
- **The work of a stroke and of an undo runs on all cores.** The 400 px brush paints each tile of the layer it touches on a core of its own, and the tiles to send are converted on all cores.
- **A texture belongs to a tile, not to a place.** The canvas kept textures by where a tile sat in its layer. A stroke grows the layer to the whole picture, which moves every tile, so the first move of the 400 px brush sent all 183 tiles of the layer again, and undo sent them back. Now a texture stays as long as its tile is in the picture, wherever it is.
- **At most 32 tiles go to the graphics card in a frame.** Copying more and making their smaller versions took longer than a frame: undo and redo sent up to 128. A tile that has to wait shows what was in its place until then, so a large undo appears over a few frames. Opening the picture is the same: it appears in 64 frames instead of freezing the window for half a second, and it no longer holds a copy of every tile at once to send.

What is still above 1.x: the 400 px brush at 100% now and then, and the memory, about 130 MB above, because every tile is kept both in memory and on the graphics card.

### Editor layout check, 2026-12-21

The workspace now draws thumbnails for the layer rows in view. Two consecutive release runs on the same Mac used `MallocLargeCache=0 ./build/release/benchmarks/bench_canvas fit actual view check`, a 1280 × 860 window at 1× and the 8192 × 8192 picture with 24 layers. The table shows average milliseconds per frame from that pair of runs. The Mac was in use, so small differences can vary between runs.

| Step | Before, fit | After, fit | Before, 100% | After, 100% |
| --- | ---: | ---: | ---: | ---: |
| Brush, 40 px | 16.7 | 16.7 | 16.7 | 16.6 |
| Brush, 400 px | 19.2 | 17.8 | 17.5 | 17.5 |
| Layer opacity slider | 17.2 | 16.6 | 16.6 | 16.7 |
| Undo, four times | 23.2 | 18.5 | 16.4 | 17.4 |
| Redo, four times | 16.5 | 16.4 | 16.5 | 16.3 |

The 100% pixel check found five channels differing by three steps in each run. The visible area changed from 931 × 784 to 944 × 748 pixels.

### Tile memory and switching pictures, 2026-12-21

When a layer is split into tiles, equal 256 × 256 blocks now share one immutable pixel buffer and one GPU texture. The comparison uses all the bytes, including color in transparent pixels of a visible tile. The index lives only while importing that layer. An edit replaces the affected cells and leaves the other copies intact.

The same 8192 × 8192 test picture still has 2059 occupied cells. It now needs 1350 distinct tiles, or 337.5 MiB for their pixels, down from 514.75 MiB. Both versions gave the checksum `49680405317` after compositing and 61 brush dabs. The extent of sharing depends on the picture. Repeated patterns, gradients and areas of solid color benefit most.

A separate import measurement used a generated 8192 × 8192 PNG with 1024 distinct tiles. Its red and green values were the integer parts of `x / 32` and `y / 32`, blue was `(x + y) % 251`, and all pixels were opaque. In a fresh process, `ImageFileReader::readFile` produced the same pixel byte sum of `42614410194` both times. Converting the decoded Qt image in place where possible and copying its rows straight into tiles reduced the peak process footprint on the M1 Pro from 1031 to 519 MiB with the default allocator. With `MallocLargeCache=0`, the peak went from 775 to 519 MiB. These numbers cover decoding and tiling, before the GPU displays the result.

The real Metal window used 1280 × 860 at 1×. These two pairs of release runs isolate tile sharing in the generated 24-layer picture. Each number is the process footprint in MiB at the end of the opening step.

| Run | Before sharing | After sharing |
| --- | ---: | ---: |
| `MallocLargeCache=0 bench_canvas fit actual view check` | 1367 | 854 |
| `bench_canvas check` with the system allocator defaults | 1744 | 1301 |

The upload took 42 frames instead of 64. After the editing steps, both builds reported five channel differences of three steps at 100%. The machine was in use and load varied considerably. These runs measure memory and pixel consistency. They do not establish a frame-rate improvement.

`bench_canvas switch check` starts the large upload, interrupts it with a single red tile and checks that the replacement is ready in one frame. Before limiting the queue to textures for the current frame, this sequence crashed on Metal. It now completes, displays red and opens the large picture again. The final pixel check differed from the reference by at most one step per channel.
