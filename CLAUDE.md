# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project

**Slicraft** — Qt 6 desktop GUI for experimenting with SLIC (Simple Linear Iterative Clustering) superpixel segmentation: load an image, tune parameters in the side panel, apply, and view superpixel boundaries drawn over the original.

The app was previously called `SLIC_App`; the CMake project/target, the executable, the translation files (`assets/i18n/Slicraft_*.ts`) and the GitHub repo all use `Slicraft` now. `SLIC`/`SLICConfig`/`SLICOutput` in the source refer to the *algorithm*, not the app — do not rename those.

## Build

CMake + Qt 6.5+ (`Core`, `Widgets`, `LinguistTools`). No test suite, linter, or CI exists.

This machine is NixOS/WSL2 with Qt 6.11.1 and gcc 15.3 installed through home-manager, and the plain `cmake -B build` from the README does not work here. Two environment quirks:

- **`make` is not installed, `ninja` is** — pass `-G Ninja` or configure fails with `CMAKE_MAKE_PROGRAM is not set`.
- **The aggregated profile at `/etc/profiles/per-user/progme/lib/cmake` has a broken `Qt6CoreToolsTargets.cmake`** (it references files the symlink farm does not expose), so `find_package(Qt6)` sets `Qt6Core_FOUND` to FALSE. Point `CMAKE_PREFIX_PATH` at the qtbase and qttools store paths directly instead. Both are needed — qttools supplies `LinguistTools`.

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="/nix/store/dvcbal97sr2raljg5f6xsm105ilnyi45-qtbase-6.11.1;/nix/store/sammd641kpbs3yikj6ycgxpay5sdzpdn-qttools-6.11.1"
cmake --build build
QT_QPA_PLATFORM=offscreen ./build/Slicraft   # runs headless; drop the prefix under WSLg
```

The store hashes change whenever the Qt packages are updated — re-resolve them with `readlink -f $(which lrelease)` and `find /nix/store -maxdepth 1 -name '*qtbase-*' -not -name '*.drv'` rather than trusting the paths above. `build*/` is gitignored, so deleting and reconfiguring is safe.

`main.cpp` ignores the return value of `QFile::open` when loading the stylesheet, which is `[[nodiscard]]` in Qt 6.11 — the build emits one `-Wunused-result` warning for it. That is the only warning; the build is otherwise clean.

Generated files that are gitignored and only exist after a build: `ui_window.h` (from `src/window.ui`), `qrc_*.cpp`, `moc_*.cpp`, and the `.qm` translation binaries. Do not hand-edit them; edit `src/window.ui` in Qt Designer or as XML instead.

## Architecture

Three layers, deliberately separated — the algorithm has no Qt widget dependencies:

- **`src/slic.{h,cpp}`** — pure algorithm. `SLIC::apply(QImage)` converts RGB→CIELAB (`convertRGBtoLAB`), seeds centers on a grid of `spacing` px (`initializeCenters`), then runs `kMeans` restricted to a `±spacing` window around each center. Returns `SLICOutput` (flat `labels` vector indexed `y*width + x`, plus dimensions). The free function `drawBoundaries(output, original, colour)` compares each pixel's label against its 4-neighbours in the flat vector and paints mismatches — it returns a new `QImage` and does not mutate the original.
- **`src/image.{h,cpp}`** — `ImageView`, a `QGraphicsView` subclass promoted inside `window.ui` (so it is constructed by `ui->setupUi`, not by `Window`). Owns its `QGraphicsScene`, implements wheel-zoom (0.1–10×) and right-button drag-to-pan via scrollbar offsets. `renderImage()` clears and repopulates the scene.
- **`src/window.{h,cpp}`** — `Window` (`QMainWindow`) wires UI to the other two. `getConfig()` reads the spin boxes/checkbox into a `SLICConfig`; `on_ApplyButton_clicked()` (auto-connected by name) runs SLIC and renders. Menu actions are connected explicitly in the constructor.

`SLICConfig` (iterations, spacing, compactness, showBoundaries) is the single parameter object passed from UI → algorithm. Widget object names in `window.ui` (`ApplyButton`, `IterationsBox`, `SpacingBox`, `CompactnessBox`, `BoundariesBox`, `ImageViewer`) are load-bearing — renaming one breaks `getConfig()` or the auto-connected slot.

## Resources and i18n

All static assets live under `assets/`, split by kind: `assets/icons/`, `assets/styles/`, `assets/i18n/`.

`assets/assets.qrc` mounts the hand-written assets (stylesheet, icons) under the `:/assets` prefix, so paths are `:/assets/styles/customStyle.qss` and `:/assets/icons/icon-256.png`. Translations are *not* listed in the `.qrc` — `qt_add_translations` compiles `assets/i18n/*.ts` into `.qm` files in the build tree and embeds them itself via `RESOURCE_PREFIX "/assets/i18n"`, which is why `main.cpp` and `window.h` both resolve translations under `:/assets/i18n/Slicraft_<locale>`.

`main.cpp` applies the stylesheet globally at startup and picks a translation from the system locale; `Window::applyTranslation()` swaps translators at runtime from the Languages menu and calls `ui->retranslateUi(this)`. Both paths must stay in sync with `RESOURCE_PREFIX` in `CMakeLists.txt`.

Both `.ts` files cover all 21 translatable strings in the `Window` context and are hand-maintained — they carry no `<location>` annotations, since they were written without `lupdate`. Run `cmake --build build --target update_translations` to re-scan the sources and add them; `release_translations` (the `.qm` step) is the only translation target built by default, so a normal build will not rewrite the `.ts` files.

When adding a user-visible string:

- Wrap it in `tr()`. The `QFileDialog` title and filter in `onActionOpenImage()` are the only translatable strings that live in C++ rather than `window.ui`.
- Qt matches translations on the *exact* source string. Two tooltips in `window.ui` are multi-line and contain a trailing space before the newline, so copy sources verbatim out of the `.ui` instead of retyping them — a stray space silently disables the translation with no build error.
- The window title is `<string notr="true">Slicraft</string>`: it is the product name and is deliberately excluded from translation.

## Conventions

- Headers in `include/`, implementations in `src/`, matching basenames; include-path is `include/` (`#include "slic.h"`, not a relative path).
- Constructor parameters use a leading double underscore (`__config`, `__r`) to distinguish them from members. Keep this when editing existing structs.
- Errors surface via `qWarning()` and an early return — the app never throws or shows message boxes.
