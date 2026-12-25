#!/usr/bin/env bash
# The Options > Silent Hill 3 Modernized row end to end, through the launcher's own menu, with no game files.
#
#   bash tests/modernized_e2e.sh     (bash tests/run.sh does this after building the launcher)
#
# There is no Silent Hill 3 Modernized to download, so tests/stub_game.c stands in for its build: copied into
# mods/sh3-modernized/ as modernized.exe, which is what the row looks for. Scripted keys walk the real menu - Down
# to Options, Return to open it, fifteen more Downs to the seventeenth row, Return - and what is checked is what
# the row promises: the build is found in mods/sh3-modernized/, started from that folder, the launcher stays open
# as the watcher while it runs, SH3_WATCH_KILL_MS ends it, and the launcher exits 0.
set -u
cd "$(dirname "$0")/.." || exit 1
ZIG=${ZIG:-build/.tools/zig-windows-x86_64-0.13.0/zig.exe}
OUT=build/tests/modernized
fail=0
bad() { echo "FAILED: $1"; fail=1; }

[ -f build/wcheck/sh3.exe ] || { echo "build/wcheck/sh3.exe is missing: run bash build/wcheck.sh first"; exit 1; }
[ -f dist/SDL2.dll ] || { echo "dist/SDL2.dll is missing: the launcher opens its window with it"; exit 1; }

rm -rf "$OUT"
mkdir -p "$OUT/game/data" "$OUT/game/mods/sh3-modernized" "$OUT/launcher/savedata"
# No first-launch credits screen in the middle of the script.
touch "$OUT/game/port-credits" "$OUT/launcher/savedata/port-credits"
# The stand-in build. It writes stub-survived.txt only if it is still alive after six seconds, so a run that did
# not end it fails instead of passing quietly.
"$ZIG" cc -target x86_64-windows-gnu -O1 tests/stub_game.c -o "$OUT/game/mods/sh3-modernized/modernized.exe" || exit 1
# The game folder has to be a game folder for the launcher to make it current: this sh3.exe is only what
# rt_game_dir points at, and nothing in this test starts it.
"$ZIG" cc -target x86_64-windows-gnu -O1 tests/stub_game.c -o "$OUT/game/sh3.exe" || exit 1
cp build/wcheck/sh3.exe "$OUT/launcher/sh3-pc-launcher.exe" || exit 1
cp dist/SDL2.dll "$OUT/launcher/" || exit 1
printf 'resolution=1280x720\nfullscreen=0\nautoupdate=0\n' > "$OUT/game/sh3.ini"
game=$(cd "$OUT/game" && { pwd -W 2>/dev/null || pwd; } | sed 's#/#\\#g')
printf '# written by the launcher: the folder holding sh3.exe and data/\ngame=%s\n' "$game" > "$OUT/launcher/sh3-pc.ini"

# 9 s: the warning screen; 12: Down to Options; 13: Return opens it; then one Down per 0.5 s to the seventeenth
# row (Resolution ... Install a mod, Silent Hill 3 Modernized), Return.
KEYS="9:Return,12:Down,13:Return,14.5:Down,15:Down,15.5:Down,16:Down,16.5:Down,17:Down,17.5:Down,18:Down,18.5:Down,19:Down,19.5:Down,20:Down,20.5:Down,21:Down,21.5:Down,22.5:Return"
( cd "$OUT/launcher" && SH3_LAUNCHER=1 SH3_CONFIRM=no SH3_REGISTRY_READY=1 SH3_WATCH_KILL_MS=1500 SH3_KEYS="$KEYS" \
    timeout -s KILL 36 ./sh3-pc-launcher.exe > run.log 2>&1 )
code=$?
log="$OUT/launcher/run.log"

[ "$code" = 0 ] || bad "the launcher exited $code; expected 0 once Modernized had been ended"
grep -q "launcher: started Silent Hill 3 Modernized: .*modernized.exe" "$log" ||
    bad "the row did not start the build in mods/sh3-modernized/"
grep -q "watchdog: Ctrl+Alt+End ends the game if it stops answering" "$log" || bad "the watcher did not register"
grep -q "watchdog: SH3_WATCH_KILL_MS, ending the game" "$log" || bad "the watcher did not end it"
[ -f "$OUT/game/mods/sh3-modernized/stub-survived.txt" ] && bad "the build was still running after the kill"
[ -f "$OUT/game/mods/sh3-modernized/modernized.exe" ] || bad "the build the player put there was consumed"

if [ "$fail" = 0 ]; then echo "modernized: the menu row started the build from mods/sh3-modernized/ and exited 0"; fi
exit "$fail"
