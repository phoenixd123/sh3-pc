#!/usr/bin/env bash
# The launcher's Play row end to end, with no game files: tests/stub_game.c stands in for the copy's own sh3.exe.
#
#   bash tests/play_e2e.sh          (bash tests/run.sh does this after building the launcher)
#
# Scripted keys drive the menu (9 s: the splash, 11 s: Play). The two prompts the Play path raises - "write the
# registry entry?" and "start the game's own sh3.exe?" - are answered by SH3_CONFIRM=yes, and SH3_REGISTRY_READY
# stands in for the machine registry entry that writing would need an administrator prompt for.
#
# SH3_WATCH_KILL_MS ends the stub two seconds in, so what the run proves is the whole chain: Play -> confirm ->
# CreateProcess of sh3.exe -> hidden launcher window -> watcher registering Ctrl+Alt+End -> kill -> exit 0. The
# stub writes stub-survived.txt only if it reaches six seconds, so a kill that did not land is caught. It empties
# savedata/disp.ini at start, like the 2003 game, so the run also proves that the launcher keeps the game's display
# settings in its settings folder and puts them back after the kill. A second run, from an empty disp.ini, proves
# they are put back before Play; a third, from an empty one with nothing kept, that the empty file is removed; and
# a fourth, from a deleted one, that the kept copy is dropped and the file is not put back.
set -u
cd "$(dirname "$0")/.." || exit 1
ZIG=${ZIG:-build/.tools/zig-windows-x86_64-0.13.0/zig.exe}
OUT=build/tests/play
fail=0
bad() { echo "FAILED: $1"; fail=1; }

[ -f build/wcheck/sh3.exe ] || { echo "build/wcheck/sh3.exe is missing: run bash build/wcheck.sh first"; exit 1; }
[ -f dist/SDL2.dll ] || { echo "dist/SDL2.dll is missing: the launcher opens its window with it"; exit 1; }

rm -rf "$OUT"
mkdir -p "$OUT/game/data" "$OUT/game/savedata" "$OUT/launcher/savedata"
# No first-launch credits screen in the middle of the script: the launcher looks for the marker in its working
# folder, which is the game folder once the Play path can run, and in its own savedata/ before that.
touch "$OUT/game/port-credits" "$OUT/launcher/savedata/port-credits"
"$ZIG" cc -target x86_64-windows-gnu -O1 tests/stub_game.c -o "$OUT/game/sh3.exe" || exit 1
cp build/wcheck/sh3.exe "$OUT/launcher/sh3-pc-launcher.exe" || exit 1
cp dist/SDL2.dll "$OUT/launcher/" || exit 1
# The launcher's own sh3.ini and sh3-pc.ini. The folder they name is made current at startup, and the game
# folder's own sh3.ini is the one the Options rows read, so both are written below.
printf 'resolution=1280x720\nfullscreen=0\nmute=1\nautoupdate=0\n' > "$OUT/launcher/sh3.ini"
# backslashes, the way the launcher writes it, so it does not rewrite the file at startup
# (autoupdate=0: no release check and no update screen in the middle of a scripted run)
game=$(cd "$OUT/game" && { pwd -W 2>/dev/null || pwd; } | sed 's#/#\\#g')
printf '# written by the launcher: the folder holding sh3.exe and data/\ngame=%s\n' "$game" > "$OUT/launcher/sh3-pc.ini"

# The game folder's own sh3.ini: autoupdate=0 for the same reason, and cam_mod=1 so the run also proves the
# Options > Camera mod row's side of the contract - the player's unpacked mod is staged beside sh3.exe.
printf 'resolution=1280x720\nfullscreen=0\nmute=1\nautoupdate=0\ncam_mod=1\n' > "$OUT/game/sh3.ini"
mkdir -p "$OUT/game/mods/camera-mod"
printf 'the camera mod' > "$OUT/game/mods/camera-mod/d3d8.dll"
# The game's own display settings file (the 2003 game's savedata/disp.ini), as a clean exit leaves it.
printf 'resolution 1280 720\nfullscreen 0\n' > "$OUT/launcher/disp.orig"
cp "$OUT/launcher/disp.orig" "$OUT/game/savedata/disp.ini"
disp_bytes=$(wc -c < "$OUT/launcher/disp.orig" | tr -d ' ')

( cd "$OUT/launcher" && SH3_LAUNCHER=1 SH3_CONFIRM=yes SH3_REGISTRY_READY=1 SH3_WATCH_KILL_MS=2000 \
    SH3_KEYS="9:Return,12:Return" timeout -s KILL 40 ./sh3-pc-launcher.exe > run.log 2>&1 )
code=$?
log="$OUT/launcher/run.log"

[ "$code" = 0 ] || bad "the launcher exited $code; expected 0 once the game it started had been ended"
grep -q "confirm: .* -> yes" "$log" || bad "SH3_CONFIRM did not answer the Play prompts"
grep -q "launcher: started the copy's own" "$log" || bad "Play did not start the stub sh3.exe"
grep -q "watchdog: Ctrl+Alt+End ends the game if it stops answering" "$log" || bad "the watcher did not register Ctrl+Alt+End"
grep -q "watchdog: SH3_WATCH_KILL_MS, ending the game" "$log" || bad "the watcher did not end the stub"
[ -f "$OUT/game/stub-survived.txt" ] && bad "the stub was still running after the kill"
# cam_mod=1 in the game folder's sh3.ini: the launcher stages the mod from mods/camera-mod/ before Play.
grep -q "camera mod: staged d3d8.dll" "$log" || bad "cam_mod=1 did not stage the camera mod beside sh3.exe"
[ -f "$OUT/game/d3d8.dll" ] && [ -f "$OUT/game/camera-mod.staged" ] || bad "the camera mod is not beside sh3.exe"

# savedata/disp.ini: the stub saw the settings, emptied them and was killed; the launcher put them back from the copy
# it keeps in its settings folder (disp-<id>.ini.keep).
[ "$(cat "$OUT/game/stub-saw-disp.txt" 2>/dev/null)" = "$disp_bytes" ] ||
    bad "the stub game did not start with the saved disp.ini settings (saw $(cat "$OUT/game/stub-saw-disp.txt" 2>/dev/null))"
cmp -s "$OUT/launcher/disp.orig" "$OUT/game/savedata/disp.ini" || bad "the killed game's disp.ini was not restored"
ls "$OUT/launcher"/disp-*.ini.keep >/dev/null 2>&1 || bad "the launcher kept no copy of the display settings"
cmp -s "$OUT/launcher/disp.orig" "$OUT/launcher"/disp-*.ini.keep || bad "the kept disp.ini is not the game's own settings"
grep -q "launcher: savedata/disp.ini was empty (the game did not exit cleanly): restored the last display settings" "$log" ||
    bad "the launcher did not say it restored disp.ini"

# A second run from an empty disp.ini - a launcher that died, or a power cut: the settings are put back before
# Play, so the 2003 game finds them and never says "A crash occurred the last time the game was played."
: > "$OUT/game/savedata/disp.ini"
rm -f "$OUT/game/stub-saw-disp.txt" "$OUT/game/stub-survived.txt" "$OUT/game/d3d8.dll" "$OUT/game/camera-mod.staged"
printf 'resolution=1280x720\nfullscreen=0\nmute=1\nautoupdate=0\ncam_mod=0\n' > "$OUT/game/sh3.ini"
( cd "$OUT/launcher" && SH3_LAUNCHER=1 SH3_CONFIRM=yes SH3_REGISTRY_READY=1 SH3_WATCH_KILL_MS=2000 \
    SH3_KEYS="9:Return,12:Return" timeout -s KILL 40 ./sh3-pc-launcher.exe > run2.log 2>&1 )
code=$?
log2="$OUT/launcher/run2.log"
[ "$code" = 0 ] || bad "the second run exited $code; expected 0 once the game it started had been ended"
[ "$(cat "$OUT/game/stub-saw-disp.txt" 2>/dev/null)" = "$disp_bytes" ] ||
    bad "Play did not put the saved disp.ini back before starting the game (saw $(cat "$OUT/game/stub-saw-disp.txt" 2>/dev/null))"
[ "$(grep -c "restored the last display settings" "$log2")" -ge 2 ] ||
    bad "disp.ini was not restored before and after the second run ($(grep -c "restored the last display settings" "$log2"))"
cmp -s "$OUT/launcher/disp.orig" "$OUT/game/savedata/disp.ini" || bad "the second run's disp.ini is not the game's own settings"

# Third run: the state a player of an older launcher is in - an empty disp.ini and no kept copy (the stop happened
# before any settings were kept). Removing the empty file is a first run to the game: defaults, and no "A crash
# occurred the last time the game was played." message.
keep_file=$(ls "$OUT/launcher"/disp-*.ini.keep)
rm -f "$keep_file" "$OUT/game/stub-saw-disp.txt" "$OUT/game/stub-survived.txt"
: > "$OUT/game/savedata/disp.ini"
( cd "$OUT/launcher" && SH3_LAUNCHER=1 SH3_CONFIRM=yes SH3_REGISTRY_READY=1 SH3_WATCH_KILL_MS=2000 \
    SH3_KEYS="9:Return,12:Return" timeout -s KILL 40 ./sh3-pc-launcher.exe > run3.log 2>&1 )
code=$?
log3="$OUT/launcher/run3.log"
[ "$code" = 0 ] || bad "the third run exited $code; expected 0 once the game it started had been ended"
[ "$(cat "$OUT/game/stub-saw-disp.txt" 2>/dev/null)" = "-1" ] ||
    bad "an empty disp.ini with nothing kept was not removed before Play (the stub saw $(cat "$OUT/game/stub-saw-disp.txt" 2>/dev/null) bytes)"
grep -q "launcher: savedata/disp.ini was empty and no settings were kept: removed it, so the game starts with its defaults" "$log3" ||
    bad "the launcher did not say it removed the empty disp.ini"
[ -f "$OUT/game/savedata/disp.ini" ] && bad "the empty disp.ini is still there after the third run"
ls "$OUT/launcher"/disp-*.ini.keep >/dev/null 2>&1 && bad "a kept disp.ini appeared although there were no settings to keep"

# Fourth run: the player deleted savedata/disp.ini to reset the game's settings. The kept copy must go, and the
# file must not be put back.
cp "$OUT/launcher/disp.orig" "$keep_file"
rm -f "$OUT/game/savedata/disp.ini" "$OUT/game/stub-saw-disp.txt" "$OUT/game/stub-survived.txt"
( cd "$OUT/launcher" && SH3_LAUNCHER=1 SH3_CONFIRM=yes SH3_REGISTRY_READY=1 SH3_WATCH_KILL_MS=2000 \
    SH3_KEYS="9:Return,12:Return" timeout -s KILL 40 ./sh3-pc-launcher.exe > run4.log 2>&1 )
code=$?
log4="$OUT/launcher/run4.log"
[ "$code" = 0 ] || bad "the fourth run exited $code; expected 0 once the game it started had been ended"
[ "$(cat "$OUT/game/stub-saw-disp.txt" 2>/dev/null)" = "-1" ] ||
    bad "Play started with a disp.ini although the player had deleted it (the stub saw $(cat "$OUT/game/stub-saw-disp.txt" 2>/dev/null) bytes)"
[ -e "$keep_file" ] && bad "the kept disp.ini was not dropped when the player deleted savedata/disp.ini"
[ -f "$OUT/game/savedata/disp.ini" ] && bad "a deleted disp.ini was put back"
grep -q "restored the last display settings" "$log4" && bad "a deleted disp.ini was reported as restored"

if [ "$fail" = 0 ]; then
    echo "play: all checks passed (menu -> camera mod staged -> sh3.exe -> kill -> disp.ini kept and restored -> empty disp.ini removed -> deleted disp.ini stays deleted -> exit 0)"
fi
exit "$fail"
