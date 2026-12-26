#!/usr/bin/env bash
# The Android build: SDL2's android-project template, the port's Android scaffold (android/) and the port itself as
# libmain.so. Builds a signed debug APK by default; --release builds the optimized release APK (R8, -O3,
# ThinLTO, --gc-sections), zipaligned and signed with the Android debug keystore when it exists.
#
#   bash tools/build-android.sh              # -> dist/sh3-pc-<version>-Android-<abi>.apk
#   bash tools/build-android.sh --release
#   SH3_ABI="arm64-v8a,armeabi-v7a" bash tools/build-android.sh
#
# Needs: JDK 17, Android SDK (platform 34, build-tools, cmake; NDK via sdkmanager), and the SDL2 2.30.9 source tree
# (set SH3_SDL_SRC, or put SDL2-2.30.9 beside the repository or in /tmp/SDL2-2.30.9). See docs/BUILD-ANDROID.md.
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
# CMake runs as a Windows program under Gradle: write the repository path the way Windows CMake reads it when the
# shell can (Git Bash, MSYS2), so the build also works from Windows and not only from Linux or macOS.
ROOT_CMAKE=$ROOT
if command -v cygpath >/dev/null 2>&1; then ROOT_CMAKE=$(cygpath -m "$ROOT"); fi
VER=$(sed -n 's/^#define PORT_VERSION "\(.*\)"/\1/p' "$ROOT/src/d3d8/updater.h")
[ -n "$VER" ] || { echo "PORT_VERSION not found in src/d3d8/updater.h" >&2; exit 1; }
ABI=${SH3_ABI:-arm64-v8a}
MODE=debug
[ "${1:-}" = "--release" ] && MODE=release

SDL_SRC=${SH3_SDL_SRC:-}
if [ -z "$SDL_SRC" ]; then
    for c in "$ROOT/../SDL2-2.30.9" "$ROOT/SDL2-2.30.9" "/tmp/SDL2-2.30.9" "$HOME/SDL2-2.30.9"; do
        if [ -f "$c/android-project/settings.gradle" ]; then SDL_SRC=$c; break; fi
    done
fi
if [ -z "$SDL_SRC" ] || [ ! -f "$SDL_SRC/android-project/settings.gradle" ]; then
    echo "SDL2 2.30.9 source not found: download it from https://github.com/libsdl-org/SDL/releases/tag/release-2.30.9" >&2
    echo "and set SH3_SDL_SRC to its folder (it must contain android-project/)." >&2
    exit 1
fi

if [ -z "${ANDROID_HOME:-}" ] && [ -z "${ANDROID_SDK_ROOT:-}" ]; then
    for d in "$HOME/Android/Sdk" "$HOME/Library/Android/sdk" "/c/Android/Sdk"; do
        if [ -d "$d" ]; then export ANDROID_HOME="$d"; break; fi
    done
fi
if [ -z "${ANDROID_HOME:-}" ] && [ -z "${ANDROID_SDK_ROOT:-}" ]; then
    echo "Android SDK not found: install Android Studio or the command line tools and set ANDROID_HOME" >&2
    exit 1
fi
command -v java >/dev/null 2>&1 || { echo "Java was not found: install JDK 17 (Android Studio bundles one)" >&2; exit 1; }

PROJ=${SH3_ANDROID_PROJECT:-$ROOT/build/android-project}
rm -rf "$PROJ"
mkdir -p "$(dirname "$PROJ")"
cp -R "$SDL_SRC/android-project" "$PROJ"
chmod +x "$PROJ/gradlew"
cp -R "$ROOT/android/." "$PROJ/"
# SDL2's sources, built as part of the same CMake project.
cp -R "$SDL_SRC" "$PROJ/app/jni/SDL"
rm -rf "$PROJ/app/jni/SDL/.git" "$PROJ/app/jni/SDL/android-project"
# The template's jni/CMakeLists.txt adds SDL and a placeholder src/: point it at this repository instead.
cat > "$PROJ/app/jni/CMakeLists.txt" <<EOF
cmake_minimum_required(VERSION 3.20)
project(sh3pc_android C)
add_subdirectory(SDL)
add_subdirectory("$ROOT_CMAKE" sh3-build)
EOF

cd "$PROJ"
TASK=assembleDebug
[ "$MODE" = "release" ] && TASK=assembleRelease
./gradlew "$TASK" -PversionName="$VER" -Psh3Abi="$ABI" -Psh3NdkVersion="${SH3_NDK_VERSION:-25.2.9519653}"
if [ "$MODE" = "release" ]; then
    APK="$PROJ/app/build/outputs/apk/release/app-release-unsigned.apk"
    [ -f "$APK" ] || APK="$PROJ/app/build/outputs/apk/release/app-release.apk"
else
    APK="$PROJ/app/build/outputs/apk/debug/app-debug.apk"
fi
[ -f "$APK" ] || { echo "the APK was not found at $APK" >&2; exit 1; }
mkdir -p "$ROOT/dist"
OUT="$ROOT/dist/sh3-pc-$VER-Android-$(echo "$ABI" | tr ',' '-').apk"
if [ "$MODE" = "release" ]; then
    # zipalign must run before apksigner (signing rewrites the archive). Both come from the SDK's build-tools.
    SDK=${ANDROID_HOME:-${ANDROID_SDK_ROOT:-}}
    BT=$(ls -d "$SDK"/build-tools/* 2>/dev/null | sort -V | tail -n 1)
    KEYSTORE=${SH3_KEYSTORE:-$HOME/.android/debug.keystore}
    ALIGNED="$PROJ/app/build/outputs/apk/release/app-release-aligned.apk"
    if [ -n "$BT" ] && [ -x "$BT/zipalign" -o -f "$BT/zipalign.exe" ]; then
        "$BT/zipalign" -f -p 4 "$APK" "$ALIGNED"
        APK=$ALIGNED
    else
        echo "zipalign was not found in the SDK build-tools: the APK is not aligned" >&2
    fi
    if [ -n "$BT" ] && [ -f "$KEYSTORE" ] && [ -f "$BT/apksigner" -o -f "$BT/apksigner.bat" ]; then
        if [ -f "$BT/apksigner.bat" ] && command -v cmd.exe >/dev/null 2>&1; then
            SIGNER="$BT/apksigner.bat"
        else
            SIGNER="$BT/apksigner"
        fi
        # The Android debug keystore's passwords are both "android"; SH3_KEYSTORE_PASS / SH3_KEY_PASS set others.
        KS_PASS=${SH3_KEYSTORE_PASS:-android}
        KEY_PASS=${SH3_KEY_PASS:-$KS_PASS}
        "$SIGNER" sign --ks "$KEYSTORE" --ks-key-alias "${SH3_KEY_ALIAS:-androiddebugkey}" --ks-pass "pass:$KS_PASS" --key-pass "pass:$KEY_PASS" "$APK"
        echo "signed with $KEYSTORE"
    else
        echo "no signing key ($KEYSTORE) or apksigner: the release APK is unsigned" >&2
    fi
fi
cp "$APK" "$OUT"
echo "packed $OUT"
