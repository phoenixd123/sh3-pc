#!/usr/bin/env bash
# The macOS launcher: Silent Hill 3's launcher (no game code: -DLAUNCHER_ONLY=ON) built against Homebrew's SDL2.
#
#   bash tools/build-macos.sh            # -> build/macos/sh3
#   bash tools/build-macos.sh --app      # also: build/macos-app/sh3-pc.app and dist/sh3-pc-<version>-macOS-arm64.zip
#
# Needs a macOS machine with Xcode's command line tools and SDL2 and CMake from Homebrew (brew install sdl2 cmake).
# macOS tops out at OpenGL 4.1 core: the launcher runs there, the game's recompiled renderer (4.3+) does not.
set -eu
cd "$(dirname "$0")/.." || exit 1
BUILD=build/macos
PREFIX=${SDL2_PREFIX:-}
if [ -z "$PREFIX" ]; then
    PREFIX=$(brew --prefix sdl2 2>/dev/null || true)
fi
if [ -z "$PREFIX" ] || [ ! -f "$PREFIX/include/SDL2/SDL.h" ]; then
    echo "SDL2 was not found: run brew install sdl2 cmake (or set SDL2_PREFIX to SDL2's prefix)"
    exit 1
fi
command -v cmake >/dev/null 2>&1 || { echo "cmake is missing: run brew install cmake"; exit 1; }
cmake -S . -B "$BUILD" -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_PREFIX_PATH="$PREFIX" -DLAUNCHER_ONLY=ON
JOBS=$(sysctl -n hw.ncpu 2>/dev/null || echo 4)
cmake --build "$BUILD" -j "$JOBS"
echo "built $BUILD/sh3"
if [ "${1:-}" = "--app" ]; then
    bash tools/make-macos-app.sh
fi
exit 0
