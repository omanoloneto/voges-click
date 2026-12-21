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

## Installers and upgrades

The [release workflow](../.github/workflows/release.yml) builds Qt artifacts on pull requests and manual runs. A `v2.x.y` tag must match the CMake version. A `v1.x.y` tag still uses Flutter for the editor. A matching version tag produces a draft for the existing signing process.

All three Qt packages use the Voges Updater revision pinned by the repository's `pubspec.lock`. The updater is a separate Flutter executable. Its downloaded assets still go through the shared signature and checksum verification. The editor has no installer download code.

Build from the repository root. Use a clean copy of the pinned `packages/voges_updater` directory in `UPDATER_DIR`. The helper build generates a platform runner for Linux or Windows in that copy. The local Qt SDK needs its deployment tools and image format plugins.

```sh
version=2.0.0
platform=macos  # linux, macos or windows
(cd native && cmake --preset release && cmake --build --preset release --target voges-click)
native/packaging/build_updater.sh "$platform" "$UPDATER_DIR" "$version"
```

On macOS the checks use the previous disk image, verify file types and signatures, and run the suite's upgrade test against a temporary Applications directory. Without `UPDATER_DIR` the check only compares the bundles. A local build targets the current architecture. The release runner builds for Apple Silicon and Intel.

```sh
native/packaging/build_macos.sh native/build/release/src/app/voges-click.app \
    "$UPDATER_DIR/build/macos/Build/Products/Release/Voges Updater.app" "$PWD/VogesClick-macos.dmg"
UPDATER_DIR="$UPDATER_DIR" native/packaging/check_macos.sh "$version" "$PWD/VogesClick-macos.dmg"
```

On Linux use an amd64 build with `patchelf`, ImageMagick and `dpkg-dev`. For a distribution Qt installation the prefix can be `/usr`. The release runner uses the pinned SDK with the [image plugins](ci/qt-image-formats.sh) built against bundled codecs.

```sh
native/packaging/build_linux.sh "$version" native/build/release/src/app/voges-click \
    "$UPDATER_DIR/build/linux/x64/release/bundle" "$CMAKE_PREFIX_PATH" "$PWD/voges-click-linux-amd64.deb"
```

On Windows run the CMake build in the Visual Studio x64 developer environment. Package with PowerShell and Inno Setup 6.

```powershell
native/packaging/build_windows.ps1 -Version 2.0.0 -Updater "$env:UPDATER_DIR\build\windows\x64\runner\Release"
```

The Linux and Windows upgrade checks install 1.2.1 and then the candidate on disposable runners. They check the installed version, language migration, file associations and opening a PNG. Use the workflow for these checks because the system installers change the registered application.
