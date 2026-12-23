#!/usr/bin/env bash
# The Linux launcher's start, end to end on a virtual display (Xvfb), with stub game folders and no game files:
# how it finds the game folder, what it remembers, the stand-in pickers (plain path, a warning line before it, a
# file:// URI with %20, kdialog's arguments), a refused folder's sentence, the same from inside the AppImage, and
# Play through a stand-in Wine: --stop ends the game, and the game's savedata/disp.ini settings survive the stop.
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
    echo "== inside the AppImage --stop reaches the port and says no game is running"
    out=$( cd "$W/ai" && HOME="$W/ai" PATH="$W/sysbin" SH3_HOME="$W/ai/data" APPIMAGE_EXTRACT_AND_RUN=1 "$W/ai/sh3-pc-test.AppImage" --stop 2>&1 )
    code=$?
    [ "$code" = 0 ] || bad "the AppImage --stop exited $code; expected 0"
    echo "$out" | grep -q "no game from this launcher is running" || bad "the AppImage did not pass --stop to the port ($out)"
    grep -q "^game=.*ai/Silent Hill 3\$" "$W/ai/data/sh3-pc.ini" 2>/dev/null || bad "the AppImage did not save the game folder"
    opened "$W/e.log" "AppImage"

    echo "== inside the AppImage the picker runs without the bundled libraries, and a file:// URI is decoded"
    mkdir -p "$W/ai2" "$W/aibin" "$W/airun" "$W/aidata" "$W/aigame/Silent Hill 3/data" "$W/aigame/Silent Hill 3/savedata"
    touch "$W/aigame/Silent Hill 3/savedata/port-credits"
    printf 'stub' > "$W/aigame/Silent Hill 3/sh3.exe"
    cp "$APPIMAGE" "$W/ai2/sh3-pc-pick.AppImage"
    chmod +x "$W/ai2/sh3-pc-pick.AppImage"
    for t in sh dirname readlink mkdir cmp cp chmod; do ln -sf "$W/sysbin/$t" "$W/aibin/$t"; done
    cat > "$W/aibin/zenity" <<'SH'
#!/bin/sh
# Under the AppImage: the picker must not inherit AppRun's bundled libraries, and it answers with a file:// URI.
if [ -n "${LD_LIBRARY_PATH:-}" ] || [ -n "${LD_PRELOAD:-}" ]; then
    echo "the picker inherited LD_LIBRARY_PATH=$LD_LIBRARY_PATH LD_PRELOAD=$LD_PRELOAD" >&2
    exit 3
fi
printf 'file://%s\n' "$URI_PICK"
SH
    chmod +x "$W/aibin/zenity"
    ( cd "$W/airun" && run7 "$W/e2.log" HOME="$W/home" PATH="$W/aibin" SH3_HOME="$W/aidata" URI_PICK="$W/aigame/Silent%20Hill%203" APPIMAGE_EXTRACT_AND_RUN=1 "$W/ai2/sh3-pc-pick.AppImage" )
    [ -x "$W/aidata/sh3" ] || bad "AppRun did not copy the port into SH3_HOME (picker run)"
    grep -q "inherited LD_LIBRARY_PATH" "$W/e2.log" && bad "the picker inherited LD_LIBRARY_PATH from AppRun"
    grep -q "launcher: picked .*aigame/Silent Hill 3 (with zenity)" "$W/e2.log" || bad "the AppImage's picker answer was not used (log: $(grep 'picked\|no folder' "$W/e2.log" | tr '\n' ' '))"
    grep -q "^game=.*aigame/Silent Hill 3\$" "$W/aidata/sh3-pc.ini" 2>/dev/null || bad "the AppImage did not save the folder the picker named"
    opened "$W/e2.log" "AppImage picker"
else
    echo "== the packed AppImage is not there: skipped (build it with tools/build-linux.sh --appimage)"
fi

echo "== a picker's warning line and a file:// URI with %20 are handled, and the picker keeps the system libraries"
mkdir -p "$W/uri/Silent Hill 3/data" "$W/uri/Silent Hill 3/savedata" "$W/uri_bin"
touch "$W/uri/Silent Hill 3/savedata/port-credits"
printf 'stub' > "$W/uri/Silent Hill 3/sh3.exe"
for t in sh dirname readlink mkdir cmp cp chmod; do
    for d in /bin /usr/bin; do
        if [ -x "$d/$t" ]; then ln -sf "$d/$t" "$W/uri_bin/$t"; break; fi
    done
done
cat > "$W/uri_bin/zenity" <<'SH'
#!/bin/sh
# Like a real picker under the AppImage: it must not inherit the bundled libraries, and it can print a warning
# line before its answer, or answer with a file:// URI.
if [ -n "${LD_LIBRARY_PATH:-}" ] || [ -n "${LD_PRELOAD:-}" ]; then
    echo "the picker inherited LD_LIBRARY_PATH=$LD_LIBRARY_PATH LD_PRELOAD=$LD_PRELOAD" >&2
    exit 3
fi
echo "Gtk-WARNING: a warning line before the answer"
printf 'file://%s\n' "$URI_PICK"
SH
chmod +x "$W/uri_bin/zenity"
rm -f "$W/port/sh3-pc.ini"
run7 "$W/f.log" HOME="$W/home" PATH="$W/uri_bin" LD_LIBRARY_PATH="$W/bundled/lib" URI_PICK="$W/uri/Silent%20Hill%203" "$W/port/sh3"
grep -q "launcher: picked .*uri/Silent Hill 3 (with zenity)" "$W/f.log" || bad "the file:// URI from the picker was not decoded into the folder (log: $(grep 'picked\|no folder' "$W/f.log" | tr '\n' ' '))"
grep -q "^game=.*uri/Silent Hill 3\$" "$W/port/sh3-pc.ini" 2>/dev/null || bad "the folder named by the file:// URI was not saved"
grep -q "inherited LD_LIBRARY_PATH" "$W/f.log" && bad "the picker inherited LD_LIBRARY_PATH"
opened "$W/f.log" "picker URI"

echo "== kdialog's arguments, a warning line before the path, and the folder it names"
mkdir -p "$W/kd_bin"
cat > "$W/kd_bin/kdialog" <<'SH'
#!/bin/sh
# The way kdialog is called: --title <title> --getexistingdirectory <start folder>, the folder printed on stdout.
if [ "$1" != "--title" ] || [ "$3" != "--getexistingdirectory" ] || [ -z "$4" ]; then
    echo "kdialog: unexpected arguments: $*" >&2
    exit 4
fi
echo "kf.kio.widgets: a warning line before the answer"
printf '%s\n' "$KDIALOG_PICK"
SH
chmod +x "$W/kd_bin/kdialog"
rm -f "$W/port/sh3-pc.ini"
run7 "$W/g.log" HOME="$W/home" PATH="$W/kd_bin" KDIALOG_PICK="$W/pickgame" "$W/port/sh3"
grep -q "launcher: picked .*pickgame (with kdialog)" "$W/g.log" || bad "kdialog was not asked the way kdialog expects, or its path line was not read (log: $(grep 'kdialog\|no folder' "$W/g.log" | tr '\n' ' '))"
grep -q "^game=.*pickgame\$" "$W/port/sh3-pc.ini" 2>/dev/null || bad "kdialog's folder was not saved"
opened "$W/g.log" "kdialog"

echo "== a game folder that is a link inside the picked folder is found"
mkdir -p "$W/linkreal/Silent Hill 3/data" "$W/linkreal/Silent Hill 3/savedata" "$W/links"
touch "$W/linkreal/Silent Hill 3/savedata/port-credits"
printf 'stub' > "$W/linkreal/Silent Hill 3/sh3.exe"
ln -s "$W/linkreal/Silent Hill 3" "$W/links/Silent Hill 3"
rm -f "$W/port/sh3-pc.ini"
run7 "$W/h.log" HOME="$W/home" PATH="$W/empty" "$W/port/sh3" --game "$W/links"
grep -q "launcher: the game folder is .*links/Silent Hill 3 (inside" "$W/h.log" || bad "a linked game folder under the picked folder was not found"
grep -q "^game=.*linkreal/Silent Hill 3\$" "$W/port/sh3-pc.ini" 2>/dev/null || bad "the linked game folder was not saved"
opened "$W/h.log" "linked folder"

echo "== a folder that has sh3.exe but no data/ is refused, and the sentence says what is missing"
mkdir -p "$W/broken"
printf 'stub' > "$W/broken/sh3.exe"
rm -f "$W/port/sh3-pc.ini"
run7 "$W/i.log" HOME="$W/home" PATH="$W/empty" "$W/port/sh3" --game "$W/broken"
grep -q "It has sh3.exe, but no data/ folder." "$W/i.log" || bad "the refusal did not say what the folder is missing"
[ -f "$W/port/sh3-pc.ini" ] && bad "a folder that is not the game was saved in sh3-pc.ini"

echo "== Play through a stand-in Wine: --stop ends the game, and the game's disp.ini settings are kept"
mkdir -p "$W/wbin" "$W/play/game/data" "$W/play/game/savedata" "$W/play/port"
cp "$BIN" "$W/play/port/sh3"
printf 'stub' > "$W/play/game/sh3.exe"
: > "$W/play/game/savedata/port-credits"
printf 'resolution 1280 720\nfullscreen 0\n' > "$W/play/disp.orig"
disp_bytes=$(wc -c < "$W/play/disp.orig" | tr -d ' ')
cp "$W/play/disp.orig" "$W/play/game/savedata/disp.ini"
cat > "$W/wbin/wine" <<'SH'
#!/bin/sh
# A stand-in Wine: reg add is acknowledged, and sh3.exe behaves like the 2003 game at its warning screen - it notes
# how big savedata/disp.ini was when it started, empties it, and waits until it is stopped.
if [ "${1:-}" = "reg" ]; then exit 0; fi
echo "wine-stub: $*" >> "$WINE_STUB_LOG"
exe=$1
dir=$(dirname "$exe")
wc -c < "$dir/savedata/disp.ini" 2>/dev/null | tr -d ' ' > "$dir/stub-saw-disp.txt"
: > "$dir/savedata/disp.ini"
echo $$ > "$STUB_PIDFILE"
exec sleep 120
SH
chmod +x "$W/wbin/wine"

# play_stop <log> <name> <runner log line> [signal]: starts the launcher on the virtual display, waits for the
# stand-in game to empty disp.ini, stops it with --stop as a player at another terminal would (or, with "signal",
# sends SIGTERM to the launcher itself, as Ctrl+C or a closed terminal does), and checks the launcher exits 0
# with the settings put back and the game gone. PLAY_RUNNER=proton starts the run with SH3_RUNNER=proton.
play_stop() {
    local log=$1 name=$2 runner_line=$3 how=${4:-stop} lp i=0 code=0 out spid lpid
    rm -f "$W/play/game/stub-game.pid" "$W/play/game/stub-saw-disp.txt" "$W/play/port/game.pid"
    xvfb-run -a timeout -s KILL 45 env SDL_AUDIODRIVER=dummy LIBGL_ALWAYS_SOFTWARE=1 HOME="$W/home" \
        PATH="$W/wbin:/usr/bin:/bin" WINE_STUB_LOG="$W/play/wine.log" STUB_PIDFILE="$W/play/game/stub-game.pid" \
        SH3_RUNNER="${PLAY_RUNNER:-}" SH3_LAUNCHER=1 SH3_KEYS="8:Return,11:Return" \
        "$W/play/port/sh3" --game "$W/play/game" > "$log" 2>&1 &
    lp=$!
    while [ ! -s "$W/play/game/stub-game.pid" ] && [ "$i" -lt 300 ] && kill -0 "$lp" 2>/dev/null; do sleep 0.1; i=$((i + 1)); done
    if [ ! -s "$W/play/game/stub-game.pid" ]; then
        bad "$name: the stand-in game did not start (log: $(tail -n 4 "$log" | tr '\n' ' '))"
        kill -9 "$lp" 2>/dev/null
        wait "$lp" 2>/dev/null
        return 1
    fi
    grep -q "$runner_line" "$log" || bad "$name: the log does not name the runner the game was started with"
    grep -q "launcher: game process id " "$log" || bad "$name: the launcher did not log the game's process id"
    grep -q "wine-stub: .*sh3.exe" "$W/play/wine.log" ||
        bad "$name: the stand-in Wine did not get sh3.exe ($(tail -n 2 "$W/play/wine.log" | tr '\n' ' '))"
    [ -s "$W/play/port/game.pid" ] || bad "$name: game.pid was not in the launcher's settings folder while the game ran"
    [ -s "$W/play/game/savedata/disp.ini" ] && bad "$name: the stand-in game did not empty disp.ini"
    spid=$(cat "$W/play/game/stub-game.pid")
    if [ "$how" = signal ]; then
        # The launcher is the parent of the game child: /proc/<pid>/stat field 4. SIGTERM to it, as Ctrl+C or a
        # closed terminal sends.
        lpid=$(awk '{print $4}' "/proc/$spid/stat" 2>/dev/null)
        [ -n "$lpid" ] || bad "$name: the launcher's process id was not found in /proc"
        kill -TERM "$lpid" 2>/dev/null
    else
        out=$("$W/play/port/sh3" --stop 2>&1)
        echo "$out" > "$W/play/stop.out"
        echo "$out" | grep -q "the game is stopped" || bad "$name: --stop did not stop the game ($out)"
    fi
    i=0
    while kill -0 "$lp" 2>/dev/null && [ "$i" -lt 100 ]; do sleep 0.1; i=$((i + 1)); done
    if kill -0 "$lp" 2>/dev/null; then
        bad "$name: the launcher did not exit after the stop"
        kill -9 "$lp" 2>/dev/null
    fi
    wait "$lp"
    code=$?
    [ "$code" = 0 ] || bad "$name: the launcher exited $code after the stop; expected 0"
    kill -0 "$spid" 2>/dev/null && bad "$name: the stand-in game (process $spid) is still running after the stop"
    [ -e "$W/play/port/game.pid" ] && bad "$name: game.pid was left behind after the stop"
    grep -q "launcher: savedata/disp.ini was empty (the game did not exit cleanly): restored the last display settings" "$log" ||
        bad "$name: the launcher did not say it restored disp.ini"
    cmp -s "$W/play/disp.orig" "$W/play/game/savedata/disp.ini" || bad "$name: the stopped game's disp.ini was not restored"
    return 0
}

play_stop "$W/p1.log" "Play" "launcher: starting the copy's own .*sh3.exe with $W/wbin/wine"
[ "$(cat "$W/play/game/stub-saw-disp.txt" 2>/dev/null)" = "$disp_bytes" ] ||
    bad "Play: the game did not start with the saved disp.ini settings (saw $(cat "$W/play/game/stub-saw-disp.txt" 2>/dev/null))"
ls "$W/play/port"/disp-*.ini.keep >/dev/null 2>&1 || bad "Play: the launcher kept no copy of the display settings"

# A launcher that died or a power cut leaves disp.ini empty: before Play the settings are put back, so the game
# starts with them and never says "A crash occurred the last time the game was played." This run also has
# SH3_RUNNER=proton (a stand-in Steam Proton must be used in place of Wine, with the compat data path set) and is
# ended with SIGTERM to the launcher instead of --stop.
mkdir -p "$W/home/.local/share/sh3-pc" "$W/home/.local/share/Steam/steamapps/common/Proton Experimental"
cat > "$W/home/.local/share/Steam/steamapps/common/Proton Experimental/proton" <<'SH'
#!/bin/sh
# A stand-in Steam Proton: "proton run <exe>", reg add is acknowledged, and the game is handed to the stand-in Wine.
if [ "${1:-}" != "run" ]; then exit 2; fi
shift
echo "proton-stub: data=${STEAM_COMPAT_DATA_PATH:-none} $*" >> "$WINE_STUB_LOG"
exec wine "$@"
SH
chmod +x "$W/home/.local/share/Steam/steamapps/common/Proton Experimental/proton"
: > "$W/play/game/savedata/disp.ini"
rm -f "$W/play/game/stub-saw-disp.txt" "$W/play/wine.log"
PLAY_RUNNER=proton play_stop "$W/p2.log" "Play from an empty disp.ini with SH3_RUNNER=proton" \
    "launcher: starting the copy's own .*sh3.exe with Proton ($W/home/.local/share/Steam/steamapps/common/Proton Experimental/proton)" signal
grep -q "proton-stub: data=.*sh3-pc/proton .*sh3.exe" "$W/play/wine.log" ||
    bad "SH3_RUNNER=proton: the stand-in Proton was not started with the compat data path ($(tail -n 2 "$W/play/wine.log" | tr '\n' ' '))"
[ "$(cat "$W/play/game/stub-saw-disp.txt" 2>/dev/null)" = "$disp_bytes" ] ||
    bad "Play from an empty disp.ini: the settings were not put back before the game started (saw $(cat "$W/play/game/stub-saw-disp.txt" 2>/dev/null))"
[ "$(grep -c "restored the last display settings" "$W/p2.log")" -ge 2 ] ||
    bad "Play from an empty disp.ini: disp.ini was not restored before and after the run"

# With no game running, --stop says so and exits 0; a stale game.pid that is not a process group of its own
# (an unrelated process or none) is not signalled.
out=$("$W/port/sh3" --stop 2>&1)
code=$?
[ "$code" = 0 ] || bad "--stop with no game exited $code; expected 0"
echo "$out" | grep -q "no game from this launcher is running" || bad "--stop with no game did not say so ($out)"

if [ "$fail" = 0 ]; then echo "linux smoke: all checks passed"; fi
exit "$fail"
