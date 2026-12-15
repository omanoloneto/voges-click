# Voges Click, native

The C++ and Qt 6 version of Voges Click. Read the [plan](../docs/qt/plan.md) and the [engineering rules](../docs/qt/engineering-rules.md) first.

## Build

Needs CMake 3.25 or newer, Ninja, a C++23 compiler and Qt 6.8 or newer. On macOS: `brew install qt ninja llvm` (LLVM brings `clang-format` and `clang-tidy`).

```sh
cd native
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

Qt Image Formats (WebP and TIFF) and Qt Shader Tools (the shaders of the canvas) must be installed too: they come with Homebrew's `qt`, and with the Qt installer each is a component of its own.

When Qt is not where CMake looks, point `CMAKE_PREFIX_PATH` at it (for example `~/Qt/6.10.3/macos`).

The presets are `debug`, `release`, `asan` (AddressSanitizer and UndefinedBehaviorSanitizer, not on Windows) and `fuzz` (below).

## Before a pull request

```sh
git ls-files 'src/*.cpp' 'src/*.h' 'tests/*.cpp' 'tests/*.h' 'benchmarks/*.cpp' 'fuzz/*.cpp' | xargs clang-format -i
git ls-files 'src/*.cpp' 'tests/*.cpp' 'benchmarks/*.cpp' ':!tests/layering' | xargs clang-tidy -p build/debug --quiet
cmake --build --preset debug --target update_translations   # then translate what is new in translations/
ctest --preset debug && ctest --preset asan
cmake --preset release && cmake --build --preset release   # catches what only an assert uses: unused in release, and warnings are errors
```

On macOS, `clang-tidy` from Homebrew needs the SDK: add `--extra-arg=-isysroot --extra-arg="$(xcrun --show-sdk-path)"`.

## Benchmark

```sh
cmake --preset release && cmake --build --preset release
cmake --build --preset release --target benchmark       # 8192 × 8192, 24 layers
./build/release/benchmarks/bench_large_picture 2048     # a smaller picture (on Windows the program is in build\release)
```

Always the `release` preset: the other two measure the checks, not the engine. The window has a benchmark of its own, `bench_canvas`, which needs a screen; see [benchmarks.md](../docs/qt/benchmarks.md#the-window-m3). When a number changes, [benchmarks.md](../docs/qt/benchmarks.md) changes in the same pull request.

## Real PSD files

`tst_real_psd` opens every PSD of a folder outside the repository: the repository is public, and the files people send are theirs. Without the folder it is skipped, as in CI.

```sh
CLICK_REAL_PSD_DIR=~/psd-de-teste ctest --preset debug -R tst_real_psd --output-on-failure
```

Each file must open, layer by layer (CMYK flattened), and its whole picture must composite.

## Fuzzing

The PSD and TGA readers each have a [libFuzzer](https://llvm.org/docs/LibFuzzer.html) target in `fuzz/`. CI runs each for two minutes on every pull request and for an hour every night, starting from the files of `tests/fixtures`. An input that breaks it is kept as an artifact of the run, and becomes a test before the fix.

The `fuzz` preset is for Linux with Clang 19 or newer:

```sh
CC=clang-19 CXX=clang++-19 cmake --preset fuzz && cmake --build --preset fuzz
mkdir -p corpus && cp tests/fixtures/psd/*.psd corpus/
./build/fuzz/fuzz/fuzz_psd_reader corpus -dict=fuzz/psd.dict -max_len=65536 -max_total_time=600
```

## Layout

| Folder | Library | What goes in it |
| --- | --- | --- |
| `src/domain` | `click_domain` | Pictures and the rules of pixels. No Qt. |
| `src/application` | `click_application` | What a person can do, and the ports. No Qt. |
| `src/infrastructure` | `click_infrastructure` | The ports' implementations, on Qt Core, Gui and Network. |
| `src/ui` | `click_ui` | Windows, menus, panels, on Qt Widgets. |
| `src/app` | `voges-click` | `main.cpp`, which wires the rest. |
| `tests` | | One Qt Test program per file; `tests/layering` proves the first two libraries cannot include Qt; `tests/fixtures` holds the files the tests read, each with its origin in the README there. |
| `fuzz` | `fuzz_psd_reader`, `fuzz_tga_reader` | The libFuzzer targets of the readers written by hand, built only by the `fuzz` preset. |
| `benchmarks` | `bench_large_picture` | The engine measured without a window; the numbers are in [benchmarks.md](../docs/qt/benchmarks.md). |
| `translations` | | The `.ts` files of Portuguese and Spanish. |
