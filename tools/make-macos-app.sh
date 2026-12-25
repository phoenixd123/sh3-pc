#!/usr/bin/env bash
# The macOS app bundle: sh3-pc.app with the launcher built by tools/build-macos.sh, SDL2's dylib in
# Contents/Frameworks (found through @rpath), an Info.plist and recomplauncher.json, signed ad-hoc for this Mac,
# and packed as dist/sh3-pc-<version>-macOS-arm64.zip.
#
#   bash tools/make-macos-app.sh
#
# Needs a macOS machine with otool, install_name_tool, codesign, ditto and plutil (Xcode's command line tools).
set -eu
cd "$(dirname "$0")/.." || exit 1
VERSION=${VERSION:-1.19.5}
BIN=${BIN:-build/macos/sh3}
OUT=${OUT:-dist/sh3-pc-$VERSION-macOS-arm64.zip}
APPDIR=${APPDIR:-build/macos-app}
APP=$APPDIR/sh3-pc.app
LIB=libSDL2-2.0.0.dylib
for t in otool install_name_tool codesign ditto plutil unzip; do
    command -v "$t" >/dev/null 2>&1 || {
        echo "$t is missing: install Xcode's command line tools (xcode-select --install)"
        exit 1
    }
done
[ -f "$BIN" ] || { echo "$BIN is missing: run bash tools/build-macos.sh first"; exit 1; }
rm -rf "$APPDIR"
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Frameworks" "$APP/Contents/Resources"
cp "$BIN" "$APP/Contents/MacOS/sh3-pc"
chmod +x "$APP/Contents/MacOS/sh3-pc"

# SDL2: the dylib the executable links, or Homebrew's when it already links @rpath.
sdl=$(otool -L "$BIN" | awk '/libSDL2/ { print $1; exit }')
[ -n "$sdl" ] || { echo "$BIN does not link SDL2"; exit 1; }
src=$sdl
case "$sdl" in
    @rpath/*|@loader_path/*|@executable_path/*)
        src=""
        prefix=${SDL2_PREFIX:-$(brew --prefix sdl2 2>/dev/null || true)}
        if [ -n "$prefix" ] && [ -f "$prefix/lib/$LIB" ]; then src="$prefix/lib/$LIB"; fi
        ;;
esac
if [ -z "$src" ] || [ ! -f "$src" ]; then
    echo "SDL2's $LIB was not found (run brew install sdl2)"
    exit 1
fi
cp "$src" "$APP/Contents/Frameworks/$LIB"
chmod u+w "$APP/Contents/Frameworks/$LIB"
install_name_tool -id "@rpath/$LIB" "$APP/Contents/Frameworks/$LIB"
if [ "$sdl" != "@rpath/$LIB" ]; then
    install_name_tool -change "$sdl" "@rpath/$LIB" "$APP/Contents/MacOS/sh3-pc"
fi
# The rpath is in the link line (CMakeLists.txt); add it if that ever changes.
if ! otool -l "$APP/Contents/MacOS/sh3-pc" | grep -q "@executable_path/../Frameworks"; then
    install_name_tool -add_rpath "@executable_path/../Frameworks" "$APP/Contents/MacOS/sh3-pc"
fi

# Homebrew's SDL2 is sdl2-compat, a shim: when it loads, it opens SDL3 at run time and first looks for
# @loader_path/libSDL3.dylib, beside itself in Contents/Frameworks. Without it the app stops at launch on an SDL
# "Failed loading SDL3 library." dialog. A classic SDL2 (not sdl2-compat) needs nothing extra.
if strings -a "$APP/Contents/Frameworks/$LIB" | grep -q "Failed loading SDL3 library"; then
    sdl3=""
    for d in ${SDL3_PREFIX:+"$SDL3_PREFIX"} "$(brew --prefix sdl3 2>/dev/null || true)" /opt/homebrew/opt/sdl3 /usr/local/opt/sdl3; do
        [ -n "$d" ] || continue
        if [ -f "$d/lib/libSDL3.dylib" ]; then sdl3="$d/lib/libSDL3.dylib"; break; fi
        for f in "$d"/lib/libSDL3.*.dylib; do
            if [ -f "$f" ]; then sdl3="$f"; break; fi
        done
        [ -n "$sdl3" ] && break
    done
    if [ -z "$sdl3" ]; then
        echo "SDL3 was not found: this SDL2 is sdl2-compat and loads SDL3 at run time (brew install sdl3, or set SDL3_PREFIX to SDL3's prefix)"
        exit 1
    fi
    cp "$sdl3" "$APP/Contents/Frameworks/libSDL3.dylib"
    chmod u+w "$APP/Contents/Frameworks/libSDL3.dylib"
    echo "bundled SDL3 from $sdl3 as libSDL3.dylib"
fi

cat > "$APP/Contents/Info.plist" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleDevelopmentRegion</key><string>en</string>
    <key>CFBundleExecutable</key><string>sh3-pc</string>
    <key>CFBundleIdentifier</key><string>org.phoenixd123.sh3-pc</string>
    <key>CFBundleInfoDictionaryVersion</key><string>6.0</string>
    <key>CFBundleName</key><string>Silent Hill 3</string>
    <key>CFBundleDisplayName</key><string>Silent Hill 3</string>
    <key>CFBundlePackageType</key><string>APPL</string>
    <key>CFBundleShortVersionString</key><string>$VERSION</string>
    <key>CFBundleVersion</key><string>$VERSION</string>
    <key>LSMinimumSystemVersion</key><string>11.0</string>
    <key>LSApplicationCategoryType</key><string>public.app-category.games</string>
    <key>NSHighResolutionCapable</key><true/>
</dict>
</plist>
EOF
plutil -lint "$APP/Contents/Info.plist" >/dev/null
if [ -f recomplauncher.json ]; then cp recomplauncher.json "$APP/Contents/Resources/recomplauncher.json"; fi

codesign --force --sign - "$APP/Contents/Frameworks/$LIB"
if [ -f "$APP/Contents/Frameworks/libSDL3.dylib" ]; then codesign --force --sign - "$APP/Contents/Frameworks/libSDL3.dylib"; fi
codesign --force --sign - "$APP"
codesign --verify --strict "$APP"

mkdir -p dist
rm -f "$OUT"
ditto -c -k --keepParent "$APP" "$OUT"
echo "packed $OUT"
unzip -l "$OUT"
