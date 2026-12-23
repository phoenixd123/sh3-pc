#!/usr/bin/env bash
# The game folder on Windows, end to end: --game accepts the folder above the install (the wrapper an archive was
# unpacked into), and a folder that is not the game is refused with a sentence that says what is missing.
#
#   bash tests/folder_e2e.sh    (bash tests/run.sh does this after building the launcher)
#
# A wrapper folder holds the install in a folder of its own, two levels down here. The refused folders hold only
# sh3.exe or only data/. SH3_CONFIRM=no answers the message boxes so a scripted run never waits on one.
set -u
cd "$(dirname "$0")/.." || exit 1
ZIG=${ZIG:-build/.tools/zig-windows-x86_64-0.13.0/zig.exe}
OUT=build/tests/folder
fail=0
bad() { echo "FAILED: $1"; fail=1; }
win() { ( cd "$1" && { pwd -W 2>/dev/null || pwd; } ); }

[ -f build/wcheck/sh3.exe ] || { echo "build/wcheck/sh3.exe is missing: run bash build/wcheck.sh first"; exit 1; }
[ -f dist/SDL2.dll ] || { echo "dist/SDL2.dll is missing: the launcher opens its window with it"; exit 1; }

rm -rf "$OUT"
mkdir -p "$OUT/wrapper/Silent Hill 3 Full-Rip/Silent Hill 3/data" "$OUT/wrapper/Silent Hill 3 Full-Rip/Silent Hill 3/savedata" \
         "$OUT/launcher/savedata" "$OUT/onlyexe" "$OUT/onlydata/data"
touch "$OUT/wrapper/Silent Hill 3 Full-Rip/Silent Hill 3/savedata/port-credits" "$OUT/launcher/savedata/port-credits"
"$ZIG" cc -target x86_64-windows-gnu -O1 tests/stub_game.c -o "$OUT/wrapper/Silent Hill 3 Full-Rip/Silent Hill 3/sh3.exe" || exit 1
printf 'stub' > "$OUT/onlyexe/sh3.exe"
cp build/wcheck/sh3.exe "$OUT/launcher/sh3-pc-launcher.exe" || exit 1
cp dist/SDL2.dll "$OUT/launcher/" || exit 1
WRAP=$(win "$OUT/wrapper")
ONLYEXE=$(win "$OUT/onlyexe")
ONLYDATA=$(win "$OUT/onlydata")

# The wrapper folder passed as --game: the install inside it is the game meant, and the launcher opens on it.
( cd "$OUT/launcher" && SH3_CONFIRM=no SH3_REGISTRY_READY=1 timeout -s KILL 14 ./sh3-pc-launcher.exe --game "$WRAP" > run.log 2>&1 )
log="$OUT/launcher/run.log"
grep -q "launcher: the game folder is .*wrapper.*Silent Hill 3 (inside" "$log" || bad "--game did not find the game inside the wrapper folder"
grep -q "^game=.*wrapper.*Silent Hill 3" "$OUT/launcher/sh3-pc.ini" 2>/dev/null || bad "--game did not save the game folder found in the wrapper"
grep -q "launcher: no menu sounds in sd.afs" "$log" || bad "the launcher did not open on the wrapper's game folder (last lines: $(tail -n 3 "$log" | tr '\n' ' '))"

# A folder with sh3.exe only: refused, the sentence says data/ is missing, nothing is saved.
rm -f "$OUT/launcher/sh3-pc.ini"
( cd "$OUT/launcher" && SH3_CONFIRM=no timeout -s KILL 14 ./sh3-pc-launcher.exe --game "$ONLYEXE" > onlyexe.log 2>&1 )
log="$OUT/launcher/onlyexe.log"
grep -q "It has sh3.exe, but no data/ folder." "$log" || bad "the refusal for a folder with sh3.exe only did not say data/ is missing"
grep -q "not a game folder: .*onlyexe (sh3.exe: found, data/: missing)" "$log" || bad "the log did not record what the refused folder holds"
[ -f "$OUT/launcher/sh3-pc.ini" ] && bad "a folder that is not the game was saved in sh3-pc.ini"

# A folder with data/ only: refused, the sentence says sh3.exe is missing.
( cd "$OUT/launcher" && SH3_CONFIRM=no timeout -s KILL 14 ./sh3-pc-launcher.exe --game "$ONLYDATA" > onlydata.log 2>&1 )
log="$OUT/launcher/onlydata.log"
grep -q "It has a data/ folder, but no sh3.exe." "$log" || bad "the refusal for a folder with data/ only did not say sh3.exe is missing"
grep -q "not a game folder: .*onlydata (sh3.exe: missing, data/: found)" "$log" || bad "the log did not record what the second refused folder holds"

if [ "$fail" = 0 ]; then echo "folder: the wrapper folder was accepted and the missing half was named"; fi
exit "$fail"
