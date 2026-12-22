# Slicraft (C++ / Qt)

A lightweight Qt application designed for visualizing and experimenting with **SLIC (Simple Linear Iterative Clustering) superpixel segmentation**. The project features adjustable parameters, real-time boundary rendering, and an intuitive image workspace.

## Features

* **Superpixel Segmentation:** Interactive implementation of the SLIC algorithm for image segmentation.
* **Customizable Parameters:** Fine-tune algorithm settings directly through the graphical user interface (GUI).
* **Boundary Rendering:** Real-time visualization of superpixel boundaries over loaded images.
* **Multi-language Support:** Built-in localization files (`.ts`) for English and French.

## Project Structure

* `src/` — Core implementation files and application logic.
* `include/` — Header files and class declarations.
* `assets/` — Static assets bundled into the binary via `assets/assets.qrc`:
  * `assets/icons/` — Application icons.
  * `assets/styles/` — Qt stylesheet (`customStyle.qss`).
  * `assets/i18n/` — Translation sources (`Slicraft_en_US.ts`, `Slicraft_fr_FR.ts`).
* `builds/` — Build output, one directory per target platform (`builds/linux`, `builds/windows`); the finished executable sits at the root of each. Not tracked in git.
* `tests/` — Qt Test suite for the SLIC algorithm.
* `CMakeLists.txt` / `CMakePresets.json` — CMake build configuration.

## Building and Running

### Prerequisites
* A C++17 compiler.
* **Qt 6.5** or newer — `Core`, `Concurrent`, `Widgets`, `Svg` and `LinguistTools`.
* CMake 3.21 or higher (required by the presets) and Ninja.

### Build with CMake
Clone the repository and build the project using CMake:

```bash
cmake --preset linux
cmake --build --preset linux
./builds/linux/Slicraft
```

### Tests

The algorithm has a Qt Test suite, enabled through `BUILD_TESTING` so an ordinary build does not need the Qt `Test` module:

```bash
cmake --preset tests
cmake --build --preset tests
ctest --preset tests
```

### Windows build

From WSL, with Qt for Windows and the MinGW toolchain installed under `C:\Qt` (see `CLAUDE.md` for the `aqt` commands):

```bash
./scripts/build-windows.sh
```

This produces a self-contained `builds/windows/` — `Slicraft.exe` with the Qt DLLs and plugins deployed next to it. Copy the folder to a Windows drive to run it; Windows will not execute binaries directly from the WSL share.
