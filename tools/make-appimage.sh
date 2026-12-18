#!/usr/bin/env bash
# The Linux port as an AppImage: one file, double click or run it, and the game folder is its argument or picked on
# the first run.
#
#   bash tools/make-appimage.sh                # -> dist/sh3-pc-<version>-Linux-x64.AppImage
#   bash tools/make-appimage.sh --appdir-only  # only build build/AppDir, then stop: no tools needed
#
# The port keeps its settings, saves and shader cache beside its own executable, and the inside of an AppImage is
# read only. AppRun therefore runs a copy of the executable from ~/.local/share/sh3-pc (SH3_HOME moves it), which
# also means the game folder can be picked once and is remembered from then on. Under RecompLauncher the AppImage
# is unpacked into a plain folder and the launcher keeps it: AppRun runs in place, and RECOMPLAUNCHER_DATA is where
# everything this port writes goes.
#
# SDL2 is bundled by linuxdeploy when LINUXDEPLOY names one; without it the AppImage uses the SDL2 the system has.
# appimagetool makes the file: https://github.com/AppImage/appimagetool/releases
set -eu
cd "$(dirname "$0")/.." || exit 1
VERSION=${VERSION:-1.17.0}
BIN=${BIN:-build/linux/sh3}
APPDIR=${APPDIR:-build/AppDir}
OUT=${OUT:-dist/sh3-pc-$VERSION-Linux-x64.AppImage}
TAR=${TAR:-dist/sh3-pc-$VERSION-Linux-x64.tar.gz}

if [ ! -x "$BIN" ]; then
    echo "$BIN is not there: build it first with bash tools/build-linux.sh"
    exit 1
fi

rm -rf "$APPDIR"
install -Dm755 "$BIN" "$APPDIR/usr/bin/sh3"
install -Dm644 assets/icon.png "$APPDIR/usr/share/icons/hicolor/512x512/apps/sh3-pc.png"
install -Dm644 recomplauncher.json "$APPDIR/recomplauncher.json"
ln -sf usr/share/icons/hicolor/512x512/apps/sh3-pc.png "$APPDIR/sh3-pc.png"
ln -sf usr/bin/sh3 "$APPDIR/sh3-pc"

# SDL2 from the system, so the file runs where SDL2 is not installed. linuxdeploy does the same and more.
for so in /usr/lib/x86_64-linux-gnu/libSDL2-2.0.so.0 /usr/lib64/libSDL2-2.0.so.0 /usr/lib/libSDL2-2.0.so.0; do
    if [ -f "$so" ]; then
        install -Dm644 "$so" "$APPDIR/usr/lib/$(basename "$so")"
        echo "bundled $so"
    fi
done

cat > "$APPDIR/sh3-pc.desktop" <<'DESKTOP'
[Desktop Entry]
Type=Application
Name=Silent Hill 3
GenericName=Silent Hill 3
Comment=Silent Hill 3 for PC, recompiled
Exec=sh3-pc
Icon=sh3-pc
Categories=Game;
Terminal=false
DESKTOP

cat > "$APPDIR/AppRun" <<'APPRUN'
#!/bin/sh
# Standalone: runs a writable copy of the port, asks for the game folder once, and hands the arguments on.
# Under RecompLauncher the folder is the launcher's own and nothing is copied or asked: the launcher updates it,
# and RECOMPLAUNCHER_DATA is where everything this port writes goes.
set -eu
HERE=$(dirname "$(readlink -f "$0")")
LD_LIBRARY_PATH="$HERE/usr/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export LD_LIBRARY_PATH
if [ -n "${RECOMPLAUNCHER:-}" ] && [ "$RECOMPLAUNCHER" != "0" ]; then
    exec "$HERE/usr/bin/sh3" "$@"
fi
DATA=${SH3_HOME:-${XDG_DATA_HOME:-$HOME/.local/share}/sh3-pc}
mkdir -p "$DATA"
if [ ! -x "$DATA/sh3" ] || ! cmp -s "$HERE/usr/bin/sh3" "$DATA/sh3" 2>/dev/null; then
    cp "$HERE/usr/bin/sh3" "$DATA/sh3"
    chmod +x "$DATA/sh3"
fi
# No folder on the command line and none remembered: ask for it once with the desktop's own dialog.
if [ "$#" -eq 0 ] && [ -z "${SH3_DIR:-}" ] && ! grep -qs '^game=' "$DATA/sh3-pc.ini"; then
    dir=""
    if command -v zenity >/dev/null 2>&1; then
        dir=$(zenity --file-selection --directory \
              --title="Where is Silent Hill 3? Pick the folder that holds sh3.exe and data/" 2>/dev/null || true)
    elif command -v kdialog >/dev/null 2>&1; then
        dir=$(kdialog --getexistingdirectory "$HOME" \
              --title="Where is Silent Hill 3? Pick the folder that holds sh3.exe and data/" 2>/dev/null || true)
    fi
    if [ -n "$dir" ]; then set -- "$dir"; fi
fi
cd "$DATA"
exec "$DATA/sh3" "$@"
APPRUN
chmod +x "$APPDIR/AppRun"

if [ -n "${LINUXDEPLOY:-}" ]; then
    "$LINUXDEPLOY" --appdir "$APPDIR" --executable "$APPDIR/usr/bin/sh3" \
        --desktop-file "$APPDIR/sh3-pc.desktop" --icon-file "$APPDIR/sh3-pc.png"
else
    echo "note: LINUXDEPLOY is not set, so SDL2 is not bundled: the AppImage uses the system's SDL2."
    echo "      to bundle it: LINUXDEPLOY=/path/to/linuxdeploy bash tools/make-appimage.sh"
fi

if [ "${1:-}" = "--appdir-only" ]; then
    echo "AppDir: $APPDIR"
    exit 0
fi

TOOL=${APPIMAGETOOL:-appimagetool}
if ! command -v "$TOOL" >/dev/null 2>&1; then
    echo "appimagetool is not installed. Get it from"
    echo "  https://github.com/AppImage/appimagetool/releases"
    echo "and run: APPIMAGETOOL=/path/to/appimagetool bash tools/make-appimage.sh"
    echo "or stop at the AppDir with --appdir-only and pack that folder yourself."
    exit 1
fi
mkdir -p dist
APPIMAGE_EXTRACT_AND_RUN=1 ARCH=$(uname -m) "$TOOL" --no-appstream "$APPDIR" "$OUT"
chmod +x "$OUT"
echo "built $OUT"
# The same folder as a tarball, for RecompLauncher's Linux fallback when an AppImage does not unpack.
tar -czf "$TAR" -C "$APPDIR" .
echo "built $TAR"
