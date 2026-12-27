#!/usr/bin/env bash
# Every check that needs no game files: the host-side tests (modes, ini, stop_key, mods, watchdog), then the
# launcher's Options rows and Play path against a stub sh3.exe.
#
#   bash tests/run.sh
#
# ZIG points at the cross compiler (default: the one build/wcheck.sh uses).
set -u
cd "$(dirname "$0")/.." || exit 1
ZIG=${ZIG:-build/.tools/zig-windows-x86_64-0.13.0/zig.exe}
OUT=build/tests
fail=0
mkdir -p "$OUT"

say() { printf '\n== %s\n' "$1"; }
bad() { printf 'FAILED: %s\n' "$1"; fail=1; }

say "the launcher (build/wcheck.sh)"
if bash build/wcheck.sh; then
    rm -f src/recomp/gen/stub.c
else
    bad "build/wcheck.sh"
fi

say "modes: the list the game is offered"
if "$ZIG" cc -target x86_64-windows-gnu -O1 -I src/runtime tests/modes_test.c -o "$OUT/modes_test.exe" &&
    (cd "$OUT" && ./modes_test.exe); then :; else bad "modes_test"; fi

say "pick: force_mode keeps the game's own startup mode out of resolution=, a pick from its display Options is taken"
if "$ZIG" cc -target x86_64-windows-gnu -O1 -I src/runtime -I third_party/xboxrecomp/templates/runtime tests/pick_test.c src/game/sh3.c -o "$OUT/pick_test.exe" &&
    (cd "$OUT" && ./pick_test.exe && ./pick_test.exe disp); then :; else bad "pick_test"; fi

say "ini: rt_ini_set and rt_ini_get on a real sh3.ini"
if "$ZIG" cc -target x86_64-windows-gnu -O1 tests/ini_test.c src/runtime/rt_ini.c -o "$OUT/ini_test.exe" &&
    (cd "$OUT" && ./ini_test.exe); then :; else bad "ini_test"; fi

say "stop_key: the combinations sh3.ini takes, their names and their X11 keysym names"
if "$ZIG" cc -target x86_64-windows-gnu -O1 -I src/runtime tests/stopkey_test.c src/runtime/stopkey.c -o "$OUT/stopkey_test.exe" &&
    (cd "$OUT" && ./stopkey_test.exe); then :; else bad "stopkey_test"; fi

say "camera mod: staging ZealotTormunds' over the shoulder mod beside sh3.exe, and putting it back"
if "$ZIG" cc -target x86_64-windows-gnu -O1 tests/cam_mod_test.c src/mods/cam_mod.c -o "$OUT/cam_mod_test.exe" &&
    (cd "$OUT" && ./cam_mod_test.exe); then :; else bad "cam_mod_test"; fi

say "graphics mod: staging Steam006's PC Fix and a texture pack, and putting the game's files back"
if "$ZIG" cc -target x86_64-windows-gnu -O1 -I third_party/miniz tests/gfx_mod_test.c src/mods/gfx_mod.c src/mods/cam_mod.c third_party/miniz/*.c -o "$OUT/gfx_mod_test.exe" &&
    (cd "$OUT" && ./gfx_mod_test.exe); then :; else bad "gfx_mod_test"; fi

say "pad: the stick dead zone and rescale the DirectInput bridge gives the game"
if "$ZIG" cc -target x86_64-windows-gnu -O1 tests/pad_test.c -o "$OUT/pad_test.exe" &&
    (cd "$OUT" && ./pad_test.exe); then :; else bad "pad_test"; fi

say "discord rpc mod: staging tenus69's SH3RichPresence beside sh3.exe, and putting the game's files back"
if "$ZIG" cc -target x86_64-windows-gnu -O1 -I third_party/miniz tests/rpc_mod_test.c src/mods/rpc_mod.c third_party/miniz/*.c -o "$OUT/rpc_mod_test.exe" &&
    (cd "$OUT" && ./rpc_mod_test.exe); then :; else bad "rpc_mod_test"; fi

say "watchdog: SH3_WATCH_KILL_MS, Ctrl+Alt+End, a game that ends by itself"
if "$ZIG" cc -target x86_64-windows-gnu -O1 tests/watchdog_test.c src/runtime/watchdog.c -o "$OUT/watchdog_test.exe" &&
    (cd "$OUT" && ./watchdog_test.exe); then :; else bad "watchdog_test"; fi

say "camera mod: the Options row through the real menu, against a fake game folder"
if bash tests/camera_mod_e2e.sh; then :; else bad "camera_mod_e2e"; fi

say "graphics mod: the Options row through the real menu, against a fake game folder"
if bash tests/graphics_mod_e2e.sh; then :; else bad "graphics_mod_e2e"; fi

say "graphics mod: a dropped .zip unpacked into the right folder, with its wrapper stripped"
if bash tests/gfx_import_e2e.sh; then :; else bad "gfx_import_e2e"; fi

say "discord rpc mod: the dropped .zip and the Options row through the real menu, against a fake game folder"
if bash tests/discord_rpc_e2e.sh; then :; else bad "discord_rpc_e2e"; fi

say "flatpak: the manifest, desktop entry, metainfo and release scripts agree without flatpak-builder"
if bash tests/flatpak_check.sh; then :; else bad "flatpak_check"; fi

say "android: optimized release build, OpenGL ES 3.0 renderer path and game folder handling"
if bash tests/android_check.sh; then :; else bad "android_check"; fi

say "modernized: the Options row starts the build in mods/sh3-modernized/"
if bash tests/modernized_e2e.sh; then :; else bad "modernized_e2e"; fi

say "folder: --game accepts the folder above the install, and a refusal names what is missing"
if bash tests/folder_e2e.sh; then :; else bad "folder_e2e"; fi

say "christmas: the greeting and the snow with SH3_XMAS=1, neither with SH3_XMAS=0"
if bash tests/xmas_e2e.sh; then :; else bad "xmas_e2e"; fi

say "play: the menu's Play row end to end, against a stub sh3.exe"
if bash tests/play_e2e.sh; then :; else bad "play_e2e"; fi

printf '\n'
if [ "$fail" = 0 ]; then echo "tests: all passed"; else echo "tests: FAILURES"; fi
exit "$fail"
