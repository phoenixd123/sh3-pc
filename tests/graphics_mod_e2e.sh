#!/usr/bin/env bash
# Options > Graphics mod end to end, through the launcher's own menu with no game files.
#
#   bash tests/graphics_mod_e2e.sh    (bash tests/run.sh does this after building the launcher)
#
# Scripted keys walk the real menu: Down to Options, Return to open it, seven more Downs to the Graphics mod row
# (Resolution, Window, Game threads, Widescreen, Filter, Camera, Camera mod, Graphics mod), Right to stage it,
# Escape to save sh3.ini and leave. The run is then killed, because the launcher's menu has no Exit row.
#
# What is checked is what the row promises: Steam006's PC Fix is beside sh3.exe, the pack's .arc replaced the
# game's own in data/ with the original kept as data/arc.arc.sh3-pc-backup, graphics-mod.staged lists them, and
# gfx_mod=1 is in sh3.ini for the next start.
set -u
cd "$(dirname "$0")/.." || exit 1
ZIG=${ZIG:-build/.tools/zig-windows-x86_64-0.13.0/zig.exe}
OUT=build/tests/graphics
fail=0
bad() { echo "FAILED: $1"; fail=1; }

[ -f build/wcheck/sh3.exe ] || { echo "build/wcheck/sh3.exe is missing: run bash build/wcheck.sh first"; exit 1; }
[ -f dist/SDL2.dll ] || { echo "dist/SDL2.dll is missing: the launcher opens its window with it"; exit 1; }

rm -rf "$OUT"
mkdir -p "$OUT/game/data" "$OUT/game/mods/pc-fix" "$OUT/game/mods/texture-pack/data" "$OUT/launcher/savedata"
# No first-launch credits screen in the middle of the script.
touch "$OUT/game/port-credits" "$OUT/launcher/savedata/port-credits"
# The game folder has to be a game folder for the launcher to make it current: the stub sh3.exe is what
# rt_game_dir then points at, and nothing in this test starts it.
"$ZIG" cc -target x86_64-windows-gnu -O1 tests/stub_game.c -o "$OUT/game/sh3.exe" || exit 1
cp build/wcheck/sh3.exe "$OUT/launcher/sh3-pc-launcher.exe" || exit 1
cp dist/SDL2.dll "$OUT/launcher/" || exit 1
# The launcher chdirs into the game folder at startup, so this is the sh3.ini its Options rows read and write.
printf 'resolution=1280x720\nfullscreen=0\nautoupdate=0\n' > "$OUT/game/sh3.ini"
printf "the game's own arc" > "$OUT/game/data/arc.arc"
printf 'the pc fix' > "$OUT/game/mods/pc-fix/d3d8.dll"
printf '[fix]' > "$OUT/game/mods/pc-fix/Silent_Hill_3_PC_Fix.ini"
printf "the texture pack's arc" > "$OUT/game/mods/texture-pack/data/arc.arc"
game=$(cd "$OUT/game" && { pwd -W 2>/dev/null || pwd; } | sed 's#/#\\#g')
printf '# written by the launcher: the folder holding sh3.exe and data/\ngame=%s\n' "$game" > "$OUT/launcher/sh3-pc.ini"

KEYS="9:Return,12:Down,13:Return,14.5:Down,15:Down,15.5:Down,16:Down,16.5:Down,17:Down,17.5:Down,19:Right,21:Escape"
( cd "$OUT/launcher" && SH3_LAUNCHER=1 SH3_CONFIRM=no SH3_REGISTRY_READY=1 SH3_KEYS="$KEYS" \
    timeout -s KILL 28 ./sh3-pc-launcher.exe > run.log 2>&1 )
log="$OUT/launcher/run.log"

grep -q "graphics mod: on, 3 file(s)" "$log" || bad "the Graphics mod row did not stage the fix and the pack"
grep -q "launcher: Graphics mod on" "$log" || bad "the row did not report the mod on"
[ -f "$OUT/game/graphics-mod.staged" ] || bad "no graphics-mod.staged in the game folder"
[ "$(cat "$OUT/game/d3d8.dll" 2>/dev/null)" = "the pc fix" ] || bad "the fix's d3d8.dll is not beside sh3.exe"
[ "$(cat "$OUT/game/Silent_Hill_3_PC_Fix.ini" 2>/dev/null)" = "[fix]" ] || bad "the fix's ini is not beside sh3.exe"
[ "$(cat "$OUT/game/data/arc.arc" 2>/dev/null)" = "the texture pack's arc" ] || bad "the pack's arc is not in data/"
[ "$(cat "$OUT/game/data/arc.arc.sh3-pc-backup" 2>/dev/null)" = "the game's own arc" ] || bad "the game's own arc was not kept"
grep -q "gfx_mod=1" "$OUT/game/sh3.ini" || bad "the row was not saved to sh3.ini"
[ -f "$OUT/game/mods/pc-fix/d3d8.dll" ] || bad "the player's own copy under mods/pc-fix/ was consumed"
[ -f "$OUT/game/mods/texture-pack/data/arc.arc" ] || bad "the player's own copy under mods/texture-pack/ was consumed"

if [ "$fail" = 0 ]; then echo "graphics mod: the menu row staged the PC Fix and the texture pack and saved gfx_mod=1"; fi
exit "$fail"
