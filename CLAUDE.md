# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project

**Slicraft** — Qt 6 desktop GUI for experimenting with SLIC (Simple Linear Iterative Clustering) superpixel segmentation: load an image, tune parameters in the side panel, apply, and view the result. Two display modes stack independently: boundaries traced over the picture, and every superpixel flattened to its mean colour.

The app was previously called `SLIC_App`; the CMake project/target, the executable, the translation files (`assets/i18n/Slicraft_*.ts`) and the GitHub repo all use `Slicraft` now. `SLIC`/`SLICConfig`/`SLICOutput` in the source refer to the *algorithm*, not the app — do not rename those.

## Build

CMake + Qt 6.5+ (`Core`, `Concurrent`, `Widgets`, `Svg`, `LinguistTools`), plus `Test` for the test suite. No linter or CI exists.

`src/slic.cpp` builds into a static `slic` library that both the application and the tests link, so the "no widget dependencies below this line" rule is enforced by the build graph rather than by convention — adding a widget include to the algorithm now fails to link the tests.

`Concurrent` drives the `parallelFor` helper in `slic.cpp`, which splits a row range into roughly four chunks per core and runs them on the global pool.

`Svg` is a runtime dependency, not a source one: nothing includes a QtSvg header, but the stylesheet points `image:` properties at `.svg` resources and `QImageReader` can only decode those once the `qsvg` image-format plugin is loaded. Linking the module is what makes `windeployqt` bundle that plugin. On Linux nothing extra is needed: nixpkgs ships qtsvg as its own derivation, but the user profile merges every module's `lib/qt-6/plugins` into one directory, and `QT_PLUGIN_PATH` from the NixOS config already points there.

Build trees live under `builds/`, one directory per target platform, and the finished executable sits at the root of each (`builds/linux/Slicraft`). `builds/` is gitignored — binaries are published through GitHub Releases, not committed.

```bash
cmake --preset linux
cmake --build --preset linux
QT_QPA_PLATFORM=offscreen ./builds/linux/Slicraft   # drop the prefix under WSLg
```

No dev shell is needed. This machine is NixOS/WSL2 with Qt 6.11.1 and gcc 15.3 from home-manager, and Qt resolves straight out of `/etc/profiles/per-user/progme`, which `CMAKE_PREFIX_PATH` already points at.

That only holds because `modules/core/profile-paths.nix` in `~/.nixos-config` adds `/include`, `/libexec`, `/mkspecs`, `/modules` and `/metatypes` to `environment.pathsToLink`. NixOS links none of those by default, and without them `find_package(Qt6)` finds the CMake config and then dies resolving `Qt6::syncqt` to a file the prefix never linked. The project used to carry a `shell.nix` that worked around it by overwriting `CMAKE_PREFIX_PATH` with raw store paths; if a bare `cmake` ever starts failing on `Qt6::syncqt` again, the profile regressed — fix it there rather than reintroducing a shell.

Use `-G Ninja`, or the presets, if invoking CMake directly: `make` is not installed here, so the default generator fails with `CMAKE_MAKE_PROGRAM is not set`.

### Tests

`tests/test_slic.cpp` covers the algorithm layer with Qt Test. They are opt-in through `BUILD_TESTING`, which the `tests` preset turns on, so the ordinary `linux` and `windows` builds never need the Qt Test module:

```bash
cmake --preset tests
cmake --build --preset tests
ctest --preset tests          # or run builds/tests/tests/test_slic directly for per-case output
```

What is worth knowing before editing them:

- The suite asserts *exact* pixel values for the renderers, including that `drawBoundaries` leaves the outermost row and column untouched — its loops run `1 .. height-1` because the 4-neighbour lookup would otherwise read out of bounds. Widening those loops is a behaviour change and the test will say so.
- `renderersWriteEveryRowOfASharedImage` is the regression guard for the copy-on-write detach race. It deliberately holds a second `QImage` handle so the buffer is shared and `bits()` genuinely has to detach, and it picks row colours whose mean matches no row, so a band of untouched rows cannot pass unnoticed. Do not "simplify" it to a uniform fill — that would make it unable to fail.
- `applyRejectsUnusableInput` is a data-driven table, and each row corresponds to an early return in `apply()`. The `zero iterations` row exists because the k-means loop runs `iterations` times, so without a guard the function returned an output that `isValide()` called true while every label was still `-1`.
- The CIELAB cases use the published sRGB/D65 reference values, so they also catch a wrong colour matrix, not just a refactor.

The build is warning-free; keep it that way.

**`qWarning()` output is invisible by default here.** The nixpkgs Qt is built with journald support, so when stderr is not a terminal — any piped command — Qt routes messages to the journal instead and the run looks silent. Prefix `QT_FORCE_STDERR_LOGGING=1` whenever you need to see what the app is reporting; a run without it proves nothing about whether warnings fired.

### Windows target

Working. `./scripts/build-windows.sh` produces a deployed, self-contained `builds/windows/` (about 60 MB: `Slicraft.exe` plus the Qt DLLs and plugins). Verified running on Windows from `C:\slicraft-win`.

Do not run `cmake --preset windows` by hand from WSL — it cannot work. The script exists because three separate limitations each make the build fail *silently*, with no diagnostic:

- **MinGW cannot read sources over `\\wsl.localhost`.** Handed a UNC path, `g++` exits with no message at all, so the script stages the tree onto `C:` first. `cmd.exe` additionally refuses a UNC working directory outright.
- **`g++.exe` launched straight from a WSL shell gets `argv[0]` of `/mnt/c/...`**, which breaks GCC's self-relocation: it cannot find `cc1plus` and reports `CreateProcess: No such file or directory`. Everything therefore runs inside `cmd.exe`.
- **`cc1plus.exe` lives in `libexec/` while the DLLs it needs live in `bin/`.** Without the MinGW `bin` on `PATH` it exits with `0xC0000135` (`STATUS_DLL_NOT_FOUND`) and prints nothing — `g++` then just produces no object file.

Two more things worth knowing:

- **Windows refuses to execute anything from `\\wsl.localhost`** (`Access is denied`), so the package in `builds/windows/` cannot be launched in place; copy it to a Windows drive. This is also why it is a release artifact rather than something to double-click from the repo.
- `windeployqt` runs with `--no-translations`. Qt's own `qtbase_*.qm` would only translate stock dialog buttons, and `main.cpp` never installs a translator for them; the app's own translations are embedded in the executable's resources, so the loose `.qm` files are pruned from the package.

Cross-compiling from Nix was tried and abandoned. `pkgsCross.mingwW64.qt6.qtbase` does not even evaluate: `libGL` (`libglvnd`, Linux-only) sits in `propagatedBuildInputs` unconditionally, although Windows Qt uses WGL and never needs it. Filtering that out with an overlay just moves the failure one step on, to `python3`, which nixpkgs marks `broken` for Windows. `qtbase/default.nix` has `isMinGW` branches, so someone started this, but it is not finished and not covered by CI. Do not retry this without a lot of time.

The supported route is Qt's own MinGW build on the Windows host, driven over WSL interop. Install it from WSL — no Qt account and no Python on the Windows side needed:

```bash
# Qt 6.11.1 has NO official win64_mingw build; 6.10.0 is the newest that does.
nix-shell -p aqtinstall --run 'aqt install-qt windows desktop 6.10.0 win64_mingw -O /mnt/c/Qt'
nix-shell -p aqtinstall --run 'aqt install-tool windows desktop tools_mingw1310 -O /mnt/c/Qt'
nix-shell -p aqtinstall --run 'aqt install-tool windows desktop tools_cmake -O /mnt/c/Qt'
nix-shell -p aqtinstall --run 'aqt install-tool windows desktop tools_ninja -O /mnt/c/Qt'
```

Notes on those four commands, each of which cost a wrong first attempt:

- **No `-m qttools`.** For 6.10.0 `qttools` is part of the base `win64_mingw` package and is not an installable module, so passing it fails the whole command with `The packages ['qttools'] were not found`. `lrelease.exe` and `Qt6LinguistTools` arrive either way.
- **`tools_mingw1310`, not a newer one.** Qt 6.10 is built against MinGW-w64 13.1 (its supported-platforms table says so, and the `libstdc++-6.dll` it ships is dated May 2023, matching GCC 13.1.0). The MinGW major version has to match Qt's or the C++ ABI will not line up. Newer `tools_mingw1510` exists and belongs to Qt 6.12.
- **`tools_cmake` and `tools_ninja` are needed too.** The build has to be driven by Windows-native CMake and Ninja; aqt installs only what is asked for, unlike the official Qt installer.
- The Windows binary therefore runs Qt 6.10.0 while the Linux one is 6.11.1.

Extracting MinGW onto `/mnt/c` takes a while — roughly 45 MB/min through the 9P share, for about 1.5 GB.

`aqt` extracts the toolchain with no execute bit on some files, which is why `ninja.exe` needed a `chmod +x` before WSL could launch it. `/mnt/c` is mounted with `metadata`, so `chmod` sticks.

With those installed, the whole Windows build is one command from the repo root:

```bash
./scripts/build-windows.sh
```

Override `QT_WIN_ROOT`, `MINGW_ROOT`, `NINJA_DIR`, `CMAKE_DIR` or `STAGE_WIN` by environment if anything moves. Note that passing env vars to the Windows side needs `WSLENV` — plain `export` does not reach a Windows process, which is why the script bakes them into the generated `build.bat` instead.

`windeployqt` is what makes the result self-contained — without it the `.exe` cannot start outside the Qt install, since the Qt DLLs and the `platforms/qwindows.dll` plugin have to sit next to it.

Generated files that are gitignored and only exist after a build: `ui_window.h` (from `src/window.ui`), `qrc_*.cpp`, `moc_*.cpp`, and the `.qm` translation binaries. Do not hand-edit them; edit `src/window.ui` in Qt Designer or as XML instead.

## Architecture

Three layers, deliberately separated — the algorithm has no Qt widget dependencies:

- **`src/slic.{h,cpp}`** — pure algorithm. `SLIC::apply(QImage)` converts RGB→CIELAB (`convertRGBtoLAB`), seeds centers on a grid of `spacing` px (`initializeCenters`), then runs `kMeans`. Returns `SLICOutput` (flat `labels` vector indexed `y*width + x`, plus dimensions). Pixel data is flat (`std::vector<LAB>`, same indexing) and `LAB` holds floats.

  The assignment step runs **per pixel, not per center**. A pixel only competes for the 3×3 block of centers around its own seeding cell — `centerGridCount()` is the shared arithmetic that maps between the two — which bounds the search the way the classic `±spacing` window does, while letting rows be split across cores without two centers racing to write the same label. Distances are compared squared; `sqrt` cannot change which center wins. The compactness/spacing ratio is hoisted out of the loop.   **Writing to a `QImage` from several threads needs the detach done first.** `scanLine()` is non-const and triggers the copy-on-write detach on first call; calling it from worker threads means they race on that detach, and rows written before it lands go into the buffer that is about to be discarded. The symptom is a *partially* processed image — a band of correct rows, the rest untouched — which reads like an algorithm bug and is not one. `drawBoundaries` and `fillAverageColour` therefore take `bits()` and `bytesPerLine()` on the calling thread and index the buffer by hand. `constScanLine()` does not detach and is safe to call concurrently.

Two free functions render an `SLICOutput`: `drawBoundaries(output, original, colour)` compares each pixel's label against its 4-neighbours in the flat vector and paints mismatches, and `fillAverageColour(output, original)` averages the RGB of every label and repaints each pixel with its cluster mean. Both return a new `QImage` and leave the original alone, which is what lets `Window` compose them — fill first, then trace boundaries over the filled result.
- **`src/image.{h,cpp}`** — `ImageView`, a `QGraphicsView` subclass promoted inside `window.ui` (so it is constructed by `ui->setupUi`, not by `Window`). Owns its `QGraphicsScene`, implements multiplicative wheel-zoom (0.05–20×, anchored under the cursor via `AnchorUnderMouse`) and right/middle-button drag-to-pan via scrollbar offsets. `renderImage()` repopulates the scene, and keeps the current transform when the new image matches the previous size so that re-applying SLIC does not jump the viewport. `drawBackground()` paints the chequerboard in *viewport* coordinates, so the squares do not scale with the scene.
- **`src/theme.{h,cpp}`** — `Theme` owns the application stylesheet. `ThemePalette` is a flat bag of colour tokens; `expand()` substitutes them into the QSS template (longest token name first, since `@accent` is a prefix of `@accentHover`). `Mode::System` follows `QStyleHints::colorScheme()` and stays connected to `colorSchemeChanged`; a session without an XDG appearance portal — WSLg included — reports `Unknown`, which resolves to dark. The choice persists in `QSettings` under `appearance/mode`, which is why `main.cpp` sets the organization and application name.
- **`src/window.{h,cpp}`** — `Window` (`QMainWindow`) wires UI to the other three. `getConfig()` reads the spin boxes/checkbox into a `SLICConfig`; `on_ApplyButton_clicked()` (auto-connected by name) runs SLIC and renders. Menu actions are connected explicitly in the constructor. `syncTheme()` pushes canvas colours into `ImageView` and ticks the right Appearance action.

`SLICConfig` (iterations, spacing, compactness, showBoundaries, fillAverage) is the single parameter object passed from UI → algorithm. Widget object names in `window.ui` (`ApplyButton`, `IterationsBox`, `SpacingBox`, `CompactnessBox`, `BoundariesBox`, `AverageBox`, `ImageViewer`, plus `ParamsWidget`/`PropertiesWidget`/`ParamsLabel`/`ParamsSubLabel`, which the stylesheet selects by id) are load-bearing — renaming one breaks `getConfig()`, the auto-connected slot, or the theme.

## Resources and i18n

All static assets live under `assets/`, split by kind: `assets/icons/`, `assets/styles/`, `assets/i18n/`.

`assets/assets.qrc` mounts the hand-written assets (stylesheet, icons) under the `:/assets` prefix, so paths are `:/assets/styles/customStyle.qss` and `:/assets/icons/icon-32.ico`. Translations are *not* listed in the `.qrc` — `qt_add_translations` compiles `assets/i18n/*.ts` into `.qm` files in the build tree and embeds them itself via `RESOURCE_PREFIX "/assets/i18n"`, which is why `main.cpp` and `window.h` both resolve translations under `:/assets/i18n/Slicraft_<locale>`.

`main.cpp` picks a translation from the system locale; `Window::applyTranslation()` swaps translators at runtime from the Languages menu and calls `ui->retranslateUi(this)`. Both paths must stay in sync with `RESOURCE_PREFIX` in `CMakeLists.txt`.

**`assets/styles/customStyle.qss` is a template, not a finished sheet.** Every `@token` in it is substituted by `ThemePalette::expand()` before the sheet reaches `qApp->setStyleSheet()`; the file is never applied verbatim, and `main.cpp` no longer loads it. Adding a `@token` to the QSS means adding a matching field in `ThemePalette` *and* an entry in `tokens()` — otherwise the literal `@name` survives into the sheet and Qt silently drops the entire declaration (`expand()` emits a `qWarning` when it spots leftovers).

Two styling rules worth preserving, both learned from the sheet this one replaced: never write a blanket `QWidget { background: ... }` (it repaints every internal sub-widget, including scroll-area viewports and spin-box line edits), and keep colours out of `window.ui` — an inline `<palette>` plus `autoFillBackground` beats the stylesheet and strands that widget in the old theme. Plain `QWidget` containers additionally need `setAttribute(Qt::WA_StyledBackground, true)` before QSS backgrounds apply to them at all; `Window`'s constructor does this for `ParamsWidget` and `PropertiesWidget`.

Both `.ts` files cover all 29 translatable strings in the `Window` context and are hand-maintained — they carry no `<location>` annotations, since they were written without `lupdate`. Run `cmake --build build --target update_translations` to re-scan the sources and add them; `release_translations` (the `.qm` step) is the only translation target built by default, so a normal build will not rewrite the `.ts` files.

When adding a user-visible string:

- Wrap it in `tr()`. The `QFileDialog` titles and filter in `onActionOpenImage()` and `onActionSaveImage()` are the only translatable strings that live in C++ rather than `window.ui`. Both dialogs deliberately pass the *same* filter string, so it stays one entry in the `.ts` files rather than two saying the same thing.
- Qt matches translations on the *exact* source string, whitespace included, and a mismatch silently disables the translation with no build error. The two multi-line tooltips in `window.ui` used to carry a trailing space before the newline; it has been removed from the `.ui` and from both `.ts` files together. Copy sources verbatim out of the `.ui` rather than retyping them.
- The window title is `<string notr="true">Slicraft</string>`: it is the product name and is deliberately excluded from translation.

## Conventions

- Headers in `include/`, implementations in `src/`, matching basenames; include-path is `include/` (`#include "slic.h"`, not a relative path).
- Constructor parameters use a leading double underscore (`__config`, `__r`) to distinguish them from members. Keep this when editing existing structs.
- Errors surface via `qWarning()` and an early return — the app never throws or shows message boxes.
