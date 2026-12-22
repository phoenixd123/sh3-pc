#!/usr/bin/env bash
# The Linux launcher's start, end to end on a virtual display (Xvfb), with stub game folders and no game files:
# how it finds the game folder, what it remembers, and the same from inside the packed AppImage.
#
#   bash tests/linux_smoke.sh     (on Linux, after tools/build-linux.sh and tools/make-appimage.sh)
#
# The port's window opens with software OpenGL (Mesa llvmpipe) and a dummy audio driver; each run is ended by
# timeout -s KILL while the splash screen waits for a key, so the checks are the log lines and sh3-pc.ini.
set -u
cd "$(dirname "$0")/.." || exit 1
BIN=${BIN:-build/linux/sh3}
APPIMAGE=${APPIMAGE:-$(ls dist/sh3-pc-*-Linux-x64.AppImage 2>/dev/null | head -n 1)}
fail=0
bad() { echo "FAILED: $1"; fail=1; }
command -v xvfb-run >/dev/null || { echo "xvfb-run is needed: install the xvfb package"; exit 1; }
[ -x "$BIN" ] || { echo "$BIN is missing: build it first with tools/build-linux.sh"; exit 1; }
unset SH3_DIR SH3_HOME SH3_APPIMAGE_DIR SH3_LAUNCH_DIR SH3_KEYS SH3_LAUNCHER RECOMPLAUNCHER RECOMPLAUNCHER_DATA XDG_DATA_HOME

W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
mkdir -p "$W/port" "$W/bin" "$W/empty" "$W/home" "$W/pickgame/data" "$W/pickgame/savedata"
cp "$BIN" "$W/port/sh3"
touch "$W/pickgame/savedata/port-credits"
printf 'stub' > "$W/pickgame/sh3.exe"
# The stand-in folder dialog: prints the folder FAKE_PICK names, like zenity, kdialog or yad do.
printf '#!/bin/sh\nprintf "%%s\\n" "$FAKE_PICK"\n' > "$W/bin/zenity"
chmod +x "$W/bin/zenity"
# A wrapper folder unpacked from an archive, with the names in Windows' usual upper case.
GAME="$W/case/wrapper/Silent Hill 3"
mkdir -p "$GAME/DATA" "$GAME/savedata"
touch "$GAME/savedata/port-credits"
printf 'stub' > "$GAME/SH3.EXE"
# The no-dialog search: a Full-Rip unpacked in ~/Downloads, two folders down.
DL="$W/home/Downloads/Silent Hill 3 Full-Rip/Silent Hill 3"
mkdir -p "$DL/data" "$DL/savedata"
touch "$DL/savedata/port-credits"
printf 'stub' > "$DL/sh3.exe"
# What AppRun's own commands need, and no folder dialog, for the runs that pass a PATH of their own.
mkdir -p "$W/sysbin"
for t in sh dirname readlink mkdir cmp cp chmod; do
    for d in /bin /usr/bin; do
        if [ -x "$d/$t" ]; then ln -sf "$d/$t" "$W/sysbin/$t"; break; fi
    done
done

# Runs one program under Xvfb for at most 7 s: long enough to open the launcher (the log says so), short enough
# that the splash screen's wait for a key never ends. Arguments after the log file are the program and its own.
run7() {
    local log=$1; shift
    xvfb-run -a timeout -s KILL 7 env SDL_AUDIODRIVER=dummy LIBGL_ALWAYS_SOFTWARE=1 "$@" > "$log" 2>&1
    return 0
}
opened() {
    grep -q "launcher: no menu sounds in sd.afs" "$1" ||
        bad "$2: the launcher window did not open under Xvfb/GL; last lines: $(tail -n 3 "$1" | tr '\n' ' ')"
}

echo "== --game finds the game inside a wrapper folder, with SH3.EXE and DATA in upper case"
rm -f "$W/port/sh3-pc.ini"
run7 "$W/a.log" HOME="$W/home" PATH="$W/empty" "$W/port/sh3" --game "$W/case/wrapper"
grep -q "launcher: the game folder is .*wrapper/Silent Hill 3 (inside" "$W/a.log" || bad "--game did not find the game inside the wrapper folder"
grep -q "^game=.*/wrapper/Silent Hill 3\$" "$W/port/sh3-pc.ini" 2>/dev/null || bad "--game did not save the game folder in sh3-pc.ini"
opened "$W/a.log" "--game"

echo "== the folder dialog's answer is checked and saved"
rm -f "$W/port/sh3-pc.ini"
run7 "$W/b.log" HOME="$W/home" PATH="$W/bin:/usr/bin:/bin" FAKE_PICK="$W/pickgame" "$W/port/sh3"
grep -q "launcher: picked .*pickgame" "$W/b.log" || bad "the folder dialog was not asked (the stand-in zenity was not used)"
grep -q "^game=.*pickgame\$" "$W/port/sh3-pc.ini" 2>/dev/null || bad "the picked folder was not saved"
opened "$W/b.log" "picker"

echo "== the saved folder is used on the next start, with no dialog"
run7 "$W/c.log" HOME="$W/home" PATH="$W/empty" "$W/port/sh3"
grep -q "no folder dialog\|launcher: picked" "$W/c.log" && bad "a dialog was tried although the folder was saved"
grep -q "^game=.*pickgame\$" "$W/port/sh3-pc.ini" 2>/dev/null || bad "the saved folder was lost"
opened "$W/c.log" "saved folder"

echo "== with no folder dialog installed, ~/Downloads is searched"
rm -f "$W/port/sh3-pc.ini"
run7 "$W/d.log" HOME="$W/home" PATH="$W/empty" "$W/port/sh3"
grep -q "launcher: no folder dialog" "$W/d.log" || bad "the missing dialogs were not named"
grep -q "launcher: found the game folder at .*Downloads/Silent Hill 3 Full-Rip/Silent Hill 3" "$W/d.log" || bad "the game in ~/Downloads was not found"
grep -q "^game=.*Downloads/Silent Hill 3 Full-Rip/Silent Hill 3\$" "$W/port/sh3-pc.ini" 2>/dev/null || bad "the folder found in ~/Downloads was not saved"
opened "$W/d.log" "no-dialog search"

if [ -n "$APPIMAGE" ] && [ -f "$APPIMAGE" ]; then
    echo "== the packed AppImage finds the game beside itself and copies the port into SH3_HOME"
    mkdir -p "$W/ai/data" "$W/ai/Silent Hill 3/data" "$W/ai/Silent Hill 3/savedata"
    touch "$W/ai/Silent Hill 3/savedata/port-credits"
    printf 'stub' > "$W/ai/Silent Hill 3/sh3.exe"
    cp "$APPIMAGE" "$W/ai/sh3-pc-test.AppImage"
    chmod +x "$W/ai/sh3-pc-test.AppImage"
    run7 "$W/e.log" HOME="$W/ai" PATH="$W/sysbin" SH3_HOME="$W/ai/data" APPIMAGE_EXTRACT_AND_RUN=1 "$W/ai/sh3-pc-test.AppImage"
    [ -x "$W/ai/data/sh3" ] || bad "AppRun did not copy the port into SH3_HOME"
    grep -q "launcher: found the game folder at .*ai/Silent Hill 3" "$W/e.log" || bad "the AppImage did not find the game folder beside itself"
    grep -q "^game=.*ai/Silent Hill 3\$" "$W/ai/data/sh3-pc.ini" 2>/dev/null || bad "the AppImage did not save the game folder"
    opened "$W/e.log" "AppImage"
else
    echo "== the packed AppImage is not there: skipped (build it with tools/build-linux.sh --appimage)"
fi

if [ "$fail" = 0 ]; then echo "linux smoke: all checks passed"; fi
exit "$fail"
