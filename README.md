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
* `CMakeLists.txt` — CMake build configuration file.

## Building and Running

### Prerequisites
* A C++ compiler with C++ support.
* **Qt 5** or **Qt 6** framework.
* CMake (version 3.5 or higher).

### Build with CMake
Clone the repository and build the project using CMake:

```bash
mkdir build
cd build
cmake ..
cmake --build .
