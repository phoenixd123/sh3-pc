#!/usr/bin/env bash
# Dropping the two graphics downloads on the launcher window, through the launcher itself.
#
#   bash tests/gfx_import_e2e.sh    (bash tests/run.sh does this after building the launcher)
#
# A .zip with the PC Fix's d3d8.dll and .ini inside a wrapper folder (PC_Fix_2.9/) goes into mods/pc-fix/ with that
# folder stripped, and a pack wrapped the same way (SH3 HD/data/*.arc) goes into mods/texture-pack/data/. A .7z is
# refused in one sentence and changes nothing. The real menu then stages both, and the row's line says what it
# found - including the .arc file the game has no copy of.
set -u
cd "$(dirname "$0")/.." || exit 1
ZIG=${ZIG:-build/.tools/zig-windows-x86_64-0.13.0/zig.exe}
OUT=build/tests/gfx_import
fail=0
bad() { echo "FAILED: $1"; fail=1; }

[ -f build/wcheck/sh3.exe ] || { echo "build/wcheck/sh3.exe is missing: run bash build/wcheck.sh first"; exit 1; }
[ -f dist/SDL2.dll ] || { echo "dist/SDL2.dll is missing: the launcher opens its window with it"; exit 1; }

rm -rf "$OUT"
mkdir -p "$OUT/game/data" "$OUT/launcher/savedata"
touch "$OUT/game/port-credits" "$OUT/launcher/savedata/port-credits"
"$ZIG" cc -target x86_64-windows-gnu -O1 tests/stub_game.c -o "$OUT/game/sh3.exe" || exit 1
cp build/wcheck/sh3.exe "$OUT/launcher/sh3-pc-launcher.exe" || exit 1
cp dist/SDL2.dll "$OUT/launcher/" || exit 1
printf 'resolution=1280x720\nfullscreen=0\nautoupdate=0\n' > "$OUT/game/sh3.ini"
printf "the game's own arc" > "$OUT/game/data/arc.arc"
game=$(cd "$OUT/game" && { pwd -W 2>/dev/null || pwd; } | sed 's#/#\\\\#g')
printf '# written by the launcher: the folder holding sh3.exe and data/\ngame=%s\n' "$game" > "$OUT/launcher/sh3-pc.ini"

# The two downloads as they come: one wrapper folder around everything, and the junk a Mac zip leaves.
py=python
command -v python >/dev/null 2>&1 || py=python3
"$py" - "$OUT" <<'PY' || exit 1
import os, sys, zipfile
out = sys.argv[1]
def mk(path, entries):
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as z:
        for n, d in entries.items():
            z.writestr(n, d)
mk(os.path.join(out, "pc-fix.zip"), {
    "PC_Fix_2.9/d3d8.dll": "the pc fix",
    "PC_Fix_2.9/Silent_Hill_3_PC_Fix.ini": "[fix]",
    "PC_Fix_2.9/readme.txt": "readme",
    "__MACOSX/PC_Fix_2.9/._d3d8.dll": "junk",
})
mk(os.path.join(out, "textures.zip"), {
    "SH3 HD/data/arc.arc": "the texture pack's arc",
    "SH3 HD/data/arc2.arc": "an arc the game has no copy of",
})
PY
: > "$OUT/not-a-zip.7z"
here=$(cd "$OUT" && { pwd -W 2>/dev/null || pwd; })

# One launcher run per drop. The warning screen holds for four seconds and then waits for Enter, so a scripted
# Return at 9 s dismisses it; the drop then runs, and the run is killed because the menu has no Exit row (the same
# as the other menu tests).
run_drop() {  # $1 = archive, $2 = log
    ( cd "$OUT/launcher" && SH3_LAUNCHER=1 SH3_CONFIRM=no SH3_REGISTRY_READY=1 SH3_KEYS="9:Return" SH3_DROP="$1" \
        timeout -s KILL 14 ./sh3-pc-launcher.exe > "$2" 2>&1 )
}

run_drop "$here/pc-fix.zip" pc.log
grep -q "imported 3 file(s) into mods/pc-fix/" "$OUT/launcher/pc.log" || bad "the PC Fix .zip was not unpacked into mods/pc-fix/"
grep -q "The PC Fix is in mods/pc-fix/ (3 files)" "$OUT/launcher/pc.log" || bad "the drop did not say where the PC Fix went"
[ "$(cat "$OUT/game/mods/pc-fix/d3d8.dll" 2>/dev/null)" = "the pc fix" ] || bad "the fix's d3d8.dll is not in mods/pc-fix/"
[ "$(cat "$OUT/game/mods/pc-fix/Silent_Hill_3_PC_Fix.ini" 2>/dev/null)" = "[fix]" ] || bad "the fix's ini is not in mods/pc-fix/"
[ -d "$OUT/game/mods/pc-fix/PC_Fix_2.9" ] && bad "the wrapper folder was kept"
[ -d "$OUT/game/mods/pc-fix/__MACOSX" ] && bad "the Mac junk was unpacked"
[ -f "$OUT/game/graphics-mod.staged" ] && bad "the drop staged the fix without the row being turned on"

run_drop "$here/textures.zip" textures.log
grep -q "imported 2 file(s) into mods/texture-pack/" "$OUT/launcher/textures.log" || bad "the texture pack .zip was not unpacked"
[ "$(cat "$OUT/game/mods/texture-pack/data/arc.arc" 2>/dev/null)" = "the texture pack's arc" ] || bad "the pack's data/ tree was not kept"
[ -d "$OUT/game/mods/texture-pack/SH3 HD" ] && bad "the wrapper folder was kept around the pack"

run_drop "$here/not-a-zip.7z" seven.log
grep -q "A .7z or .rar cannot be opened here" "$OUT/launcher/seven.log" || bad "a .7z was not refused in one sentence"
grep -q "7-Zip" "$OUT/launcher/seven.log" || bad "the .7z refusal does not say what to do"
[ -f "$OUT/game/mods/pc-fix/d3d8.dll" ] || bad "the .7z changed mods/pc-fix/"

# The real menu: Options, down to Graphics mod, Right, then Escape to save. The row's own line is what it found.
KEYS="9:Return,12:Down,13:Return,14.5:Down,15:Down,15.5:Down,16:Down,16.5:Down,17:Down,17.5:Down,19:Right,21:Escape"
( cd "$OUT/launcher" && SH3_LAUNCHER=1 SH3_CONFIRM=no SH3_REGISTRY_READY=1 SH3_KEYS="$KEYS" \
    timeout -s KILL 28 ./sh3-pc-launcher.exe > run.log 2>&1 )
grep -q "graphics mod: on, 5 file(s)" "$OUT/launcher/run.log" || bad "the row did not stage the imported fix and pack"
grep -q "launcher: Graphics mod on: PC Fix + 2 textures (1 not in data/)" "$OUT/launcher/run.log" \
    || bad "the row's line does not report the .arc the game has no copy of"
[ "$(cat "$OUT/game/d3d8.dll" 2>/dev/null)" = "the pc fix" ] || bad "the fix is not beside sh3.exe"
[ "$(cat "$OUT/game/data/arc.arc" 2>/dev/null)" = "the texture pack's arc" ] || bad "the pack's arc is not in data/"
[ "$(cat "$OUT/game/data/arc2.arc" 2>/dev/null)" = "an arc the game has no copy of" ] || bad "the second arc is not in data/"
[ "$(cat "$OUT/game/data/arc.arc.sh3-pc-backup" 2>/dev/null)" = "the game's own arc" ] || bad "the game's own arc was not kept"

if [ "$fail" = 0 ]; then echo "graphics mod: a dropped .zip went to the right folder with its wrapper stripped, a .7z was refused, and the row staged the result"; fi
exit "$fail"
