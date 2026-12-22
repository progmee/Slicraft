# Development shell for Slicraft.
#
# The Qt 6 CMake package in the aggregated home-manager profile is broken
# (Qt6CoreToolsTargets.cmake references files the symlink farm does not expose,
# so find_package sets Qt6Core_FOUND to FALSE). Inside this shell the nixpkgs
# CMake setup hook puts the real store paths on CMAKE_PREFIX_PATH instead, so
# plain `cmake --preset linux` works without hardcoding store hashes.
#
#   nix-shell
#   cmake --preset linux && cmake --build --preset linux
{
  pkgs ? import <nixpkgs> { },
}:

pkgs.mkShell {
  nativeBuildInputs = [
    pkgs.cmake
    pkgs.ninja
    pkgs.qt6.qttools # lupdate / lrelease, and the LinguistTools CMake package
  ];

  buildInputs = [
    pkgs.qt6.qtbase
    pkgs.qt6.qtsvg # qsvg image-format plugin: the stylesheet loads .svg icons
  ];

  # The environment sets CMAKE_PREFIX_PATH to /etc/profiles/per-user/<user>,
  # the broken aggregate, and that entry wins over anything the setup hooks add.
  # Replace it outright with the real store prefixes. Nix substitutes the hashes
  # here, so this stays correct across Qt updates.
  # Plugins live in each module's own store prefix, and qtbase only searches
  # its own, so an unwrapped binary run from this shell would not find qsvg.
  shellHook = ''
    export CMAKE_PREFIX_PATH="${pkgs.qt6.qtbase}:${pkgs.qt6.qtsvg}:${pkgs.qt6.qttools}"
    export QT_PLUGIN_PATH="${pkgs.qt6.qtbase}/lib/qt-6/plugins:${pkgs.qt6.qtsvg}/lib/qt-6/plugins"
    echo "Slicraft dev shell - Qt ${pkgs.qt6.qtbase.version}, $(cmake --version | head -1)"
  '';
}
