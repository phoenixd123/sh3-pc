#!/usr/bin/env bash
# The Linux build of the port, from your own copy of the game.
#
#   bash tools/build-linux.sh            # -> build/linux/sh3
#   bash tools/build-linux.sh --native   # the same, compiled for this PC's CPU (-O3 -march=native)
#   bash tools/build-linux.sh --appimage # the same, then tools/make-appimage.sh
#
# On CachyOS the native build is the default: the game's recompiled code runs on the CPU, so the port is compiled
# with -O3 -march=native -mtune=native for the machine it is built on (CachyOS builds its own packages for
# x86-64-v3 the same way). The binary then runs on this PC only. NATIVE=0 or --portable makes a portable build.
#
# It needs: Python 3 with the requirements (tools/regen.sh has already turned your sh3.exe into src/recomp/gen),
# CMake, Ninja, a C compiler, and SDL2's development files (libsdl2-dev, or SDL2-devel on Fedora, sdl2 on Arch).
set -eu
cd "$(dirname "$0")/.." || exit 1
BUILD=${BUILD:-build/linux}
JOBS=${JOBS:-$(nproc 2>/dev/null || echo 4)}
CMAKE=${CMAKE:-cmake}

# Native by default on CachyOS (/etc/os-release: ID=cachyos, ID_LIKE=arch). NATIVE=1 or --native asks for it
# anywhere; NATIVE=0 or --portable turns it off.
if [ -z "${NATIVE:-}" ]; then
    NATIVE=0
    if [ -r /etc/os-release ]; then
        os=$(. /etc/os-release 2>/dev/null; echo "${ID:-} ${ID_LIKE:-}")
        case " $os " in *cachyos*) NATIVE=1 ;; esac
    fi
fi
APPIMAGE=0
for arg in "$@"; do
    case "$arg" in
    --native) NATIVE=1 ;;
    --portable) NATIVE=0 ;;
    --appimage) APPIMAGE=1 ;;
    *) echo "unknown option: $arg (takes --appimage, --native or --portable)"; exit 1 ;;
    esac
done
case "$NATIVE" in 1|on|ON|yes|true) NATIVE=1 ;; *) NATIVE=0 ;; esac
if [ "$NATIVE" = 1 ]; then
    CMAKE_NATIVE=ON
    echo "native build for this PC's CPU: -O3 -march=native -mtune=native"
    echo "  (NATIVE=0 or --portable makes a portable build for other PCs)"
else
    CMAKE_NATIVE=OFF
fi

need() { command -v "$1" >/dev/null 2>&1 || { echo "$1 is not installed: $2"; exit 1; }; }
need cmake "install CMake (cmake on Debian, cmake on Fedora)"
need pkg-config "install pkg-config"
if ! pkg-config --exists sdl2 2>/dev/null; then
    echo "SDL2's development files are not installed:"
    echo "  Debian/Ubuntu: sudo apt install libsdl2-dev"
    echo "  Fedora:        sudo dnf install SDL2-devel"
    echo "  Arch/CachyOS:  sudo pacman -S sdl2"
    exit 1
fi
if [ ! -d src/recomp/gen ] || [ -z "$(ls -A src/recomp/gen 2>/dev/null)" ]; then
    echo "src/recomp/gen is empty: run tools/regen.sh first, with your copy of the game in game/"
fi

$CMAKE -S . -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DSH3_NATIVE=$CMAKE_NATIVE
$CMAKE --build "$BUILD" -j "$JOBS"
echo "built $BUILD/sh3"

if [ "$APPIMAGE" = 1 ]; then
    bash tools/make-appimage.sh
else
    echo "run it with the game folder: $BUILD/sh3 /path/to/Silent\\ Hill\\ 3"
    echo "or pack it as one file:      bash tools/make-appimage.sh"
fi
