#!/usr/bin/env bash
# The Discord Rich Presence mod through the launcher itself, with no game files:
#   bash tests/discord_rpc_e2e.sh    (bash tests/run.sh does this after building the launcher)
#
# Part 1: the mod's .zip (SH3RichPresence.asi, dinput8.dll, discord-rpc.dll inside a wrapper folder, as the Nexus
# download unpacks) is dropped on the launcher window. The launcher unpacks it into mods/discord-rpc/ with the
# wrapper stripped, and nothing is staged until the row is turned on.
# Part 2: scripted keys walk the real menu - Down to Options, Return, eight more Downs to the Discord Rich
# Presence row (Resolution, Window, Game threads, Widescreen, Filter, Camera, Camera mod, Graphics mod, Discord
# Rich Presence), Right to stage it, Escape to save sh3.ini and leave. What is checked is what the row promises:
# the mod's files are beside sh3.exe, discord-rpc.staged lists them, discord_rpc=1 is in sh3.ini, and the row's
# log line names what it found.
set -u
cd "$(dirname "$0")/.." || exit 1
ZIG=${ZIG:-build/.tools/zig-windows-x86_64-0.13.0/zig.exe}
OUT=build/tests/discord_rpc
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
game=$(cd "$OUT/game" && { pwd -W 2>/dev/null || pwd; } | sed 's#/#\\\\#g')
printf '# written by the launcher: the folder holding sh3.exe and data/\ngame=%s\n' "$game" > "$OUT/launcher/sh3-pc.ini"

# The mod's download as Nexus hands it out: one wrapper folder, plus the junk a Mac zip can leave.
py=python
command -v python >/dev/null 2>&1 || py=python3
"$py" - "$OUT" <<'PY' || exit 1
import os, sys, zipfile
out = sys.argv[1]
with zipfile.ZipFile(os.path.join(out, "SH3RichPresence-ASI-v1.0.0.zip"), "w", zipfile.ZIP_DEFLATED) as z:
    z.writestr("SH3RichPresence/SH3RichPresence.asi", "the rich presence asi")
    z.writestr("SH3RichPresence/dinput8.dll", "ultimate asi loader")
    z.writestr("SH3RichPresence/discord-rpc.dll", "the rpc dll")
    z.writestr("SH3RichPresence/readme.txt", "readme")
    z.writestr("__MACOSX/SH3RichPresence/._discord-rpc.dll", "junk")
PY
here=$(cd "$OUT" && { pwd -W 2>/dev/null || pwd; })

# One launcher run for the drop. The warning screen holds for four seconds and then waits for Enter, so a
# scripted Return at 9 s dismisses it; the drop then runs, and the run is killed because the menu has no Exit row
# (the same as the other menu tests).
( cd "$OUT/launcher" && SH3_LAUNCHER=1 SH3_CONFIRM=no SH3_REGISTRY_READY=1 SH3_KEYS="9:Return" SH3_DROP="$here/SH3RichPresence-ASI-v1.0.0.zip" \
    timeout -s KILL 14 ./sh3-pc-launcher.exe > drop.log 2>&1 )
grep -q "imported 4 file(s) into mods/discord-rpc/" "$OUT/launcher/drop.log" || bad "the mod's .zip was not unpacked into mods/discord-rpc/"
grep -q "The Discord Rich Presence mod is in mods/discord-rpc/ (4 files)" "$OUT/launcher/drop.log" || bad "the drop did not say where the mod went"
[ "$(cat "$OUT/game/mods/discord-rpc/SH3RichPresence.asi" 2>/dev/null)" = "the rich presence asi" ] || bad "SH3RichPresence.asi is not in mods/discord-rpc/"
[ -d "$OUT/game/mods/discord-rpc/SH3RichPresence" ] && bad "the wrapper folder was kept"
[ -d "$OUT/game/mods/discord-rpc/__MACOSX" ] && bad "the Mac junk was unpacked"
[ -f "$OUT/game/mods/discord-rpc/__MACOSX" ] && bad "the Mac junk was unpacked"
[ -f "$OUT/game/discord-rpc.staged" ] && bad "the drop staged the mod without the row being turned on"

# The real menu: Options, eight Downs to Discord Rich Presence, Right, then Escape to save.
KEYS="9:Return,12:Down,13:Return,14.5:Down,15:Down,15.5:Down,16:Down,16.5:Down,17:Down,17.5:Down,18:Down,19.5:Right,21.5:Escape"
( cd "$OUT/launcher" && SH3_LAUNCHER=1 SH3_CONFIRM=no SH3_REGISTRY_READY=1 SH3_KEYS="$KEYS" \
    timeout -s KILL 29 ./sh3-pc-launcher.exe > run.log 2>&1 )
log="$OUT/launcher/run.log"
grep -q "discord rpc: on, 4 file(s)" "$log" || bad "the Discord Rich Presence row did not stage the mod"
grep -q "launcher: Discord Rich Presence on: SH3RichPresence.asi + dinput8.dll" "$log" || bad "the row did not report the mod on"
[ -f "$OUT/game/discord-rpc.staged" ] || bad "no discord-rpc.staged in the game folder"
[ "$(cat "$OUT/game/SH3RichPresence.asi" 2>/dev/null)" = "the rich presence asi" ] || bad "SH3RichPresence.asi is not beside sh3.exe"
[ "$(cat "$OUT/game/dinput8.dll" 2>/dev/null)" = "ultimate asi loader" ] || bad "dinput8.dll is not beside sh3.exe"
[ "$(cat "$OUT/game/discord-rpc.dll" 2>/dev/null)" = "the rpc dll" ] || bad "discord-rpc.dll is not beside sh3.exe"
grep -q "discord_rpc=1" "$OUT/game/sh3.ini" || bad "the row was not saved to sh3.ini"
[ -f "$OUT/game/mods/discord-rpc/SH3RichPresence.asi" ] || bad "the player's own copy under mods/discord-rpc/ was consumed"

# The next start follows sh3.ini on its own, like the other mod rows: with discord_rpc=0 and the files still
# staged, the launcher turns the mod off, removes what it copied and leaves the player's copy in mods/.
printf 'discord_rpc=0\n' >> "$OUT/game/sh3.ini"
( cd "$OUT/launcher" && SH3_LAUNCHER=1 SH3_CONFIRM=no SH3_REGISTRY_READY=1 SH3_KEYS="9:Return" \
    timeout -s KILL 14 ./sh3-pc-launcher.exe > off.log 2>&1 )
grep -q "discord rpc: off," "$OUT/launcher/off.log" || bad "discord_rpc=0 in sh3.ini did not turn the mod off on the next start"
[ -f "$OUT/game/discord-rpc.staged" ] && bad "the manifest is still there after turning the row off"
[ -f "$OUT/game/SH3RichPresence.asi" ] && bad "the .asi was left behind after turning the row off"
[ -f "$OUT/game/mods/discord-rpc/SH3RichPresence.asi" ] || bad "turning off deleted the player's own copy"

if [ "$fail" = 0 ]; then echo "discord rpc: a dropped .zip went to mods/discord-rpc/, the menu row staged it, and discord_rpc=0 turned it back off"; fi
exit "$fail"
