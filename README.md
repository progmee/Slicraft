# Slicraft

![Slicraft banner: a mountain lake at dusk whose right half dissolves into flat-coloured superpixel cells outlined in white](assets/preview/banner.png)

A Qt 6 desktop application for experimenting with SLIC (Simple Linear Iterative Clustering) superpixel segmentation. Load an image, tune the parameters in the side panel, apply, and inspect the result at any zoom.

The algorithm is compiled once as the `slic` static library and depends on no widget code — only `QImage` and `QtConcurrent` — so the separation is enforced by the build graph rather than by convention: a widget include in the algorithm breaks the test link. The two display modes stack independently, boundaries traced over the picture and every superpixel flattened to its mean colour, because both renderers return a new image and leave their input untouched.

## Targets

| CMake target | Output | Notes |
|---|---|---|
| `Slicraft` | `builds/linux/Slicraft`, `builds/windows/Slicraft.exe` | The application. GUI subsystem on Windows, so it has no console |
| `slic` | static library | The algorithm alone; linked by both the application and the tests |
| `test_slic` | `builds/tests/tests/test_slic` | Qt Test suite, built only when `BUILD_TESTING=ON` |

Each platform gets its own tree under `builds/`, with the finished executable at its root. The directory is gitignored — binaries are published through releases, not committed.

## Project Structure

```text
Slicraft/
├── assets
│   ├── i18n
│   │   ├── Slicraft_en_US.ts
│   │   └── Slicraft_fr_FR.ts
│   ├── icons
│   │   ├── check-accent.svg
│   │   ├── check-white.svg
│   │   ├── chevron-down.svg
│   │   ├── chevron-up.svg
│   │   ├── icon-32.ico
│   │   └── Slicraft.rc
│   ├── preview
│   │   └── banner.png
│   ├── styles
│   │   └── customStyle.qss
│   └── assets.qrc
├── include
│   ├── image.h
│   ├── slic.h
│   ├── theme.h
│   └── window.h
├── scripts
│   └── build-windows.sh
├── src
│   ├── image.cpp
│   ├── main.cpp
│   ├── slic.cpp
│   ├── theme.cpp
│   ├── window.cpp
│   └── window.ui
├── tests
│   ├── CMakeLists.txt
│   └── test_slic.cpp
├── CMakeLists.txt
└── CMakePresets.json
```

## Directory Overview

- **`include/`**: Public headers, one per implementation file in `src/`. Reached as `#include "slic.h"` rather than by relative path, because `target_include_directories` exposes the directory; `slic` exports it as `PUBLIC`, which is how the tests see it.
- **`src/`**: Four layers, deliberately separated.
  - **`slic.{h,cpp}`**: The algorithm, with no Qt widget dependency. `SLIC::apply()` converts the image to CIELAB, seeds cluster centers on a grid of `spacing` px, and runs k-means, returning an `SLICOutput` whose `labels` vector is flat and indexed `y * width + x`. Two free functions render that output — `drawBoundaries` traces the seams between clusters, `fillAverageColour` repaints each cluster with its mean colour — and both return a new image, which is what lets `Window` compose them.
  - **`image.{h,cpp}`**: `ImageView`, a `QGraphicsView` promoted inside `window.ui` and therefore constructed by `setupUi`, not by `Window`. Multiplicative wheel zoom from 0.05× to 20× anchored under the cursor, drag-to-pan on the right or middle button, and a chequerboard painted in viewport coordinates so its squares do not scale with the scene. Re-applying SLIC to an image of the same size keeps the current transform instead of resetting the view.
  - **`theme.{h,cpp}`**: `Theme` owns the application stylesheet. The QSS on disk is a template; `ThemePalette::expand()` substitutes its `@token` placeholders before the sheet is applied. `Mode::System` follows `QStyleHints::colorScheme()` and the choice persists in `QSettings`.
  - **`window.{h,cpp}`**: `Window` wires the other three together. `getConfig()` reads the side panel into a `SLICConfig`, `on_ApplyButton_clicked()` runs the algorithm and renders, and `syncTheme()` pushes canvas colours into `ImageView`.
- **`assets/`**: Everything static, split by kind. `assets.qrc` mounts the stylesheet and icons under the `:/assets` prefix. Translations are deliberately *not* listed there — `qt_add_translations` compiles the `.ts` files and embeds the result itself.
- **`tests/`**: Qt Test coverage of the algorithm layer, registered with CTest.
- **`scripts/`**: `build-windows.sh`, which drives the Windows build from WSL. See below for why it is not simply a `cmake --preset` invocation.

### Parameters

`SLICConfig` is the single object passed from the UI to the algorithm. The side panel writes it; nothing else does.

| Field | Widget | Range | Meaning |
|---|---|---|---|
| `iterations` | `IterationsBox` | 1–20, default 5 | k-means refinement passes. More is more accurate and slower |
| `spacing` | `SpacingBox` | 10–500, default 24 | Distance between seeded centers, in pixels. Sets the superpixel size |
| `compactness` | `CompactnessBox` | 1–40, default 10 | Weight of spatial proximity against colour similarity. Higher gives rounder, more uniform cells; lower follows image edges |
| `showBoundaries` | `BoundariesBox` | — | Trace the seams over the image |
| `fillAverage` | `AverageBox` | — | Flatten each superpixel to its mean colour |

The widget object names above are load-bearing: `getConfig()` reads them by name and `on_ApplyButton_clicked()` is auto-connected to `ApplyButton`, so renaming one in Qt Designer silently disconnects it.

### Threading and the copy-on-write detach

The per-pixel passes are split across cores. Two consequences shape the code and are easy to undo by accident.

Assignment runs **per pixel, not per center**. A pixel only competes for the 3×3 block of centers around its own seeding cell, which bounds the search the way the classic ±`spacing` window does while letting rows be handed to different threads — center-major writes would race wherever two search windows overlap.

Writing into a `QImage` from several threads needs the detach done **first**. `scanLine()` is non-const and triggers the copy-on-write detach on its first call, so calling it from workers has each of them race on that detach, and rows written before it lands go into the buffer about to be discarded. The symptom is a partially processed image — a band of correct rows and the rest untouched — which reads like an algorithm bug and is not one. Both renderers therefore take `bits()` and `bytesPerLine()` on the calling thread and index the buffer by hand. `constScanLine()` does not detach and is safe to call concurrently.

### Stylesheet tokens

`assets/styles/customStyle.qss` is never applied verbatim. Every `@token` in it is substituted by `ThemePalette::expand()`, so adding one to the sheet means adding a matching field in `ThemePalette` *and* an entry in `tokens()`. Miss either and the literal `@name` survives into the sheet, at which point Qt silently drops the whole declaration — `expand()` emits a warning when it spots leftovers.

Two rules worth preserving: never write a blanket `QWidget { background: ... }`, which repaints every internal sub-widget including scroll-area viewports and spin-box line edits, and keep colours out of `window.ui`, because an inline palette beats the stylesheet and strands that widget in the old theme. Plain `QWidget` containers additionally need `setAttribute(Qt::WA_StyledBackground, true)` before QSS backgrounds apply to them at all.

## Usage

```bash
# Configure and build
cmake --preset linux
cmake --build --preset linux

# Run
./builds/linux/Slicraft

# Headless, for a smoke check over SSH
QT_QPA_PLATFORM=offscreen ./builds/linux/Slicraft
```

The presets pin the Ninja generator and put each platform's tree under `builds/`. Invoking CMake directly works too, as long as Qt 6 is on `CMAKE_PREFIX_PATH`.

Open an image from **File → Open**, set the parameters, and press **Apply**. Scroll to zoom, drag with the right or middle button to pan. **Appearance** switches between a dark theme, a light one and following the system; **Languages** swaps between English and French at run time.

**File → Save as…** writes out whatever the viewer is currently showing — the source image after Open, the composed result after Apply. A filename typed without an extension gets `.png`, since `QImage::save` picks the format from the suffix and would otherwise fail without saying why.

### Tests

The algorithm layer is covered by [Qt Test](https://doc.qt.io/qt-6/qttest-index.html). They are opt-in through `BUILD_TESTING`, which the `tests` preset turns on, so an ordinary build never needs the Qt `Test` module.

```bash
cmake --preset tests
cmake --build --preset tests

# Through CTest
ctest --preset tests

# Or run the binary directly for per-case output and Qt Test's own flags
./builds/tests/tests/test_slic
./builds/tests/tests/test_slic drawBoundariesMarksTheSeamAndNothingElse
```

The suite asserts exact pixel values rather than shapes: that `drawBoundaries` marks the seam and leaves the outermost row and column alone, that `fillAverageColour` averages per channel, and that the CIELAB conversion matches the published sRGB/D65 reference values. One case, `renderersWriteEveryRowOfASharedImage`, exists purely to catch the detach race described above — it deliberately keeps a second handle on the image so the buffer really is shared, and picks row colours whose mean matches no row, so a band of unwritten rows cannot pass unnoticed.

### Windows build

```bash
./scripts/build-windows.sh
```

This produces a self-contained `builds/windows/` — the executable with the Qt DLLs and plugins deployed beside it by `windeployqt`, roughly 60 MB. Copy the folder onto a Windows drive to run it; Windows refuses to execute binaries from the WSL share.

It is a script rather than a plain `cmake --preset windows` because three separate limitations each make a direct build from WSL fail *silently*, with no diagnostic at all: MinGW cannot read sources over a `\\wsl.localhost` path, `g++.exe` launched from a WSL shell gets an `argv[0]` that breaks GCC's search for its own `cc1plus`, and `cc1plus.exe` lives in `libexec/` while the DLLs it needs live in `bin/`. The script stages the tree onto `C:`, runs everything inside `cmd.exe`, and puts the MinGW `bin` on `PATH`.

Cross-compiling from Nix was tried and does not work: `pkgsCross.mingwW64.qt6.qtbase` does not evaluate, because `libglvnd` is an unconditional dependency even though Windows Qt uses WGL. The Windows binary therefore uses Qt 6.10.0 — the newest release with an official MinGW build.

### Adding things

- **A user-visible string**: wrap it in `tr()` and add it to both `.ts` files. Qt matches translations on the exact source string, whitespace included, and a mismatch disables the translation with no build error — copy the source verbatim out of `window.ui` rather than retyping it.
- **A parameter**: a field on `SLICConfig`, a widget in `window.ui`, and a line in `Window::getConfig()`.
- **A display mode**: a free function in `slic.cpp` taking an `SLICOutput` and returning a new `QImage`, so it composes with the existing two.
- **A test**: a private slot on `TestSlic` in `tests/test_slic.cpp`; CTest picks it up on the next build.

## Prerequisites

- A C++17 compiler.
- **Qt 6.5** or newer — `Core`, `Concurrent`, `Widgets`, `Svg` and `LinguistTools`, plus `Test` for the suite.
- CMake 3.21 or newer, required by the presets, and Ninja.

`Svg` is a runtime dependency rather than a source one: nothing includes a QtSvg header, but the stylesheet points `image:` properties at `.svg` resources, and `QImageReader` can only decode those once the `qsvg` image-format plugin is loaded. Linking the module is what makes `windeployqt` bundle that plugin.

## License

See [LICENSE](LICENSE).
