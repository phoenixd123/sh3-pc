#!/usr/bin/env bash
# The Linux launcher as one Flatpak bundle: dist/sh3-pc-<version>-Linux-x64.flatpak. Launcher only, like the
# AppImage and the tarball: the game's own code is recompiled from your sh3.exe and is not in the release.
#
#   bash tools/make-flatpak.sh
#
# Needs flatpak, flatpak-builder, and the freedesktop runtime and SDK the manifest names:
#   flatpak install --user flathub org.freedesktop.Platform//23.08 org.freedesktop.Sdk//23.08
# (a system-wide install works too: flatpak-builder then runs without --user). It also needs `eu-strip` from
# `elfutils` (Debian/Ubuntu: sudo apt install elfutils).
#
# The manifest is flatpak/org.phoenixd123.sh3pc.yml: it builds SDL2 2.30.9 from its release tarball and the
# launcher from this tree, and installs the desktop entry, the AppStream metainfo, the icon and
# recomplauncher.json. flatpak-builder builds under build/flatpak/ (the manifest skips that folder when it copies
# this tree) and flatpak build-bundle writes the single file.
set -eu
cd "$(dirname "$0")/.." || exit 1
VERSION=${VERSION:-1.20.0}
APP_ID=org.phoenixd123.sh3pc
MANIFEST=${MANIFEST:-flatpak/$APP_ID.yml}
BUILD=${BUILD:-build/flatpak/build}
REPO=${REPO:-build/flatpak/repo}
STATE=${STATE:-build/flatpak/state}
OUT=${OUT:-dist/sh3-pc-$VERSION-Linux-x64.flatpak}

for f in "$MANIFEST" flatpak/$APP_ID.desktop flatpak/$APP_ID.metainfo.xml assets/icon.png; do
    if [ ! -f "$f" ]; then
        echo "$f is not there"
        exit 1
    fi
done

missing=""
for t in flatpak flatpak-builder; do
    command -v "$t" >/dev/null 2>&1 || missing="$missing $t"
done
if [ -n "$missing" ]; then
    echo "missing:$missing"
    echo "Install them first (Debian/Ubuntu: sudo apt install flatpak flatpak-builder elfutils; Fedora:"
    echo "sudo dnf install flatpak flatpak-builder elfutils; Arch: sudo pacman -S flatpak flatpak-builder elfutils), then:"
    echo "  flatpak install --user flathub org.freedesktop.Platform//23.08 org.freedesktop.Sdk//23.08"
    echo "  bash tools/make-flatpak.sh"
    exit 1
fi

# flatpak-builder reads the runtime and SDK from the user installation with --user, else from the system one.
builder_args=""
if flatpak info --user org.freedesktop.Platform//23.08 >/dev/null 2>&1 &&
    flatpak info --user org.freedesktop.Sdk//23.08 >/dev/null 2>&1; then
    builder_args="--user"
elif ! flatpak info org.freedesktop.Platform//23.08 >/dev/null 2>&1 ||
    ! flatpak info org.freedesktop.Sdk//23.08 >/dev/null 2>&1; then
    echo "the freedesktop 23.08 runtime and SDK are not installed: run"
    echo "  flatpak install --user flathub org.freedesktop.Platform//23.08 org.freedesktop.Sdk//23.08"
    exit 1
fi

mkdir -p build/flatpak dist
rm -rf "$BUILD" "$REPO" "$STATE"
flatpak-builder $builder_args --force-clean --state-dir="$STATE" --repo="$REPO" --default-branch=stable "$BUILD" "$MANIFEST"
flatpak build-bundle "$REPO" "$OUT" "$APP_ID" stable
echo "built $OUT"
ls -l "$OUT"
