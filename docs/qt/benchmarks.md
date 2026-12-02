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
