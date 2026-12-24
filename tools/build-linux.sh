#!/usr/bin/env bash
# The Linux build of the port, from your own copy of the game.
#
#   bash tools/build-linux.sh            # -> build/linux/sh3
#   bash tools/build-linux.sh --appimage # the same, then tools/make-appimage.sh
#
# It needs: Python 3 with the requirements (tools/regen.sh has already turned your sh3.exe into src/recomp/gen),
# CMake, Ninja, a C compiler, and SDL2's development files (libsdl2-dev, or SDL2-devel on Fedora).
set -eu
cd "$(dirname "$0")/.." || exit 1
BUILD=${BUILD:-build/linux}
JOBS=${JOBS:-$(nproc 2>/dev/null || echo 4)}
CMAKE=${CMAKE:-cmake}

need() { command -v "$1" >/dev/null 2>&1 || { echo "$1 is not installed: $2"; exit 1; }; }
need cmake "install CMake (cmake on Debian, cmake on Fedora)"
need pkg-config "install pkg-config"
if ! pkg-config --exists sdl2 2>/dev/null; then
    echo "SDL2's development files are not installed:"
    echo "  Debian/Ubuntu: sudo apt install libsdl2-dev"
    echo "  Fedora:        sudo dnf install SDL2-devel"
    echo "  Arch:          sudo pacman -S sdl2"
    exit 1
fi
if [ ! -d src/recomp/gen ] || [ -z "$(ls -A src/recomp/gen 2>/dev/null)" ]; then
    echo "src/recomp/gen is empty: run tools/regen.sh first, with your copy of the game in game/"
fi

$CMAKE -S . -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
$CMAKE --build "$BUILD" -j "$JOBS"
echo "built $BUILD/sh3"

if [ "${1:-}" = "--appimage" ]; then
    bash tools/make-appimage.sh
else
    echo "run it with the game folder: $BUILD/sh3 /path/to/Silent\\ Hill\\ 3"
    echo "or pack it as one file:      bash tools/make-appimage.sh"
fi
