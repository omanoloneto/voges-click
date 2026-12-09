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
./build/release/benchmarks/bench_canvas fit actual view    # with the window in front
```

On 2026-12-09, MacBook Pro M1 Pro, 1280 × 860 at 1x on a 60 Hz display, Metal. **The Mac was in use while it ran** (an Android emulator and other apps, load average around 16), so these are not the numbers that decide M3; they show where the work stands. Time from one frame to the next in ms; 16.7 is the pace of the display.

| Step | 1.x "Now", whole picture | 2.0, whole picture | 1.x "Now", 100% | 2.0, 100% |
| --- | --- | --- | --- | --- |
| Brush, 40 px soft, small layer | 16.5 | 16.6 | 16.5 | 16.7 |
| Brush, 400 px soft, 4096 px layer | 16.5 | 23.8 to 28.2 | 16.5 | 18.4 |
| Pencil, 12 px, background | 16.5 | 16.7 | 16.5 | 16.7 |
| Eraser, 80 px hard, background | 16.5 | 16.7 | 16.5 | 16.7 |
| Undo, four times | 14.9 | 21.7 to 40.5 | 15.1 | 16.1 |
| Redo, four times | 15.0 | 26.5 to 34.1 | 14.8 | 16.2 |
| Layer opacity slider | 16.4 | 16.7 | 16.4 | 16.7 |
| Letting go of a stroke | 37 to 54 ms | 50 ms | 37 to 53 ms | 50 ms |
| Zoom from the whole picture to 100% | 17.8 | 16.4 | | |
| Pan at 100% | 16.5 | 16.7 | | |
| Zoom 100% to 800% | 15.5 | 16.3 | | |
| Zoom 800% back to the whole picture | 16.3 | 16.8 to 25.0 | | |
| Footprint with the picture open | 1195 MB | 1577 to 2450 MB | | |

How the canvas got here:

- **Compositing on the CPU was the wall.** The first canvas composited the layers on the CPU and sent the composited tiles to the graphics card: the opacity slider took 504 ms a frame, undo 259 ms, the 400 px brush 33 ms.
- **The graphics card composites now.** Every tile of every layer is a texture, sent once and again only when that tile changes. The slider went to 16.7 ms.
- **The work of a stroke and of an undo runs on all cores.** The 400 px brush paints each tile of the layer it touches on a core of its own, and the tiles to send are converted on all cores.

What is still above 1.x: the 400 px soft brush and undo and redo with the whole picture on the screen, and the memory, which keeps every tile both in memory and on the graphics card.
