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
# a fourth, from a deleted one, that the kept copy is dropped and the file is not put back. Three more runs cover
# the Windows checks: under RecompLauncher (RECOMPLAUNCHER=1, RECOMPLAUNCHER_DATA, --game <folder>) the registry
# question is asked, the log is {data}/logs/sh3-pc.log, and the 2003 game's real savedata/disp.ini format is read:
# a fullscreen size the display does not list (SH3_DISPLAY_MODES stands in for the display) is changed to the
# desktop's mode; a listed fullscreen size and a window-mode size are left alone; and a changed size with the same
# length as the old one (3840x2160 to 1920x1080) is still the changed one in disp.ini after a kill.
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
# The launcher's own log: outside RecompLauncher it is sh3-pc.log beside the executable (its settings folder).
[ -f "$OUT/launcher/sh3-pc.log" ] || bad "the launcher wrote no sh3-pc.log beside its executable"
grep -q "launcher: started the copy's own" "$OUT/launcher/sh3-pc.log" || bad "sh3-pc.log beside the executable does not say Play started sh3.exe"
grep -q "launcher: the copy's own sh3.exe did not end by itself: the watchdog ended it after" "$OUT/launcher/sh3-pc.log" ||
    bad "sh3-pc.log beside the executable does not say how the game ended"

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

# Fifth run: the way RecompLauncher starts the launcher (RECOMPLAUNCHER=1, RECOMPLAUNCHER_DATA, --game <folder>), and
# the 2003 game's real savedata/disp.ini layout. The display lists 1920x1080, 1280x720 and 1024x768 (SH3_DISPLAY_MODES;
# the first is the desktop's own mode) and the file asks for fullscreen 1366x768, which is not on the list: a mode
# the game cannot set, the hang players see as a small black window. The launcher must ask the registry question
# under RecompLauncher too (the copy's own sh3.exe will not start without the entry), put its log where RecompLauncher
# shows it with a crash report ({data}/logs/sh3-pc.log), change the size to the desktop's mode, and start the game
# with the changed file. SH3_REGISTRY_STUB answers for regedit, which would show the permission prompt.
rm -rf "$OUT/data"
mkdir -p "$OUT/data"
printf 'resolution=1280x720\nfullscreen=0\nmute=1\n' > "$OUT/data/sh3.ini"
touch "$OUT/data/port-credits"   # no first-launch credits screen in the middle of a scripted run
data=$(cd "$OUT/data" && { pwd -W 2>/dev/null || pwd; } | sed 's#/#\\#g')   # RECOMPLAUNCHER_DATA is an absolute path, as RecompLauncher passes it (the launcher changes to the game folder)
rm -f "$OUT/game/stub-saw-disp.txt" "$OUT/game/stub-survived.txt"
printf 'format=D3DFMT_A8R8G8B8\r\ngamma_b=1\r\ngamma_g=1\r\ngamma_r=1\r\nlensflare_ztest=0\r\nmode=fullscreen\r\nresolution=1024x1024\r\nshadow=0\r\nsize=1366x768\r\n' > "$OUT/game/savedata/disp.ini"
( cd "$OUT/launcher" && SH3_LAUNCHER=1 RECOMPLAUNCHER=1 RECOMPLAUNCHER_DATA="$data" SH3_CONFIRM=yes SH3_WATCH_KILL_MS=2000 \
    SH3_REGISTRY_STUB=1 SH3_DISPLAY_MODES="1920x1080 1280x720 1024x768" SH3_KEYS="9:Return,12:Return" \
    timeout -s KILL 40 ./sh3-pc-launcher.exe --game "$game" > run5.log 2>&1 )
code=$?
log5="$OUT/launcher/run5.log"
plog="$OUT/data/logs/sh3-pc.log"
[ "$code" = 0 ] || bad "the RecompLauncher run exited $code; expected 0 once the game it started had been ended"
[ -f "$plog" ] || bad "the launcher wrote no log at {data}/logs/sh3-pc.log (RecompLauncher reads the newest .log there)"
grep -q "launcher: started the copy's own" "$plog" 2>/dev/null || bad "the launcher log does not say Play started sh3.exe"
grep -q "launcher: the copy's own sh3.exe did not end by itself: the watchdog ended it after" "$plog" 2>/dev/null ||
    bad "the launcher log does not say how the game ended"
grep -q "launcher: Windows has no Silent Hill 3 registry entry for this folder" "$log5" ||
    bad "the registry question was not asked under RecompLauncher"
[ "$(grep -c '^confirm:' "$log5")" = 1 ] || bad "under RecompLauncher only the registry question is asked (saw $(grep -c '^confirm:' "$log5") confirm boxes)"
grep -q '^confirm: Windows has no Silent Hill 3 entry' "$log5" || bad "the one confirm under RecompLauncher is not the registry question"
grep -q "launcher: SH3_REGISTRY_STUB" "$log5" || bad "the registry entry was to be written but the stub did not answer for regedit"
grep -q "launcher: savedata/disp.ini asks for fullscreen 1366x768, which this PC does not offer: changed it to 1920x1080 (the desktop's mode)" "$log5" ||
    bad "the unsupported fullscreen size was not changed to the desktop's mode"
grep -q "size=1920x1080" "$OUT/game/savedata/disp.ini" || bad "disp.ini does not hold the changed fullscreen size after the run"
[ "$(cat "$OUT/game/stub-saw-disp.txt" 2>/dev/null)" = "$(wc -c < "$OUT/game/savedata/disp.ini" | tr -d ' ')" ] ||
    bad "the stub game did not start with the changed disp.ini (saw $(cat "$OUT/game/stub-saw-disp.txt" 2>/dev/null) bytes)"
grep -q "resolution=1024x1024" "$OUT/game/savedata/disp.ini" || bad "the rest of disp.ini was not left as the game wrote it"

# Sixth run: a fullscreen size the display lists is left alone: the log names the mode, the game gets the file as
# the player's game wrote it.
mode_save="$OUT/launcher/disp.full.orig"
rm -f "$OUT/game/stub-saw-disp.txt" "$OUT/game/stub-survived.txt"
printf 'mode=fullscreen\nsize=1280x720\nresolution=1024x1024\n' > "$mode_save"
cp "$mode_save" "$OUT/game/savedata/disp.ini"
( cd "$OUT/launcher" && SH3_LAUNCHER=1 SH3_CONFIRM=yes SH3_REGISTRY_READY=1 SH3_WATCH_KILL_MS=2000 \
    SH3_DISPLAY_MODES="1920x1080 1280x720 1024x768" SH3_KEYS="9:Return,12:Return" timeout -s KILL 40 ./sh3-pc-launcher.exe > run6.log 2>&1 )
code=$?
log6="$OUT/launcher/run6.log"
[ "$code" = 0 ] || bad "the sixth run exited $code; expected 0 once the game it started had been ended"
grep -q "launcher: savedata/disp.ini: fullscreen 1280x720" "$log6" || bad "the listed fullscreen size was not named in the log"
grep -q "changed it to" "$log6" && bad "a fullscreen size the display lists was changed"
cmp -s "$mode_save" "$OUT/game/savedata/disp.ini" || bad "a fullscreen size the display lists was not left as it was"
[ "$(cat "$OUT/game/stub-saw-disp.txt" 2>/dev/null)" = "$(wc -c < "$mode_save" | tr -d ' ')" ] ||
    bad "the stub game did not start with the listed fullscreen size (saw $(cat "$OUT/game/stub-saw-disp.txt" 2>/dev/null) bytes)"

# Seventh run: window mode is not a mode switch: an unlisted size in a window is left alone.
rm -f "$OUT/game/stub-saw-disp.txt" "$OUT/game/stub-survived.txt"
printf 'mode=window\nsize=2560x1600\nresolution=1024x1024\n' > "$mode_save"
cp "$mode_save" "$OUT/game/savedata/disp.ini"
( cd "$OUT/launcher" && SH3_LAUNCHER=1 SH3_CONFIRM=yes SH3_REGISTRY_READY=1 SH3_WATCH_KILL_MS=2000 \
    SH3_DISPLAY_MODES="1920x1080 1280x720 1024x768" SH3_KEYS="9:Return,12:Return" timeout -s KILL 40 ./sh3-pc-launcher.exe > run7.log 2>&1 )
code=$?
log7="$OUT/launcher/run7.log"
[ "$code" = 0 ] || bad "the seventh run exited $code; expected 0 once the game it started had been ended"
grep -q "launcher: savedata/disp.ini:" "$log7" && bad "a window-mode disp.ini was treated as a fullscreen mode"
grep -q "changed it to" "$log7" && bad "a window-mode disp.ini was changed"
cmp -s "$mode_save" "$OUT/game/savedata/disp.ini" || bad "a window-mode disp.ini was not left as it was"
[ "$(cat "$OUT/game/stub-saw-disp.txt" 2>/dev/null)" = "$(wc -c < "$mode_save" | tr -d ' ')" ] ||
    bad "the stub game did not start with the window-mode disp.ini (saw $(cat "$OUT/game/stub-saw-disp.txt" 2>/dev/null) bytes)"

# Eighth run: the fullscreen size changed has the same length as the one that was there (3840x2160 -> 1920x1080).
# Windows can give a rewritten file the same second as the copy disp_keep() made before Play, so a kept copy that is
# not replaced would put the size the display cannot use back after a kill. disp.ini must end with the changed size.
rm -f "$OUT/game/stub-saw-disp.txt" "$OUT/game/stub-survived.txt"
printf 'mode=fullscreen\nsize=3840x2160\nresolution=1024x1024\n' > "$mode_save"
cp "$mode_save" "$OUT/game/savedata/disp.ini"
( cd "$OUT/launcher" && SH3_LAUNCHER=1 SH3_CONFIRM=yes SH3_REGISTRY_READY=1 SH3_WATCH_KILL_MS=2000 \
    SH3_DISPLAY_MODES="1920x1080 1280x720 1024x768" SH3_KEYS="9:Return,12:Return" timeout -s KILL 40 ./sh3-pc-launcher.exe > run8.log 2>&1 )
code=$?
log8="$OUT/launcher/run8.log"
[ "$code" = 0 ] || bad "the eighth run exited $code; expected 0 once the game it started had been ended"
grep -q "launcher: savedata/disp.ini asks for fullscreen 3840x2160, which this PC does not offer: changed it to 1920x1080 (the desktop's mode)" "$log8" ||
    bad "a fullscreen size of the same length as the desktop's was not changed"
grep -q "size=1920x1080" "$OUT/game/savedata/disp.ini" || bad "the kept disp.ini put the unsupported size back after the kill (same-length change)"
grep -q "3840x2160" "$OUT/game/savedata/disp.ini" && bad "disp.ini still holds the unsupported 3840x2160 after the run"
[ "$(cat "$OUT/game/stub-saw-disp.txt" 2>/dev/null)" = "$(wc -c < "$OUT/game/savedata/disp.ini" | tr -d ' ')" ] ||
    bad "the stub game did not start with the changed same-length disp.ini (saw $(cat "$OUT/game/stub-saw-disp.txt" 2>/dev/null) bytes)"

if [ "$fail" = 0 ]; then
    echo "play: all checks passed (menu -> camera mod staged -> sh3.exe -> kill -> disp.ini kept and restored -> empty disp.ini removed -> deleted disp.ini stays deleted -> RecompLauncher: registry question, log in {data}/logs, disp.ini fullscreen size checked -> same-length change kept -> exit 0)"
fi
exit "$fail"
