#!/usr/bin/env bash
# Builds the Windows executable from WSL and drops the deployed, self-contained
# package into builds/windows/.
#
# Run from the repo root:  ./scripts/build-windows.sh
#
# Why it is this convoluted rather than just `cmake --preset windows`: three
# separate limitations, each of which silently produces no output.
#
#   1. MinGW cannot read sources over \\wsl.localhost. Given a UNC path, g++
#      fails with no diagnostic at all, so the tree is staged onto C: first.
#   2. Launching g++.exe straight from a WSL shell gives it an argv[0] of
#      /mnt/c/..., which breaks GCC's self-relocation: it then cannot find
#      cc1plus and dies. Everything therefore runs inside cmd.exe.
#   3. cc1plus.exe lives in libexec/ while the DLLs it needs live in bin/, so
#      the MinGW bin has to be on PATH or cc1plus exits with 0xC0000135
#      (STATUS_DLL_NOT_FOUND) and prints nothing.
set -euo pipefail

REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

# Override these if Qt lives somewhere else. Drive-letter form, forward slashes.
QT_WIN_ROOT="${QT_WIN_ROOT:-C:/Qt/6.10.0/mingw_64}"
MINGW_ROOT="${MINGW_ROOT:-C:/Qt/Tools/mingw1310_64}"
NINJA_DIR="${NINJA_DIR:-C:/Qt/Tools/Ninja}"
CMAKE_DIR="${CMAKE_DIR:-C:/Qt/Tools/CMake_64/bin}"

STAGE_WIN="${STAGE_WIN:-C:/slicraft-win}"
STAGE="/mnt/$(echo "${STAGE_WIN:0:1}" | tr 'A-Z' 'a-z')${STAGE_WIN:2}"   # C:/foo -> /mnt/c/foo
CMD="/mnt/c/Windows/System32/cmd.exe"

to_backslash() { echo "${1//\//\\}"; }

echo "==> staging source to ${STAGE_WIN}"
rm -rf "$STAGE"
mkdir -p "$STAGE"
tar --exclude=.git --exclude=builds --exclude='*.log' -cf - -C "$REPO" . | tar -xf - -C "$STAGE"

echo "==> writing build.bat"
cat > "$STAGE/build.bat" <<EOF
@echo off
set PATH=$(to_backslash "$MINGW_ROOT")\bin;$(to_backslash "$NINJA_DIR");$(to_backslash "$CMAKE_DIR");$(to_backslash "$QT_WIN_ROOT")\bin;%PATH%
set QT_WIN_ROOT=$QT_WIN_ROOT
set MINGW_ROOT=$MINGW_ROOT
cd /d $(to_backslash "$STAGE_WIN") || exit /b 1
cmake --preset windows || exit /b 1
cmake --build --preset windows || exit /b 1
windeployqt.exe --release --no-translations $(to_backslash "$STAGE_WIN")\builds\windows\Slicraft.exe || exit /b 1
echo BUILD_OK
EOF

echo "==> building"
# cd onto a native path first: cmd.exe refuses a UNC working directory.
# Keep the whole log: the build is meant to stay warning-free, and truncating
# the output here would hide exactly the compiler diagnostics that prove it.
BUILD_LOG="$(mktemp)"
( cd "$STAGE" && "$CMD" /c "$(to_backslash "$STAGE_WIN")\build.bat" ) | tr -d '\r' | tee "$BUILD_LOG"

if [ ! -f "$STAGE/builds/windows/Slicraft.exe" ]; then
    echo "ERROR: no Slicraft.exe produced" >&2
    exit 1
fi

if grep -qiE '^[^ ].*(warning|error):' "$BUILD_LOG"; then
    echo
    echo "WARNING: the compiler emitted diagnostics:" >&2
    grep -iE '(warning|error):' "$BUILD_LOG" >&2
fi
rm -f "$BUILD_LOG"

echo "==> collecting into builds/windows"
rm -rf "$REPO/builds/windows"
mkdir -p "$REPO/builds/windows"
cp -r "$STAGE/builds/windows/." "$REPO/builds/windows/"
# Keep only what is needed to run: drop the build system's own bookkeeping and
# the loose .qm files, which are already embedded in the executable's resources.
( cd "$REPO/builds/windows" && rm -rf CMakeFiles .qt .cmake Slicraft_autogen assets \
    .ninja_deps .ninja_log build.ninja cmake_install.cmake CMakeCache.txt \
    qrc_assets.cpp Slicraft_en_US.qm Slicraft_fr_FR.qm )

echo "==> done: $(du -sh "$REPO/builds/windows" | cut -f1) in builds/windows"
echo "    Windows refuses to execute from \\\\wsl.localhost, so copy the folder"
echo "    onto a Windows drive to run it. It was verified running from ${STAGE_WIN}."
