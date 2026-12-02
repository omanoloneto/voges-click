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

When Qt is not where CMake looks, point `CMAKE_PREFIX_PATH` at it (for example `~/Qt/6.10.3/macos`).

The presets are `debug`, `release` and `asan` (AddressSanitizer and UndefinedBehaviorSanitizer, not on Windows).

## Before a pull request

```sh
git ls-files 'src/*.cpp' 'src/*.h' 'tests/*.cpp' 'tests/*.h' 'benchmarks/*.cpp' | xargs clang-format -i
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

Always the `release` preset: the other two measure the checks, not the engine. When a number changes, [benchmarks.md](../docs/qt/benchmarks.md) changes in the same pull request.

## Layout

| Folder | Library | What goes in it |
| --- | --- | --- |
| `src/domain` | `click_domain` | Pictures and the rules of pixels. No Qt. |
| `src/application` | `click_application` | What a person can do, and the ports. No Qt. |
| `src/infrastructure` | `click_infrastructure` | The ports' implementations, on Qt Core, Gui and Network. |
| `src/ui` | `click_ui` | Windows, menus, panels, on Qt Widgets. |
| `src/app` | `voges-click` | `main.cpp`, which wires the rest. |
| `tests` | | One Qt Test program per file; `tests/layering` proves the first two libraries cannot include Qt; `tests/fixtures` holds the files the tests read, each with its origin in the README there. |
| `benchmarks` | `bench_large_picture` | The engine measured without a window; the numbers are in [benchmarks.md](../docs/qt/benchmarks.md). |
| `translations` | | The `.ts` files of Portuguese and Spanish. |
