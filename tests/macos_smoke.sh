#!/usr/bin/env bash
# macOS smoke test: the launcher with a stand-in osascript (the system folder dialog), a stand-in Wine and stub
# game folders; no game files. Run on a Mac after tools/build-macos.sh and tools/make-macos-app.sh (CI runs it in
# .github/workflows/macos.yml):
#
#   bash tests/macos_smoke.sh
#
# BIN=build/macos/sh3 and APP=build/macos-app/sh3-pc.app by default.
set -u
cd "$(dirname "$0")/.." || exit 1
BIN=${BIN:-build/macos/sh3}
APP=${APP:-build/macos-app/sh3-pc.app}
fail=0
bad() { echo "FAILED: $1"; fail=1; }
[ -x "$BIN" ] || { echo "$BIN is missing: run bash tools/build-macos.sh first"; exit 1; }

W=$(mktemp -d) || exit 1
W=$(cd "$W" && pwd -P) || exit 1  # macOS names it /var/folders/..., a link to /private/var: the launcher saves realpath()s
trap 'rm -rf "$W"' EXIT
mkdir -p "$W/data" "$W/home" "$W/empty" "$W/bin" "$W/pickgame"

# stub_game <dir>: a game folder the launcher accepts: data/, savedata/, and its own (stub) sh3.exe.
stub_game() {
    mkdir -p "$1/data" "$1/savedata"
    printf 'stub' > "$1/sh3.exe"
}

# run <log> <seconds> <command...>: runs the command and ends it after <seconds>; always returns 0. last_status is
# the status the command ended with (137 when the time ran out and the test stopped it).
last_status=0
sample_this=0
run() {
    local log=$1 secs=$2
    shift 2
    "$@" > "$log" 2>&1 &
    local pid=$! i=0 n=$((secs * 5))
    while kill -0 "$pid" 2>/dev/null && [ "$i" -lt "$n" ]; do
        sleep 0.2
        i=$((i + 1))
        if [ "$sample_this" = 1 ] && [ "$i" = 10 ] && kill -0 "$pid" 2>/dev/null; then
            ps -o pid,stat,command -p "$pid" > "$log.ps" 2>&1
            if command -v sample >/dev/null 2>&1; then sample "$pid" 1 -file "$log.sample" >/dev/null 2>&1 || true; fi
        fi
    done
    kill -9 "$pid" 2>/dev/null
    wait "$pid" 2>/dev/null
    last_status=$?
    return 0
}

# go <log> <seconds> <PATH value> <args...>: the launcher with this test's HOME, SH3_HOME ($W/data) and SDL's
# dummy audio driver. An empty PATH value keeps the caller's PATH.
go() {
    local log=$1 secs=$2 path=$3
    shift 3
    if [ -n "$path" ]; then
        run "$log" "$secs" env HOME="$W/home" SH3_HOME="$W/data" SDL_AUDIODRIVER=dummy PATH="$path" "$BIN" "$@"
    else
        run "$log" "$secs" env HOME="$W/home" SH3_HOME="$W/data" SDL_AUDIODRIVER=dummy "$BIN" "$@"
    fi
}

# has_ini <settings folder> <game folder>: the launcher saved that game folder in its sh3-pc.ini there.
has_ini() {
    grep -q "^game=$2\$" "$1/sh3-pc.ini" 2>/dev/null
}

# tail3 <log>: the last lines of a log, for a failure message.
tail3() { tail -n 3 "$1" 2>/dev/null | tr '\n' ' '; }

# 1. --game with a wrapper folder around the install, and SH3.EXE / DATA in upper case.
stub_game "$W/dl/Silent Hill 3 Full-Rip/SH3"
mkdir -p "$W/dl/Silent Hill 3 Full-Rip/SH3/DATA"
go "$W/s1.log" 6 "$W/empty" --game "$W/dl/Silent Hill 3 Full-Rip"
grep -q "launcher: the game folder is $W/dl/Silent Hill 3 Full-Rip/SH3 (inside" "$W/s1.log" ||
    bad "--game wrapper folder: not found ($(tail3 "$W/s1.log"))"
has_ini "$W/data" "$W/dl/Silent Hill 3 Full-Rip/SH3" ||
    bad "--game wrapper folder: not saved in sh3-pc.ini"

# 2. A folder with only sh3.exe is refused with the missing part, and is not saved.
mkdir -p "$W/onlyexe"
printf 'stub' > "$W/onlyexe/sh3.exe"
rm -f "$W/data/sh3-pc.ini"
go "$W/s2.log" 6 "$W/empty" --game "$W/onlyexe"
grep -q "It has sh3.exe, but no data/ folder." "$W/s2.log" ||
    bad "a folder with only sh3.exe was not refused with the missing part ($(tail3 "$W/s2.log"))"
[ ! -f "$W/data/sh3-pc.ini" ] || bad "a refused folder was saved in sh3-pc.ini"

# 3. The folder dialog: a stand-in osascript prints a warning line and the folder with AppleScript's trailing slash.
stub_game "$W/pickgame"
cat > "$W/bin/osascript" <<'SH'
#!/bin/sh
# Like the real one: -e <script> first; a warning line on stdout before the answer; POSIX path of ... ends with /.
case "$1" in
    -e) ;;
    *) echo "osascript-stub: expected -e, got: $*" >&2; exit 2 ;;
esac
echo "osascript: warning line before the answer"
printf '%s/\n' "$OSA_PICK"
SH
chmod +x "$W/bin/osascript"
rm -f "$W/data/sh3-pc.ini"
run "$W/s3.log" 6 env HOME="$W/home" SH3_HOME="$W/data" SDL_AUDIODRIVER=dummy PATH="$W/bin" OSA_PICK="$W/pickgame" "$BIN"
grep -q "launcher: picked $W/pickgame (with osascript)" "$W/s3.log" ||
    bad "osascript picker: the folder was not picked ($(tail3 "$W/s3.log"))"
has_ini "$W/data" "$W/pickgame" || bad "osascript picker: the picked folder is not saved"

# 4. The saved folder is used again: no dialog, no search.
go "$W/s4.log" 6 "$W/empty"
if grep -q "launcher: picked\|no folder dialog\|found the game folder at" "$W/s4.log"; then
    bad "a saved folder was asked for again or searched for ($(tail3 "$W/s4.log"))"
fi
has_ini "$W/data" "$W/pickgame" || bad "the saved folder was lost"

# 5. No osascript: the log says so, and the game folder in ~/Downloads is found and saved.
stub_game "$W/home/Downloads/Silent Hill 3 Full-Rip/Silent Hill 3"
rm -f "$W/data/sh3-pc.ini"
go "$W/s5.log" 6 "$W/empty"
grep -q "launcher: no folder dialog: osascript is missing" "$W/s5.log" ||
    bad "no osascript: the log does not say it is missing ($(tail3 "$W/s5.log"))"
grep -q "launcher: found the game folder at $W/home/Downloads/Silent Hill 3 Full-Rip/Silent Hill 3" "$W/s5.log" ||
    bad "no dialog: the game folder in ~/Downloads was not found ($(tail3 "$W/s5.log"))"
has_ini "$W/data" "$W/home/Downloads/Silent Hill 3 Full-Rip/Silent Hill 3" ||
    bad "no dialog: the found folder is not saved"

# 6. Without SH3_HOME the settings go to ~/Library/Application Support/sh3-pc, made when missing.
mkdir -p "$W/home2"
run "$W/s6.log" 6 env HOME="$W/home2" SDL_AUDIODRIVER=dummy PATH="$W/empty" "$BIN" --game "$W/pickgame"
[ -f "$W/home2/Library/Application Support/sh3-pc/sh3-pc.ini" ] ||
    bad "default settings folder: no ~/Library/Application Support/sh3-pc/sh3-pc.ini ($(tail3 "$W/s6.log"))"
has_ini "$W/home2/Library/Application Support/sh3-pc" "$W/pickgame" ||
    bad "default settings folder: the game folder is not saved there"

# 7. sh3-pc.app moved somewhere else: its signature and bundled SDL2 hold, and a game folder beside it is found.
app_bad=0
if [ -x "$APP/Contents/MacOS/sh3-pc" ] && [ -f "$APP/Contents/Frameworks/libSDL2-2.0.0.dylib" ]; then
    mkdir -p "$W/apps"
    cp -R "$APP" "$W/apps/"
    codesign --verify --strict "$W/apps/sh3-pc.app" 2>/dev/null || { bad "app bundle: codesign --verify failed"; app_bad=1; }
    stub_game "$W/apps/Silent Hill 3"
    mkdir -p "$W/data2"
    sample_this=1
    run "$W/s7.log" 6 env HOME="$W/home" SH3_HOME="$W/data2" SDL_AUDIODRIVER=dummy PATH="$W/empty" \
        "$W/apps/sh3-pc.app/Contents/MacOS/sh3-pc"
    sample_this=0
    if ! grep -q "launcher: found the game folder at $W/apps/Silent Hill 3" "$W/s7.log"; then
        bad "app bundle: a game folder beside sh3-pc.app was not found (exit $last_status: $(tail3 "$W/s7.log"))"
        app_bad=1
    fi
    if ! has_ini "$W/data2" "$W/apps/Silent Hill 3"; then
        bad "app bundle: the folder beside the app is not saved"
        app_bad=1
    fi
    if [ "$app_bad" != 0 ]; then
        echo "note: the app run ended with status $last_status; its log:"
        sed 's/^/    /' "$W/s7.log" 2>/dev/null | head -n 80
        echo "note: the app process 2 s in:"
        sed 's/^/    /' "$W/s7.log.ps" 2>/dev/null
        sed 's/^/    /' "$W/s7.log.sample" 2>/dev/null | head -n 90
        otool -L "$W/apps/sh3-pc.app/Contents/MacOS/sh3-pc" 2>&1 | sed 's/^/    /'
        otool -l "$W/apps/sh3-pc.app/Contents/MacOS/sh3-pc" 2>&1 | grep -A2 LC_RPATH | sed 's/^/    /'
        codesign -dv "$W/apps/sh3-pc.app" 2>&1 | sed 's/^/    /'
    fi
else
    echo "note: $APP is not built; skipping the app bundle checks"
fi

# 8. Play through Wine (launcher-only build): a stand-in wine. Only on a display where the window and its OpenGL
# context open (the first run's log then has the soundtrack loader's line). Two Returns: the first clears the splash
# screen's "Press Enter or A", the second picks Play.
if grep -q "launcher: no menu sounds in sd.afs" "$W/s1.log"; then
    cat > "$W/bin/wine" <<'SH'
#!/bin/sh
echo "wine-stub: $*"
SH
    chmod +x "$W/bin/wine"
    stub_game "$W/playgame"
    printf '1' > "$W/playgame/savedata/port-credits"  # no credits roll: straight to the menu
    printf '1' > "$W/data/port-credits"
    rm -f "$W/data/sh3-pc.ini"
    run "$W/s8.log" 20 env HOME="$W/home" SH3_HOME="$W/data" SDL_AUDIODRIVER=dummy PATH="$W/bin" \
        SH3_LAUNCHER=1 SH3_KEYS="8:Return,11:Return" "$BIN" --game "$W/playgame"
    grep -q "launcher: starting the copy's own $W/playgame/sh3.exe with $W/bin/wine" "$W/s8.log" ||
        bad "Play: Wine was not started with the copy's sh3.exe ($(tail3 "$W/s8.log"))"
    grep -q "wine-stub: .*$W/playgame/sh3.exe" "$W/s8.log" ||
        bad "Play: the stand-in Wine did not get sh3.exe ($(tail3 "$W/s8.log"))"
else
    echo "note: no window and OpenGL context in this run; the Play-through-Wine check is skipped"
    tail -n 12 "$W/s1.log"
fi

if [ "$fail" != 0 ]; then
    echo "macos smoke: FAILED"
    exit 1
fi
echo "macos smoke: all checks passed"
