#!/usr/bin/env bash
# The Linux port as an AppImage: one file, double click or run it, and the game folder is its argument, found beside
# the AppImage, or picked on the first run by the port itself (zenity, kdialog, yad, qarma or matedialog).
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
# SDL2 and the helper libraries it needs are copied from this machine's packages, the way linuxdeploy does; with
# LINUXDEPLOY set, linuxdeploy bundles everything instead. appimagetool makes the file:
# https://github.com/AppImage/appimagetool/releases
set -eu
cd "$(dirname "$0")/.." || exit 1
VERSION=${VERSION:-1.20.0}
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

# SDL2 from the system, so the file runs where SDL2 is not installed, with the libraries it links that a desktop
# can lack: libdecor, the X11 extension libraries, libwayland-egl/cursor and libxkbcommon. The ones linuxdeploy
# leaves to the system too (libc, libX11, libxcb, libwayland-client, libdrm, libgbm, libasound, libpulse, GL) stay
# out. linuxdeploy does the same and more when LINUXDEPLOY names one.
for so in libSDL2-2.0.so.0 libdecor-0.so.0 libwayland-egl.so.1 libwayland-cursor.so.0 libxkbcommon.so.0 \
          libXext.so.6 libXcursor.so.1 libXinerama.so.1 libXi.so.6 libXfixes.so.3 libXrandr.so.2 libXrender.so.1 libXss.so.1 \
          libXxf86vm.so.1; do
    for dir in /usr/lib/x86_64-linux-gnu /usr/lib64 /usr/lib; do
        if [ -f "$dir/$so" ]; then
            install -Dm644 "$dir/$so" "$APPDIR/usr/lib/$so"
            echo "bundled $so"
            break
        fi
    done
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
# Shown to the port: the folder this AppImage is in and the folder it was started from, so a game copy unpacked
# beside it, or in the folder it was started from, is found without a folder dialog.
if [ -n "${APPIMAGE:-}" ]; then
    SH3_APPIMAGE_DIR=$(dirname "$APPIMAGE")
    export SH3_APPIMAGE_DIR
fi
SH3_LAUNCH_DIR=$PWD
export SH3_LAUNCH_DIR
DATA=${SH3_HOME:-${XDG_DATA_HOME:-$HOME/.local/share}/sh3-pc}
mkdir -p "$DATA"
if [ ! -x "$DATA/sh3" ] || ! cmp -s "$HERE/usr/bin/sh3" "$DATA/sh3" 2>/dev/null; then
    cp "$HERE/usr/bin/sh3" "$DATA/sh3"
    chmod +x "$DATA/sh3"
fi
# The port itself finds or asks for the game folder when it has none (zenity, kdialog, yad, qarma or matedialog),
# the same way from the AppImage, the tarball and the Options > Game folder row, so there is no dialog here.
cd "$DATA"
exec "$DATA/sh3" "$@"
APPRUN
chmod +x "$APPDIR/AppRun"

if [ -n "${LINUXDEPLOY:-}" ]; then
    "$LINUXDEPLOY" --appdir "$APPDIR" --executable "$APPDIR/usr/bin/sh3" \
        --desktop-file "$APPDIR/sh3-pc.desktop" --icon-file "$APPDIR/sh3-pc.png"
else
    echo "note: LINUXDEPLOY is not set: SDL2 and its helper libraries come from this machine's packages."
    echo "      to let linuxdeploy bundle everything: LINUXDEPLOY=/path/to/linuxdeploy bash tools/make-appimage.sh"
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
# On the CI runner (the appimage workflow, CI=true, passwordless sudo) the Flatpak bundle is built too and put
# inside the tarball below so the linux-appimage artifact's dist/*.tar.gz carries it to the release. A local run
# without CI=true does not touch the system: build the bundle with bash tools/make-flatpak.sh. On the runner a
# failure stops the script (the release then has no AppImage or tarball either, rather than a missing bundle):
# flatpak-builder runs eu-strip from elfutils on the built modules, so elfutils is installed with it.
if [ "${CI:-}" = "true" ] && command -v sudo >/dev/null 2>&1 && sudo -n true 2>/dev/null; then
    echo "CI runner: building the Flatpak bundle too"
    sudo apt-get update -qq
    sudo apt-get install -y -qq --no-install-recommends flatpak flatpak-builder elfutils debugedit
    flatpak remote-add --user --if-not-exists flathub https://dl.flathub.org/repo/flathub.flatpakrepo
    flatpak install --user -y --noninteractive flathub org.freedesktop.Platform//23.08 org.freedesktop.Sdk//23.08
    bash tools/make-flatpak.sh
    cp "dist/sh3-pc-$VERSION-Linux-x64.flatpak" "$APPDIR/"
    echo "the tarball carries sh3-pc-$VERSION-Linux-x64.flatpak"
fi
# The same folder as a tarball, for RecompLauncher's Linux fallback when an AppImage does not unpack.
tar -czf "$TAR" -C "$APPDIR" .
echo "built $TAR"
