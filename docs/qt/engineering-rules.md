# Engineering rules for the C++ and Qt code

These rules apply to everything under `native/`. They exist so the code of Voges Click stays correct, safe and easy to change for years, by people and by coding agents alike. Where a tool can check a rule, the tool checks it and CI fails; the rest is checked in review.

When two rules pull in different directions, this order decides: **security, then architecture, then what the feature does, then how comfortable it is to use.** And over all of them: build what the problem needs today. An interface with one implementation and no test double, a layer that only forwards calls, a pattern "for later" are all bugs of their own.

The plan these rules serve is in [plan.md](plan.md).

## Contents

- [Toolchain](#toolchain)
- [Architecture](#architecture)
- [SOLID, applied here](#solid-applied-here)
- [C++ style](#c-style)
- [Qt usage](#qt-usage)
- [Errors](#errors)
- [Security](#security)
- [Performance](#performance)
- [Concurrency](#concurrency)
- [Tests](#tests)
- [Comments and documentation](#comments-and-documentation)
- [Languages of the interface](#languages-of-the-interface)
- [Git and pull requests](#git-and-pull-requests)
- [Definition of done](#definition-of-done)

## Toolchain

| Tool | Rule |
| --- | --- |
| Language | C++23, limited to what MSVC, AppleClang and GCC in CI all compile. No compiler extensions (`/permissive-` on MSVC). |
| Qt | The code builds with 6.8 or newer. One version is pinned in CI and goes in every package of a release; it is the newest release line that builds on the three systems (the open-source 6.8 line ended at 6.8.3, which no longer links against the current macOS SDK). |
| Build | CMake with `qt_standard_project_setup()` and `CMakePresets.json`. Presets: `debug`, `release`, `asan` (Linux and macOS). Nothing is configured by hand outside a preset. |
| Warnings | GCC and Clang: `-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Wnon-virtual-dtor -Wold-style-cast -Werror`. MSVC: `/W4 /WX /permissive-`. Qt and third-party headers come in as system includes, so their warnings do not count. |
| Format | `clang-format`, with the file in `native/.clang-format`. CI fails on any difference. Formatting is never discussed in review. |
| Static analysis | `clang-tidy` with `bugprone-*`, `cert-*`, `cppcoreguidelines-*`, `misc-*`, `modernize-*`, `performance-*`, `portability-*`, `readability-*`, minus the checks listed (each with its reason) in `native/.clang-tidy`. `clazy` at level 1 on the `ui` and `infrastructure` libraries. |
| Sanitizers | AddressSanitizer and UndefinedBehaviorSanitizer on every Linux CI run of the tests; ThreadSanitizer on the compositor and history tests. |
| Third-party code | Only Qt and what a decision in [plan.md](plan.md#decisions) names. Vendored code lives in `native/third_party/<name>` with its license and the exact version or commit in a `VERSION` file. |

Qt is configured to forbid the risky conveniences, in the top `CMakeLists.txt`:

```cmake
add_compile_definitions(
    QT_NO_KEYWORDS                       # Q_SIGNALS, Q_SLOTS, Q_EMIT instead of macros named like words
    QT_NO_CAST_FROM_ASCII                # every literal string is u"..."_s or tr()
    QT_NO_CAST_TO_ASCII
    QT_NO_NARROWING_CONVERSIONS_IN_CONNECT
    QT_NO_CONTEXTLESS_CONNECT            # every connect has a receiver that ends the connection
    QT_NO_FOREACH
    QT_DISABLE_DEPRECATED_UP_TO=0x060800
)
```

## Architecture

### The layers

| Library | Holds | May use | Must not use |
| --- | --- | --- | --- |
| `click_domain` | What a picture is and the rules of pixels: `Document`, `Layer`, `TiledImage`, `Tile`, `BlendMode`, `Selection`, compositing, flood fill, color matrices, transform math | The C++ standard library | Qt, files, clocks, threads, globals |
| `click_application` | What a person can do: one use case per action (`PaintStroke`, `MoveLayer`, `ApplyAdjustment`, `OpenPicture`, `SavePicture`…), the undo history, the open pictures, and the **ports**: the interfaces for what the outside world provides | `click_domain` | Qt, files, network, widgets |
| `click_infrastructure` | The ports' implementations: PSD reader and writer, image codecs, clipboard, settings, update check, the GPU canvas adapter, the thread pool | `click_application`, `click_domain`, Qt Core, Gui, Network | Qt Widgets |
| `click_ui` | Windows, docks, toolbars, dialogs, the canvas widget, the item models | `click_application`, `click_domain`, Qt Core, Gui, Widgets | `click_infrastructure` (it gets ports, never their implementations) |
| `voges-click` (the executable) | `main.cpp`: builds the implementations, hands them to the use cases and the window | Everything | Any logic: if a line in `main.cpp` makes a decision, it belongs somewhere else |

The CMake targets are the enforcement: `click_domain` and `click_application` do not link Qt, so a Qt include in them does not compile. A test in M0 keeps it that way.

### Where things go

- **A rule about pixels or pictures** (how Multiply blends, what "merge down" does to opacity, how far a flood fill spreads) is a function or a class in the domain, with a test that needs nothing else.
- **Something a person does** is a use case in the application: it takes plain values, uses the domain and the ports, records an undoable command when it changes the picture, and returns a result. It does not know which widget or key started it.
- **Talking to the outside** (a file, the clipboard, the network, the GPU, the system's settings) is a port in the application, implemented in infrastructure. A port is named for what the application needs, not for how it is done: `PictureReader`, not `PsdFileLoader`.
- **Showing and asking** is the UI. A widget turns input into a call to a use case and shows what the application reports. No widget decides a rule; if it needs an `if` about pixels or documents, that `if` belongs below.

### Talking between layers

- The UI learns about changes through one Qt-facing adapter per area (for example `DocumentObserver`, a `QObject` in `click_ui` that the application's plain callbacks feed and that emits signals). The application itself never emits Qt signals.
- Lists the UI shows (layers, open pictures) are `QAbstractItemModel` subclasses in `click_ui` that read the application's state. They do not keep a copy of it.
- Values cross layers by value or by `const&`. Ownership crosses only as `std::unique_ptr`, and only into the composition root or into the history.
- No layer reaches into another's internals: no `friend` across libraries, no "detail" headers included from outside their library.

## SOLID, applied here

Each principle, with what it means for this code and an example of breaking it.

**Single responsibility.** A class has one reason to change. `PsdReader` reads PSD bytes into a document; it does not open files, show errors or know about undo. *Broken:* a `LayersPanel` that also merges layers.

**Open for extension, closed for modification.** Adding a tool, a blend mode, an adjustment or a file format adds a class or a table row; it does not edit a `switch` spread across the code. Tools implement `Tool` and are registered in one list in the composition root; blend modes are one table of functions indexed by `BlendMode`. *Broken:* a new tool that needs edits in the canvas widget, the options bar and the shortcuts file.

**Liskov substitution.** Every implementation honors the whole contract of its interface: a `Tool` handles press, move and release in any order the contract allows, including a release without a move, and never relies on what another tool left behind. Contracts are written in the header, in one or two lines, and tested once for every implementation. *Broken:* a fake `PictureWriter` in tests that cannot fail, while the real one can.

**Interface segregation.** Ports are small and named for one need: `PictureReader` and `PictureWriter`, `ClipboardReader` and `ClipboardWriter`, `LatestVersionSource`. A use case depends only on the ports it calls. *Broken:* one `Platform` interface with twenty methods that every test has to fake.

**Dependency inversion.** The application owns the ports and depends on them; infrastructure implements them; only `main.cpp` knows both sides. Dependencies come in through the constructor, are stored as references or `std::unique_ptr`, and are never looked up from a global or a singleton. *Broken:* a use case calling `QSettings` or `QClipboard` directly.

## C++ style

The base is the [C++ Core Guidelines](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines). Where it leaves a choice, this section makes it, following Qt's own conventions so the code reads the same as the framework around it.

### Names

| Kind | Form | Example |
| --- | --- | --- |
| Classes, structs, enums, type aliases, concepts | PascalCase | `TiledImage`, `BlendMode` |
| Functions, variables, parameters | camelCase | `compositeRegion`, `tileCount` |
| Data members of classes | `m_` and camelCase | `m_tiles` |
| Public members of plain structs | camelCase, no prefix | `rect.width` |
| Enumerators | PascalCase, always in `enum class` | `BlendMode::SoftLight` |
| Constants | camelCase, `constexpr`, in a namespace | `constexpr int tileSize = 256;` |
| Namespaces | lowercase | `click::domain` |
| Files | snake_case, one main class per pair | `tiled_image.h`, `tiled_image.cpp` |

Names are words, not abbreviations (`layerIndex`, not `lIdx`), and say what a thing is in the picture's terms, the ones the README uses.

### Rules

- `#pragma once` in every header. Includes in this order, each group sorted: the file's own header, the project, Qt, the standard library.
- No `using namespace` in a header; in a `.cpp`, only for `Qt::StringLiterals` and `std::literals`.
- Ownership is always visible in the type: `std::unique_ptr` for owning, a reference for a required borrow, a pointer only for an optional borrow. No `new` or `delete` outside `QObject`s handed to a parent and `std::make_unique`.
- Containers of pixels are `std::vector` or `std::array`; views into them are `std::span`. No C arrays, no pointer arithmetic outside the pixel kernels, and there only with a `NOLINT` naming the check and the reason.
- `const` everywhere it can go, including locals. Member functions that do not change state are `const`.
- `[[nodiscard]]` on every function whose result means something, and on every type returned as an error.
- `enum class` only. No implicit conversions: single-argument constructors are `explicit`.
- Sizes and indexes of pixels are `int` (Qt's geometry types are `int`), checked against overflow where a product can exceed it (see [security](#security)); counts from the standard library stay `std::size_t`. Conversions between them are explicit, through one helper that asserts the range.
- `auto` when the type is on the same line or is an iterator; the type written out otherwise.
- Lambdas capture by name, never `[=]` or `[&]` in code that outlives the call.
- Macros only where Qt requires them (`Q_OBJECT`, `Q_PROPERTY`…).
- Functions do one thing and fit on a screen; when they do not, the part that does not fit gets a name.

## Qt usage

- **Widgets, not QML.** The interface is Qt Widgets. QML is out until a decision in the plan says otherwise.
- **Ownership by parent.** Every `QObject` created in the UI gets a parent at construction. Top-level windows are owned by the composition root.
- **Connections** use the pointer-to-member syntax and always name a receiver (`QT_NO_CONTEXTLESS_CONNECT` enforces it). No `SIGNAL()`/`SLOT()` strings.
- **Strings.** Text shown to people goes through `tr()`. Other literals are `u"..."_s` (`QStringLiteral` only where the literal operator cannot be used).
- **Model/view** for every list or tree a person sees; no `QListWidget` with items filled by hand.
- **No blocking the interface thread.** Anything that can take more than a frame (opening, saving, applying an adjustment to a whole layer, checking for updates) runs off it and reports back through a queued signal; the window shows progress and stays usable.
- **Platform differences** live in infrastructure, behind a port, or in `click_ui` behind one small function per difference. No `#ifdef Q_OS_*` scattered through widgets.
- **High DPI** is handled by Qt; the code works in device-independent pixels and only the canvas adapter deals with the device pixel ratio.
- **Shortcuts** use `QKeySequence` standard keys when one exists (`QKeySequence::Open`), so each system gets its own; the README's table is the specification for the rest.

## Errors

- **Failures that can happen** (a damaged file, a format we do not read, a full disk, no network) are values: functions return `std::expected<T, Error>`, where `Error` is a small type with a code and the details needed to tell the person what happened. The UI turns it into a message; nothing below the UI writes text for people.
- **Bugs** (a broken invariant, an index out of range in our own code) are `Q_ASSERT` or `assert`, which stop debug and sanitizer builds. They are never caught and turned into messages.
- **Our code does not throw.** Exceptions from the standard library or Qt (for example `std::bad_alloc` while opening a huge picture) are caught once, at the use-case boundary that started the operation, and become an `Error`. No `catch (...)` that swallows anything elsewhere.
- No error is ignored: `[[nodiscard]]` and clang-tidy see to it. Ignoring a result on purpose takes a `static_cast<void>` and a comment saying why.

## Security

Pictures come from anywhere, including the internet. Every file is untrusted until it is fully read.

- **Readers check every length, offset and count** against what is left of the input before using it, through one bounds-checked byte reader. No `memcpy` from file data without that check.
- **Limits before allocation.** Width and height are at most 30 000 px (the PSD limit), layers at most 8 000, and `width × height × 4` is computed in 64 bits and checked against a memory limit before any buffer is allocated. Compressed data that claims to unpack larger than its declared size is rejected.
- **Qt's image readers get the same limit:** `QImageReader::setAllocationLimit` is set explicitly from the same constant, not left to Qt's default.
- **Fuzzing.** The PSD reader, and every reader written by hand after it, has a libFuzzer target run in CI. A crash found by a fuzzer becomes a test with the input that caused it.
- **The update check** talks only HTTPS to the release origin, sends nothing about the person or their pictures, and treats the answer as untrusted text (a version number is parsed, never evaluated). A test build may point it at `127.0.0.1` only, as Voges Updater does. Installing is Voges Updater's job, with its signature check; Click never downloads or runs an installer itself.
- **No shell.** Starting another program uses `QProcess` with an argument list, never a command line built from strings.
- **Temporary files** are created with `QTemporaryFile` or `QSaveFile`. Saving goes through `QSaveFile`, so a crash in the middle never leaves a half-written picture in place of the old one.

## Performance

- **The budget is a frame: 16.7 ms.** Anything the interface waits for while painting, zooming, panning or dragging a slider fits in it on the reference machines, or it moves off the interface thread.
- **Measure first.** No optimization without a number from the benchmark that shows the problem and a number that shows it gone. Both go in the pull request.
- **The benchmark runs in CI** on every pull request that touches `click_domain`, `click_application` or the canvas adapter, and a step more than 10 % slower than `main` fails the check.
- **Only what changed is redrawn:** the compositor works on dirty regions, and the canvas updates the GPU tiles of that region only.
- **No allocation in a pixel loop.** Buffers are allocated before the loop and reused.
- **Undo keeps only changed tiles** and has a memory budget; a step that does not fit drops the oldest steps, never the current one.
- SIMD and hand-written vector code come only after a measured need, in the domain's pixel kernels, with a plain version kept for tests to compare against.

## Concurrency

- The domain and the application are single-threaded and have no locks. Parallel work happens in infrastructure: the compositor's tiles are independent, so the thread-pool adapter runs one tile per task and joins before returning.
- Shared state between threads is immutable, or owned by one thread and handed over by queued signal. No shared mutable state with a mutex unless a measurement shows the alternative is too slow, and then it is tested under ThreadSanitizer.
- Long operations can be cancelled: they take a cancellation token checked between tiles.

## Tests

- **Every rule has a test, and every bug fix starts with the test that fails without it.**
- **Domain and application tests** use only plain values and hand-written fakes of the ports. They run in milliseconds and need no display.
- **Infrastructure tests** use real files (in `native/tests/fixtures`, each with a line in its `README.md` saying where it came from) and real Qt classes.
- **UI tests** use `QTest` to click, type and drag on real widgets, and check what the application received, not how the widget looks.
- **Pixels are compared exactly** unless the operation is defined with rounding; then the tolerance is one step per channel, written in the test.
- **Fakes, not mocks.** A fake is a small class implementing the port. No mocking framework.
- Test names say the behavior: `mergeDownKeepsTheLowerLayersBlendMode`, not `testMerge2`.
- While 1.x exists, a Dart test is ported before the code it covers, and the port keeps its cases.

## Comments and documentation

- **Code is in English. Comments are in Portuguese**, short, and only for decisions the code cannot show: a rule of the business, a limit chosen on purpose, a workaround with the reason and, when there is one, the link to the bug.

  ```cpp
  // o PSD limita a 30 000 px; acima disso é PSB, que ainda não lemos
  constexpr int maxPictureSide = 30'000;
  ```

  Never a comment that repeats what the code says. If the code needs one to be understood, the code changes instead.
- A header documents, in one or two lines, the contract a caller cannot see from the signature: what an argument must be, what a failure means, what the function will not do.
- Documents in `docs/` are in English, like the rest of the repository, and are updated in the same pull request as the change they describe.

## Languages of the interface

- Every text a person sees is in `tr()`, with a disambiguation comment when one English word has two meanings in Portuguese or Spanish.
- No text is built by gluing sentences together; whole sentences with `%1` placeholders, so each language can order them its own way. Plurals use `tr()`'s count argument.
- The `.ts` files are updated by `lupdate` in the same pull request as the text, and a pull request with untranslated strings fails CI.

## Git and pull requests

- Every change starts on a branch from an up-to-date `main`: `feature/what-is-being-built` or `fix/what-is-being-fixed`. Nothing is committed to `main` directly.
- Commits follow [Conventional Commits](https://www.conventionalcommits.org/) (`feat(canvas): …`, `fix(psd): …`), in Portuguese.
- Before merging, the branch is rebased on `main` and the test suite runs again after the rebase.
- A pull request does one thing, says why in its description, and includes the benchmark numbers when it touches performance.

## Definition of done

A change is done when all of these hold:

1. It builds without warnings on the three systems, and the format, clang-tidy and clazy checks pass.
2. Its tests exist, pass, and pass under the sanitizers.
3. No layer uses one it must not (the build proves it).
4. Untrusted input it adds is bounds-checked and, for a new reader, fuzzed.
5. The benchmark is not slower, or the pull request says why it is acceptable.
6. Every new text is translated into Portuguese and Spanish.
7. The docs it affects are updated, including the parity checklist of [plan.md](plan.md#parity-checklist) when it closes a line.
