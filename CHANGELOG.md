# Changelog

## 1.20.0 - Better controller sticks, Discord Rich Presence, and Flatpak packaging

Better controller sticks, a Discord Rich Presence setting that stages tenus69's mod, a Flatpak build of the
Linux launcher, and an optimized Android APK whose renderer runs on OpenGL ES 3.0.

- **Android: OpenGL ES 3.0 renderer and optimized release APK.** The D3D8 renderer is ported from desktop OpenGL
  4.3 core to OpenGL ES 3.0 (`src/d3d8`): the D3D8 shader cache, the CRT/VHS filters and a new ES screen blit
  (`src/d3d8/present.c`) are generated as GLSL ES 3.00; the ES vertex shaders flip y and map D3D's `[0,w]` depth
  into ES's clip space, clamp RHW depth where desktop GL used `GL_DEPTH_CLAMP`, and FFP lighting declares and
  uploads only the enabled lights in slot order (the ES uniform-vector minimum is 256); base vertex moves
  attribute offsets; and what ES 3.0
  does not guarantee has CPU fallbacks or extension checks (`glGetString(GL_EXTENSIONS)` at device creation): the
  four 16-bit packed texture formats, S3TC/DXT (decoder in `d3d8_res.c`), BGRA uploads, border and mirror clamp,
  anisotropy, and RGBA readback converted back to the guest formats. The launcher now opens the same GLES 3.0
  context as the game (`gl_context_open`) and shows its canvas through the ES blit instead of SDL's renderer.
  `LAUNCHER_ONLY` is no longer forced on for Android: with `src/recomp/gen` filled the APK carries the full game
  and looks for it in `Android/data/org.phoenixd123.sh3pc/files/game` (Options > Game folder shows the folder and
  rescans it; without a folder the launcher opens and the menu says where the game goes); on Android `sh3.ini`
  stays in `.../files/recompdata` (its full path in `rt_ini_path`), so options picked before the game folder are
  kept; an empty gen still makes the launcher-only APK. Release builds are optimized: `-O3`, ThinLTO and `--gc-sections` (CMake), R8 with
  `android/app/proguard-rules.pro` (Gradle release), and `tools/build-android.sh --release` runs `zipalign -p 4`
  and `apksigner sign` with the Android debug keystore. The manifest now requires OpenGL ES 3.0. `tests/android_check.sh`
  checks the build knobs and the ES renderer path statically. **Not verified on a device**: the APK, the ES
  renderer and the game folder were not run on a phone or emulator, and the release APK is still the launcher only
  because this repository has no recompiled game code (the full-build library was link-checked with a stub gen).
  **A left swipe on the Resolution row no longer wraps 720p to 4:3 640x480**: 640x480 is the row's last value and
  the default 720p its first, so one left swipe (Options: "Swipe left/right: change") went straight to the
  original 4:3 look, where widescreen, the 16:9 layout and the camera changes have nothing to widen. Left and Right
  now stop at the ends of a row; a tap / Enter still moves on and wraps.
- **The game's own 640x480 mode at startup no longer rewrites `resolution=`.** The 2003 game's own mode (its
  default, or the `size=` in a copied `savedata/disp.ini`) comes back through a device reset after the first
  frames; `force_mode` (`src/game/sh3.c`) took it as a pick and saved 640x480, which left the game in the original
  4:3 look with none of the port's options applied. Only a pick in the game's display Options changes
  `resolution=` now: the mode the game created the device with and the `size=` of `savedata/disp.ini` (read in
  `rt_game_setup` before the game empties the file) are not saved while no pick was taken in the run
  (`sh3_mode_picked`, `src/runtime/display_modes.h`; `tests/modes_test.c`, `tests/pick_test.c`). A first pick of
  exactly that mode is taken for the game's own mode too: pick another mode first, or use the launcher's
  Resolution row. The log says `game setup: savedata/disp.ini names WxH, the game's own mode` and `force_mode:
  the game's own mode WxH at frame N is not saved: the port's WxH is used`. The log now shows what the game got,
  so a
  report of the game running at 640x480 can be traced: `game setup: sh3.ini <path>: resolution=... widescreen=...
  filter=... camera=...` (`rt_game_setup`), `force_mode: the game asked for ... the port's ... is used` /
  `picked ...` (`src/game/sh3.c`), `Reset WxH`, `launcher: Play: starting the recompiled game from <folder>` and
  every `sh3.ini` row Options saves. README and `docs/BUILD-ANDROID.md` say what the lines mean.
- **Controller: radial stick dead zone and rescale (in the port's own game and in the launcher's menus).** SDL
  reports a stick axis as -32768..32767, and a real pad's stick neither rests at exactly 0 (drift of a few
  hundred counts walks Heather on her own) nor reaches the edge of the range on most pads. The DirectInput bridge
  (`src/win32/dinput.c`) now passes the left and right sticks through `src/runtime/pad_math.h`: a radial dead
  zone of 8000 counts (about a quarter of the travel, the Xbox XInput default) and the remaining travel stretched
  back out to the full range the game asked for. The dead zone is a circle, so a diagonal push is dead at the
  same distance as a straight one and has the same length (a square dead zone lets diagonal motion go sqrt(2)
  times as fast, and a per-axis one leaves a square hole). The launcher's menu stick uses the same shaping with a
  half-travel threshold. LT and RT count as pressed past about a third of the pull (12000 of 32767, was 16000),
  so the triggers answer sooner. Everything the bridge already had stays: hot-plug while playing, the D-pad, all
  12 buttons, rumble through `SDL_GameControllerRumble`, the pad's DirectInput objects and force feedback
  effects. The Windows launcher-only release starts the copy's own 2003 `sh3.exe`, which reads the pad through
  Windows' DirectInput itself, so the bridge's shaping applies to a game built from your own copy (and to the
  launcher's menus on every platform). `tests/pad_test.c` checks the shaping without a pad. **The shaping was not
  tried on a physical pad here**: it is checked by the unit test and the Windows launcher build only.
- **Options > Discord Rich Presence (`discord_rpc=` in `sh3.ini`): tenus69's Silent Hill 3 Discord Rich
  Presence, staged beside `sh3.exe`.** The mod is an ASI plugin for the retail 32-bit `sh3.exe` (Nexus mod 85,
  ASI edition: `SH3RichPresence.asi`, Ultimate ASI Loader's `dinput8.dll`, `discord-rpc.dll`); it is not in this
  repository and nothing downloads or bundles it. The player drops the mod's `.zip` on the launcher window and the
  launcher unpacks it into `mods/discord-rpc/` (a wrapper folder stripped, Mac junk skipped, a newer drop replaces
  the old files); unpacking it there by hand works too. The new row shows what the folder holds
  (`SH3RichPresence.asi + dinput8.dll`, `SH3RichPresence.asi only`, `dinput8.dll only`, `no SH3RichPresence.asi`,
  `nothing in mods/`) and **On** copies the files beside `sh3.exe`, keeping anything they replace as
  `<name>.sh3-pc-backup` (a `dinput8.dll` from another ASI mod, for one) and listing what it copied in
  `discord-rpc.staged`. **Off** deletes what was copied and puts those backups back. A folder without
  `SH3RichPresence.asi` is refused with a sentence naming the file. `recomplauncher.json` has the setting too.
  It works with **Play on Windows only**: the mod runs inside the 2003 `sh3.exe` that Play starts; the port's own
  recompiled game is 64-bit and never loads it. **Not tested with Discord or the real game**: no copy of the mod,
  the game or Discord is here; the staging, the drop, the row and the setting are checked on a fake game folder
  by `tests/rpc_mod_test.c` and `tests/discord_rpc_e2e.sh`.
- **Flatpak bundle for the Linux launcher, attached to the 1.20.0 release.** `flatpak/org.phoenixd123.sh3pc.yml`
  builds SDL2 2.30.9 from its release tarball and the launcher-only Linux port on
  `org.freedesktop.Platform//23.08`, with a desktop entry, an AppStream metainfo file, the icon and
  `recomplauncher.json`; `tools/make-flatpak.sh` builds `dist/sh3-pc-1.20.0-Linux-x64.flatpak` with
  `flatpak-builder`. On CI's Ubuntu runner `tools/make-appimage.sh` installs `flatpak` and `flatpak-builder`,
  runs the script after packing the AppImage and puts the bundle into the tarball, so the
  `sh3-pc-1.20.0-Linux-x64-flatpak.tar.gz` artifact carries it to the release as
  `sh3-pc-1.20.0-Linux-x64.flatpak`. `flatpak/flatpak.yml` is a separate workflow for the same build; it sits
  beside the manifest because the token used for this release could not add files under `.github/workflows/`
  (no `workflow` scope): copy it to `.github/workflows/flatpak.yml` to turn it on. On Linux, `SH3_HOME` is now
  honored and inside a Flatpak (`FLATPAK_ID` set) the launcher keeps `sh3-pc.ini`, `sh3.ini` and `sh3-pc.log` in
  `$XDG_DATA_HOME/sh3-pc` (usually `~/.local/share/sh3-pc`), because `/app/bin` is read only in the sandbox; Play
  inside the Flatpak says that Wine and Proton are on the host and not in the sandbox, so Play through Wine on
  Linux needs the AppImage or the tarball. `tests/flatpak_check.sh` checks the manifest, the desktop entry, the
  metainfo, the AppImage job's Flatpak hook and the versions without flatpak-builder. **The bundle was built on
  CI's runner and was not installed or run here** (there is no Linux machine, flatpak or WSL in front of this
  project): its sandbox, settings folder and Play message were not tried.
- **Tests and docs**: `tests/pad_test.c`, `tests/rpc_mod_test.c`, `tests/discord_rpc_e2e.sh` and
  `tests/flatpak_check.sh` are new in `tests/run.sh`; `tests/modernized_e2e.sh` adds one Down for the new row
  above its own. README (controller, Discord Rich Presence, Flatpak, Settings, RecompLauncher, Features),
  `dist/README.txt`, MODDING.md and CREDITS.md describe them. Release files are now `sh3-pc-1.20.0-*`.

## 1.19.5 - Merry Christmas: snow and a MERRY CHRISTMAS greeting in the launcher

It is Christmas Day, and the launcher has a small present for December 24 and 25. Nothing in the game or in
`sh3.ini` changes, and on every other day the launcher is the same as before.

- **Christmas mode**: on Christmas Eve and Christmas Day the launcher has snow falling over the warning screen,
  the menu and the credits roll (150 flakes, from small slow ones far off to big fast ones near, each drifting on
  its own lane as it falls), a
  **MERRY CHRISTMAS** line over the logo on the menu (MERRY in green, CHRISTMAS in red, a gold star either side),
  and a greeting at the end of the credits roll ("MERRY CHRISTMAS / and a Happy New Year"). The date comes from
  the PC's own clock: `SH3_XMAS=0` (also `off`, `no`, `false`) turns the mode off on those days, and `SH3_XMAS=1`
  (also `on`, `yes`, `true`) turns it on any day; any other value follows the date. When it is on the log says
  `launcher: Christmas mode: ...`.
- **`SH3_SHOT` frames are whole**: the launcher's `menu.ppm` debug frame is written beside its name and moved over
  it, so a run killed in the middle of a dump leaves the last whole frame, not half of one.
- **Android launcher APK (launcher only)**: `tools/build-android.sh` and the scaffold in `android/` build the
  launcher as `libmain.so` on SDL2 2.30.9's `android-project`, for arm64-v8a (package
  `org.phoenixd123.sh3pc`). On Android the launcher presents its canvas through SDL's renderer (a streaming
  texture, no GL context of its own), takes touch (swipe up/down moves the selection, swipe left/right changes
  an option, a tap picks) and the Android back button, and keeps its files in
  `Android/data/org.phoenixd123.sh3pc/files/recompdata`, which is also its working folder. `src/d3d8/gl.h`
  has an OpenGL ES 3.0 branch with stand-ins for the desktop-only calls the renderer's code names; the
  renderer itself (OpenGL 4.3 core, GLSL 4.30) is not ported, and Recomp Achievements is left out on Android.
  The 1.19.5 release adds `sh3-pc-1.19.5-Android-arm64-v8a.apk`, built with `bash tools/build-android.sh
  --release` and signed with the Android debug key. It is the launcher only: on Android Play says so on the
  menu, because the build has no recompiled game code and Android cannot run the copy's own `sh3.exe` (no
  Wine). See [docs/BUILD-ANDROID.md](docs/BUILD-ANDROID.md). It was not installed or run on a device or
  emulator.
- **Tests and docs**: `tests/xmas_e2e.sh` (run by `tests/run.sh`) starts the real launcher with `SH3_XMAS=1` and
  `SH3_XMAS=0` and checks the log line, the green, red and gold greeting centred over the logo, the snow in the
  empty left margin, that `SH3_XMAS=0` draws none of it, and the `on` and `false` spellings in the log. README
  (with the Christmas menu screenshot in
  `docs/launcher-christmas.png`), `dist/README.txt` and the Debugging aids table describe the mode. The Windows
  launcher was built and its screens were inspected as PPM frames here; the game was not run with the mode on,
  and the Linux and macOS builds come from CI. Release files are now `sh3-pc-1.19.5-*`.

## 1.19.4 - CachyOS: native CPU build, Proton-CachyOS found, Wine run defaults

CachyOS players run the launcher-only release on CachyOS, and Play starts the copy's own `sh3.exe` through Wine
(GitHub issue #6). After 1.19.3 the game runs; the report then said walking has "a small slowdown, but then it'll
speed up". This release builds the port for the CPU on CachyOS and gives the Wine and Proton run its performance
settings.

- **Native CPU build on CachyOS (`SH3_NATIVE` in CMake; on by default when `tools/build-linux.sh` runs on
  CachyOS).** `tools/build-linux.sh` reads `/etc/os-release` and builds the port with
  `-O3 -march=native -mtune=native`: the recompiled game code runs on the CPU, and this lets the compiler use this
  PC's own instruction set (AVX2 and newer). `--native` asks for the same build on another distribution; `NATIVE=0`
  or `--portable` makes the portable build as before. The binary runs on the PC it was built on. **The speed was not
  measured here**: there is no Linux machine and no copy of the game in front of this project.
- **Options > Runner (Linux, `runner=auto` in `sh3.ini`): Wine first, or Proton first.** `proton` tries Proton
  before Wine, the same as `SH3_RUNNER=proton` did, with the other as the fallback. This is the way to play under
  CachyOS's Proton-CachyOS when Wine is installed: `sudo pacman -S proton-cachyos-native`, then Runner > Proton
  first. That is the host-native Proton-CachyOS build, the one for a program started outside Steam (the `-slr`
  package is built for Steam's Linux Runtime). Proton brings DXVK (Direct3D 8 through Vulkan) and NTSync.
  `SH3_RUNNER=wine` keeps Wine first for one run, whatever `runner=` in the file says.
- **The launcher finds system-wide Proton and CachyOS's Wine.** `find_proton` also looks in
  `/usr/share/steam/compatibilitytools.d/*/proton` (where CachyOS's `proton-cachyos-native` and
  `proton-cachyos-slr` packages install) and
  `/usr/local/share/steam/compatibilitytools.d/*/proton`; among system packages it prefers the host-native
  `proton-cachyos-native`, because the launcher runs `proton run` itself, outside Steam and its Linux Runtime.
  The Wine lookup also accepts `/opt/wine-cachyos/bin/wine` (CachyOS's
  `wine-cachyos-opt` package, which is not on `PATH`).
- **Performance defaults for the Wine run (Linux).** Before the copy's own `sh3.exe` starts under Wine, the
  launcher sets `WINEDEBUG=-all` (Wine's debug channels off: less checking and logging, which Wine's own
  performance notes suggest) and the threaded GL variables `mesa_glthread=true` (Mesa) and
  `__GL_THREADED_OPTIMIZATIONS=1` (NVIDIA's driver) - only where the player has not set the variable already.
  Proton runs keep their own `WINEDEBUG`; the threaded GL variables do nothing under DXVK. The log line is
  `launcher: Linux performance defaults for this run: ...`; the environment goes back to what it was after the
  run. **These have not been measured with the real game or a real Wine here.**
- **Tests and docs**: `tests/linux_smoke.sh` checks that `runner = proton` in `sh3.ini` starts the stand-in Proton
  first (as `SH3_RUNNER=proton` does), that `SH3_RUNNER=wine` keeps Wine first whatever the file says, and that
  the Wine run receives `WINEDEBUG=-all`, `mesa_glthread=true` and `__GL_THREADED_OPTIMIZATIONS=1` while the
  Proton run keeps `WINEDEBUG` unset. README, `dist/README.txt` and the
  Settings table describe the Runner row, the Wine defaults and the CachyOS build. Release files are now
  `sh3-pc-1.19.4-*`.

## 1.19.3 - Linux Play: a stop key you choose, and a way past the warning screen

GitHub issue #6 (Linux/CachyOS): the 2003 game under Wine stops at "Some parts of this game may be considered
violent or cruel" and does not come back; the only way out was a restart of the PC. Both the AppImage and the
tar.gz did the same. This release adds a stop keybind that can be changed in the settings, and a way past the
warning screen.

- **The stop key on Linux (Options > Stop key, `stop_key=` in `sh3.ini`).** While the launcher waits for the
  copy's own `sh3.exe` (Wine or Proton) it now holds a key combination grabbed on the X display (`XGrabKey` through
  libX11, opened with `dlopen`, so it is not a link dependency): **Ctrl+Alt+End** by default. A grabbed key goes
  to the launcher whatever window has the focus, so it ends a hung game from inside its own window. It sends
  SIGTERM to the game's whole process group, then SIGKILL after two seconds, puts `disp.ini` and the opening
  movie back (below), logs `launcher: stop key Ctrl+Alt+End pressed: ending the game`, and the launcher exits 0.
  **Options > Stop key** offers Ctrl+Alt+End, Ctrl+Alt+Home, Ctrl+Alt+F12, Ctrl+Alt+Pause and Off; by hand
  `stop_key=` takes `ctrl`, `alt`, `shift` and `super` (meta, win) plus `end`, `home`, `insert`, `delete`,
  `pause`, `esc`, `f1`-`f12`, `a`-`z` or `0`-`9` (one of Ctrl, Alt or Super is required, so the game keeps its
  own keys), and `off` turns it off. The log says `launcher: stop key ... ends the game if it stops answering`
  when the key is held; a combination another program already holds, a key not on the keyboard, a missing libX11
  or no X display are each logged and the game runs without the key. Wine's windows are X11 windows, so the grab
  is expected to work while a Wine window has the focus (a Wayland desktop through XWayland: not tried here);
  `--stop` from a terminal and Ctrl+Alt+F3 then `pkill -9 sh3.exe` still work when there is no X display at all.
  Windows keeps the watcher's Ctrl+Alt+End, unchanged.
- **Options > Skip intro (Linux, on by default): the opening movie is left out of the run.** `data/movie/op.000`
  is the 2003 game's opening movie, played through Windows' DirectShow - the step where the game hangs at its
  warning screen under Wine (the same hang was reported on Windows with a broken codec pack, and
  ValveSoftware/Proton#6810 describes its colour bars and crash). The known way past it is the game's own
  handling of an empty movie file (PCGamingWiki "Silent Hill 3 intro skip", which blanks `data/pic/kcet.bmp`,
  `data/pic/konami.bmp` and `data/movie/op.000`): a zero-byte file is skipped. With the row On, before Play the
  launcher keeps the player's `data/movie/op.000` in its settings folder (`movie-<id>.000.keep`, one per game
  folder) and empties the game's file; after Play the original is copied back. A launcher killed (or a power cut)
  leaves the empty file and the kept copy: the next Play starts from the empty file and the original goes back
  after that run, or before it when the row is Off. Only `data/movie/op.000` is touched (the folders and the file
  may be spelled `DATA`, `OP.000` on disk); `skip_intro=0` in `sh3.ini` plays the movie as the game wrote it, and
  the `launcher: skip intro: ...` log lines say what happened. **Whether the empty movie gets the 2003 game past
  its warning screen under Wine has not been tested**: there is no Linux machine and no copy of the game in front
  of this project. The other movies are not changed, so the rest of the game still uses Wine's DirectShow player.
- **Play's log now says how long the game ran.** `launcher: the copy's own sh3.exe ran 42.0 s, then the stop key
  ended it` (or `then a signal ended it`, or `and ended (exit status 143)` for `--stop`): a report of a hang says
  how long it sat there before it was ended.
- **README and dist/README.txt on Linux Play** now name the stop key, Options > Skip intro and the log lines, and
  the fixes other players reported for the movie under Wine (`winetricks amstream quartz lavfilters dsound
  directmusic`, GE-Proton 9-7, lutris-fshack-7.2; Proton Experimental skips the movie, Proton 8.0 showed colour
  bars on it).
- **Tests**: `tests/stopkey_test.c` checks `stop_key=` (modifiers, keys, names, X11 keysym names, what is
  refused); `tests/ini_test.c` adds `rt_ini_get`. `tests/linux_smoke.sh` now checks the stop key on the Xvfb
  display: Ctrl+Alt+End is grabbed; Ctrl+Alt+Home from `sh3.ini` is sent the way a keyboard sends it
  (`tests/x11_key.py`, the X test extension, skipped where that library is not installed) and ends the stand-in
  game with the launcher exiting 0 and `disp.ini` and the movie back; `stop_key=off` grabs nothing and
  `stop_key=banana` falls back to Ctrl+Alt+End. It also checks Skip intro against a stub `data/movie/op.000`: the
  game sees an empty file while Play runs, the original is back after the stop with no keep file left,
  `skip_intro=0` leaves the movie alone, and a launcher killed with `kill -9` leaves the original in the keep
  file for the next Play to put back. None of this has been tried with the real game, a real Wine or a desktop's
  X display: the tests use a stand-in game and Xvfb. Release files are now `sh3-pc-1.19.3-*`.

## 1.19.2 - Windows Play: a log for a report, and a start the 2003 game can make

- **The launcher keeps a log.** The Windows release is a windowed program with no console, so everything the
  launcher printed on its way to Play went nowhere: a report like "Won't Run - just starts a small black box and
  thats it" came with nothing to read. Every run now writes `sh3-pc.log` in the launcher's settings folder
  (Windows, Linux and macOS; the Switch build is unchanged): `{data}/logs/sh3-pc.log` under RecompLauncher (the
  `logs` place `recomplauncher.json` now names, which RecompLauncher shows and sends with a crash report) or
  `sh3-pc.log` beside the executable outside it (macOS: `~/Library/Application Support/sh3-pc`). It says which
  `sh3.exe` Play started, whether Windows has the game's registry entry, the display mode the 2003 game's
  `savedata/disp.ini` holds, and how long the game ran and how it ended (its exit code, or that the watcher ended
  it). A fatal error is written there too.
- **A fullscreen size this PC does not offer is changed before Play.** A small black window that never gets
  further is one way the 2003 `sh3.exe` fails at startup (players describe the same small black window, with no
  sound, in ThirteenAG/WidescreenFixesPack#1114). One cause the launcher can see from outside is the display mode
  the game is told: `savedata/disp.ini` names it (`mode=fullscreen`, `size=1920x1080`; `resolution=` is only the
  size it draws at), and a fullscreen size Windows does not list for the PC cannot be set. Before Play the
  launcher now checks `size=` against the display modes Windows lists for this PC and, when a fullscreen size is
  not on the list, changes it to the desktop's own mode - the one mode certain to be there - and logs
  `launcher: savedata/disp.ini asks for fullscreen 1366x768, which this PC does not offer: changed it to 1920x1080
  (the desktop's mode)`. A size the display lists and a window-mode `disp.ini` are left alone; the rest of the
  file stays as the game wrote it, and the changed file is the one kept across a crash or a stop (also when the
  new size has the same length as the old one). Whether this is the cause of this report is not known: the report
  carried no log, and the launcher has not been tried with the real game in RecompLauncher.
- **The registry question is asked under RecompLauncher too.** The copy's own `sh3.exe` stops on "The game is not
  installed properly" when Windows has no `Silent Hill 3` entry naming its folder, and RecompLauncher's data folder
  is not the game's own install. The launcher used to skip that question under RecompLauncher; it now asks it
  there as it does otherwise, and the log says whether the entry is there, was written or stays missing.
- **Tests**: `tests/play_e2e.sh` adds four Windows runs: one the way RecompLauncher starts the launcher
  (`RECOMPLAUNCHER=1`, `RECOMPLAUNCHER_DATA`, `--game <folder>`) with the game's real `disp.ini` layout, checking
  the registry question, the log at `{data}/logs/sh3-pc.log` and the changed fullscreen size (`SH3_DISPLAY_MODES`
  stands in for the display, `SH3_REGISTRY_STUB` for regedit); two runs where a listed fullscreen size and a
  window-mode size stay unchanged; and one where a fullscreen size with the same length as the desktop's
  (3840x2160 to 1920x1080) is changed and is still the changed one after a kill. The first run also checks
  `sh3-pc.log` beside the executable. Release files are now `sh3-pc-1.19.2-*`.

## 1.19.1 - Linux Play: stop a hung game, keep your display settings

- **A hung game on Linux and macOS can be stopped, and the launcher stops with it.** The 2003 `sh3.exe` that
  **Play** starts in the launcher-only build now runs in a process group of its own; the launcher logs
  `launcher: game process id <n>` and keeps the group in `game.pid` in its settings folder while the game runs.
  The new `--stop` option (`./sh3-pc-1.19.1-Linux-x64.AppImage --stop`, or `sh3 --stop` for a build) reads that
  file, sends the group SIGTERM and then SIGKILL, and says what happened; `wineserver -k` still works too. SIGINT,
  SIGTERM and SIGHUP (Ctrl+C in the terminal the launcher was started from, a closed terminal, `kill <launcher>`)
  are passed on to the game's group the same way. Before this the launcher was hidden and waiting with no signal
  handling, so a frozen Wine game could outlive it and leave no way out on screen.
- **`savedata/disp.ini` is kept, so a forced stop no longer resets the 2003 game's display settings.** The 2003
  `sh3.exe` empties `savedata/disp.ini` when it starts and writes it again only on a clean exit; found empty at
  start, it says "A crash occurred the last time the game was played. Using safe graphics options." and resets its
  display settings. That is what a crash, a forced stop or a power cut leaves behind. The launcher keeps the last
  non-empty `disp.ini` in its settings folder (`disp-<id>.ini.keep`, one per game folder) and puts it back when the
  game left it empty - before Play (after a launcher that died) and after Play (after a crash or a stop) - on
  Windows, Linux and macOS; the log says `launcher: savedata/disp.ini was empty (the game did not exit cleanly):
  restored the last display settings`. An empty `disp.ini` with nothing kept (the first Play after a stop with an
  older launcher) is removed before Play, so the game starts with its defaults without the crash message. A
  deleted `disp.ini` is the player resetting the settings: the kept copy is dropped and the file is not put back.
- **The Play path is tested on Linux and Windows.** `tests/linux_smoke.sh` plays through a stand-in Wine whose
  game empties `disp.ini` and hangs like the 2003 one at its warning screen: `--stop` must end it, the launcher
  must exit 0, and the settings must be back, also when the run starts from an empty `disp.ini` (that run goes
  through a stand-in Steam Proton via `SH3_RUNNER=proton` and gets SIGTERM to the launcher); the AppImage passes
  `--stop` through to the port. `tests/play_e2e.sh` checks the keep-and-restore around the kill on Windows, with
  `tests/stub_game.c` emptying `savedata/disp.ini` at start like the game.
- **README on Linux Play**: a hung Play is stopped with `--stop`, `wineserver -k` or, from a text console
  (Ctrl+Alt+F3), `pkill -9 sh3.exe`; the warning screen and the
  safe-graphics message come from the 2003 `sh3.exe`; Options > Resolution and Options > Window change the port's
  own build, not that executable; and the 2003 game under Wine and Proton is known to crash, hang or show colour
  bars at its intro movie (ValveSoftware/Proton#6810), so play on Linux that does not depend on Wine comes from
  the port built from your own copy (`tools/regen.sh`, `tools/build-linux.sh`). Release files are now
  `sh3-pc-1.19.1-*`.
- **`SH3_RUNNER=proton` tries Steam's Proton when Wine is installed.** Wine stays the default on Linux; with
  `SH3_RUNNER=proton` the launcher looks for Steam's Proton first (Proton Experimental when several are there) and
  falls back to Wine when there is none. `tests/linux_smoke.sh` runs its second Play through a stand-in Proton
  too, checking the compat data path it sets, and stops that run with SIGTERM to the launcher; `play_e2e.sh` adds
  runs for an empty `disp.ini` with nothing kept and for a deleted one. `--stop` checks that the number in
  `game.pid` leads a process group of its own before it signals it, and exits 1 when the game did not stop.

## 1.19.0 - macOS: the launcher runs on Apple Silicon

- **macOS launcher**: the launcher builds on a Mac with Homebrew's SDL2 (`tools/build-macos.sh`), and
  `tools/make-macos-app.sh` packs it into `sh3-pc.app` with SDL2's dylib in `Contents/Frameworks`, an `Info.plist`
  and an ad-hoc signature, zipped as `sh3-pc-1.19.0-macOS-arm64.zip`. Homebrew's SDL2 is the sdl2-compat shim,
  which loads SDL3 when it starts, so SDL3's dylib goes in `Contents/Frameworks` beside it too (as
  `libSDL3.dylib`); without it the app would stop at a "Failed loading SDL3 library." dialog. It is the launcher
  only, like the other
  release files: the game's code is recompiled from your own `sh3.exe`, and that renderer needs OpenGL 4.3
  (`glClipControl`, GLSL 4.30) while macOS offers 4.1 core, so a build from your own copy is not supported on
  macOS. **Play** starts the copy's own `sh3.exe` through Wine instead.
- **The launcher runs on OpenGL 4.1 core**: `glClipControl` (OpenGL 4.5) is now the one GL entry point allowed
  to be missing when the functions are loaded; the macOS attempt list is 4.1, 3.3 and 3.2 core, which is all the
  launcher's blit needs. Other platforms still ask for 4.3+ core, and CreateDevice logs `GL: no glClipControl`
  instead of calling a missing pointer.
- **The game folder on macOS**: the system's own folder dialog (osascript `choose folder`) picks it, with the
  last folder as the start location and the trailing slash AppleScript prints removed; a warning line before the
  answer no longer hides it. A game folder beside `sh3-pc.app`, or in `~/Downloads`, `~/Desktop`, `~/Documents`,
  `~/Games` or Wine's folder when no dialog can open, is found without asking; `--game`, a folder argument and
  `SH3_DIR` answer up front; a wrapper folder and `SH3.EXE` / `DATA` in upper case are accepted, and a refused
  folder says whether `sh3.exe`, `data/` or both are missing. CrossOver and Whisky bottles are searched like
  Steam's Proton prefixes are on Linux.
- **The launcher's own files on macOS**: `sh3-pc.ini` (the remembered game folder) and the credits marker live
  in `~/Library/Application Support/sh3-pc`, made when missing and moved by `SH3_HOME`; a `.app` is moved around
  as one file and is no place for settings.
- **Play on macOS** writes the game's install entries with the Wine it finds (`wine`, `wine64` or `wine-stable`
  on `PATH`, or the Wine Stable, Wine Devel and Wine Staging application bundles in `/Applications` or
  `~/Applications`), then starts `sh3.exe` from the game folder; with no Wine it says so on screen.
- **macOS platform layer**: the port's own folder comes from `_NSGetExecutablePath` (macOS has no
  `/proc/self/exe`), the function bridges register from a constructor list because Mach-O has no
  `__start_/__stop_` section symbols (Windows already did this), the arena falls back to `MAP_ANON` and no
  `MAP_NORESERVE`, `rt_open_url` opens links with `open`, and the game thread is the process's main thread
  because SDL's Cocoa window code has to run there.
- **macOS CI**: `.github/workflows/macos.yml` builds, packs and smoke-tests the app on a macOS runner with
  `tests/macos_smoke.sh`: the folder dialog (a stand-in `osascript` that prints a warning line and a trailing
  slash), the saved folder, the search in `~/Downloads`, a refused folder, a wrapper folder, the app bundle beside
  a game folder, and **Play** through a stand-in Wine.
- **Android is not supported**: nothing is shipped for it. The renderer is desktop OpenGL 4.3/GLSL 4.30 and
  Android has OpenGL ES only; the launcher's menus take a keyboard or gamepad and there is no touch input; and
  the game's code has to be recompiled on a PC from your own `sh3.exe`. An Android port needs an OpenGL ES
  renderer, touch controls and shared-storage access first.

## 1.18.3 - Linux: the picked folder is accepted, and the picker runs on the system's libraries

- **Linux: the folder picker runs on the system's own libraries**: `AppRun` puts the bundled SDL2 and its helper
  libraries first in `LD_LIBRARY_PATH`. The desktop's picker (zenity on GTK, kdialog on Qt) was started with that
  same path, so on a rolling distribution (CachyOS, Arch) the system's GTK or Qt loaded the older Ubuntu 22.04
  libraries bundled for the port (libxkbcommon, libwayland-cursor, the X11 extension libraries) instead of its
  own. The picker now gets an environment without `LD_LIBRARY_PATH` and `LD_PRELOAD`.
- **Linux: what the picker prints is read the way pickers print it**: every line of its output is read, so a
  warning line before the path no longer hides the answer; a `file://` URI is turned into the folder it names
  (%20 and other percent-escapes decoded); surrounding quotes and blanks are dropped; the first line that is an
  existing folder wins. kdialog is called with `--title` before `--getexistingdirectory`.
- **Folder checks: links are followed, four folders down, and the folder above the install works on Windows
  too**: `find_game_below` now follows a linked folder (a game kept on another drive and linked into `~/Games` or
  `~/Downloads` was skipped) and looks four folders down. The Windows build accepts the folder above the install
  (the wrapper an archive was unpacked into) like the Linux build does, and looks up `sh3.exe` and `data/`
  with the same case-insensitive match the Linux build uses.
- **A refused folder says what is missing**: the message names the folder the picker returned and says whether
  `sh3.exe`, `data/` or both were not found, and the log records the same. After a refusal the first-run dialog
  on Linux opens in the folder that was picked.
- **Linux smoke test**: `tests/linux_smoke.sh` now also checks a stand-in picker that prints a warning line and a
  `file://` URI with `%20` (and fails if the picker inherits `LD_LIBRARY_PATH`), kdialog's arguments and warning
  line, a linked game folder under the picked folder, and the refusal sentence for a folder with `sh3.exe` only.
  With the AppImage built, it also runs a stand-in picker inside the AppImage, so the picker really does start
  from AppRun's environment.
- **Windows test**: `tests/folder_e2e.sh` (run by `tests/run.sh`) passes the folder above the install with
  `--game` and checks that the install inside it is saved and the launcher opens; it then passes folders with
  only `sh3.exe` or only `data/` and checks the refusal sentence, the log line and that nothing is saved.
- Not tested: the real game, Wine/Proton, a real zenity or kdialog window, or the CachyOS machine from the report;
  the tests use stand-in pickers and stub `sh3.exe` files.

## 1.18.2 - Linux: the game folder is found on more systems

- **Linux: the launcher starts again**: `absolute_dir` gave `realpath` a 700-byte buffer, and `realpath`
  writes up to `PATH_MAX` (4096) bytes into the buffer it is given. The Ubuntu-built AppImage is compiled with
  `_FORTIFY_SOURCE`, so the moment a game folder was resolved the launcher aborted with "*** buffer overflow
  detected ***" before its window opened (without fortify it would corrupt the stack). `realpath` now allocates
  and the result is copied into the buffer. Found by the new Linux smoke test below.
- **Linux: the game folder is accepted however the copy is laid out**: a picked folder (or `--game` argument) that
  holds the install in a folder of its own - the wrapper an archive was unpacked into - now finds it, up to three
  folders down, and `sh3.exe` and `data/` are matched without regard to letter case, because Linux file systems
  tell `SH3.EXE` from `sh3.exe` and copies made on Windows can spell them either way. `load_exe` opens the
  executable in the spelling the folder has, and Play starts that same path.
- **Linux: fewer systems get stuck without a folder dialog**: qarma and matedialog (zenity's options) join zenity,
  kdialog and yad. `AppRun` passes the folder the AppImage is in (`SH3_APPIMAGE_DIR`) and the folder it was started
  from (`SH3_LAUNCH_DIR`), and the port uses a game copy beside the AppImage or in the folder it was started from
  without asking. When none of the dialogs is installed, the port looks once in `~/Downloads`, `~/Desktop`,
  `~/Documents`, `~/Games` and the folder the 2003 installer makes under `~/.wine`, Steam's Proton prefixes and
  Lutris's prefixes, and opens the launcher with the game it finds. When the saved folder is gone, the dialog
  opens at the AppImage's folder instead. The Options > Game folder note and the startup log now name the folder
  argument and `SH3_DIR` when there is no dialog.
- **Linux: the AppImage bundles SDL2's helper libraries**: the bundled SDL2 from Ubuntu 22.04 needs
  `libdecor-0.so.0`, the X11 extension libraries, libwayland-egl/cursor and libxkbcommon, which a desktop can
  lack; the AppImage now carries them beside SDL2, so it starts on systems without them.
- **Linux smoke test in CI**: `.github/workflows/appimage.yml` now runs `tests/linux_smoke.sh` under Xvfb with
  software OpenGL and stub game folders: a wrapper folder with `SH3.EXE` and `DATA` through `--game`, the folder
  dialog (a stand-in zenity), a saved folder used without a dialog, the no-dialog search in `~/Downloads`, and
  the packed AppImage finding the game beside itself. Not tested: the real game, Wine/Proton, or a real
  zenity/kdialog/yad window; no game copy or Linux machine is here.

## 1.18.1 - RecompLauncher settings and saves fixed, and Linux asks for the game folder

- **RecompLauncher: the game opens again on Windows and Linux**: `recomplauncher.json` named
  `{input:game}/sh3.ini` as its settings file and `{input:game}/savedata` as its saves. RecompLauncher fills only
  its own folders (`{install}`, `{data}`) into a settings path, never `{input:game}`, so it tried to write a folder
  named `{input:game}` as it was: on Windows that is an invalid name ("The directory name is invalid (os error
  267)", shown as "Couldn't write its settings: ..."), and on Linux the same write fails with "Read-only file
  system (os error 30)" when the launcher's working folder is read only, as in an AppImage. Both now live in
  `{data}` (`RECOMPLAUNCHER_DATA`): the settings file is `{data}/sh3.ini`, which the launcher's Options screen,
  `read_ini` and `rt_ini_set` read and write there under RecompLauncher (`rt_ini_path`), and the saves are
  `{data}/savedata`. The copy's own `sh3.exe` still saves in the game folder's `savedata/`, so `saves_sync`
  copies newer files to `{data}/savedata` when the game ends and puts back files RecompLauncher restored or
  synced in before Play. The first-launch credits marker goes in `{data}` too, and `sh3-pc.ini` already did.
  Not tested against a running RecompLauncher or a game copy: checked by compiling the Windows and Linux builds
  and by `tests/run.sh`.
- **Linux: the port asks for the game folder itself**: when no folder is on the command line, in `SH3_DIR` or
  saved from an earlier run, the port opens the desktop's folder picker (zenity, kdialog or yad) on the first
  run and from **Options > Game folder**. A folder without `sh3.exe` and `data/` is named as not valid and the
  picker asks again; `AppRun` no longer has a picker of its own. With none of the three installed, start the port
  with the folder as its argument or set `SH3_DIR`.
- **Not tested**: no game copy or Linux machine is here and the Windows executables cannot run on this machine,
  so the RecompLauncher data folder paths, `saves_sync`, the Linux folder picker and the AppImage were not run.
  Checked by compiling the Windows and Linux builds, linking the Windows launcher, and running `tests/run.sh`.

The release has the Windows launcher zip, the Linux launcher AppImage and its `.tar.gz`.

## 1.18.0 - Recomp Achievements, 4K and ultrawide, and `vsync=0`

- **RecompLauncher support ready, listing coming**: every release carries `recomplauncher.json`, so
  RecompLauncher can install and update the launcher, ask for your game folder once, and show Resolution, Window
  mode, V-Sync and frame rate, Game threads, Widescreen, Filter and Camera on the game page. The port is not in
  the RecompLauncher catalog yet; the catalog art and submit text are in [docs/submit](docs/submit/).

- **Recomp Achievements**: the events SDK from `elripalda/RecompAchievements` is vendored in
  `third_party/recomp_achievements/` (Recomp Achievements License 1.0, free for any game) and linked into the
  port on Windows and Linux. The game reports its version (`rl_ach_set_info("sh3-pc", "1.18.0")`) and starts the
  SDK once at launch (`rl_ach_init("", NULL, NULL)` - events, no console memory), calls `rl_ach_frame()` once per
  presented frame, and fires `first_save` the first time a save file appears in `savedata/` after the game
  starts. Outside RecompLauncher every call returns at once. The achievements list is hosted by RecompLauncher
  and is not written yet; [docs/achievements.md](docs/achievements.md) and the starter
  [docs/achievements-list.json](docs/achievements-list.json) say what events exist and how to add more.
- **4K and ultrawide resolutions**: the launcher's Resolution row and RecompLauncher's settings now list 1440p
  (2560x1440), 4K (3840x2160), ultrawide 2560x1080 and 3440x1440, beside 720p, 1080p and the two 4:3 sizes.
  `resolution=` in `sh3.ini` accepts up to 7680x4320 (was 4096x4096).
- **V-Sync and frame rate**: new `vsync=` in `sh3.ini` (default `1`, the old behaviour: the frame rate follows
  the display's refresh rate, so 60, 120 or 144 FPS on a matching screen) and a **V-Sync and frame rate** setting
  on RecompLauncher's game page. `vsync=0` calls `SDL_GL_SetSwapInterval(0)`: the frame rate is unlocked and the
  game draws as fast as the PC can.
- **Features in the README**: a table says what the port has - widescreen, ultrawide, 4K, 60/120 FPS and
  unlocked frame rate, mods, texture packs, controller, keyboard and mouse, Recomp Achievements - and what it
  does not have: HDR, DLSS or FSR, gyro aiming and cheats. Those four are not added: HDR needs a 10-bit
  swapchain and tone mapping, DLSS and FSR need an upscaler pass in the renderer, gyro needs controller motion
  sensors read and fed into the game's aim, and cheats need the game's own variables - all in game code this
  machine cannot run or test. Online play, local multiplayer, co-op and split-screen are not added either:
  Silent Hill 3 is single-player.
- **Not tested**: the game and the launcher were not run (no game copy on this machine, and its Windows
  executables cannot run here), so `first_save`, `vsync=0` and the new resolutions were not seen in the game.
  Checked: the Windows build compiles and links with the SDK (53 translation units, 54 objects), the Linux
  compile check reports no errors, the manifest passes the RecompLauncher schema, and the Linux build of the
  SDK sources is left to CI's CMake build. Nothing was tried against a running RecompLauncher, so no toast or
  achievement unlock has been seen.


## 1.17.0 - RecompLauncher support, and Play on Linux through Wine or Proton

- **RecompLauncher support**: `recomplauncher.json` is at the top of the Windows zip and inside the AppImage. Easy
  Setup asks for the folder that holds `sh3.exe` and `data/`; the game page shows Resolution, Window mode, Game
  threads, Widescreen, Filter and Camera, written to `sh3.ini` in the game folder; saves are `savedata/` there.
  The README has the "Get it on RecompLauncher" badge.
- **`--game <folder>`** passes the player's copy on the command line, the same as giving the folder as the first
  argument. Without it nothing changes.
- **No self-update under RecompLauncher**: with `RECOMPLAUNCHER=1` the start-up update check does not run, and
  **Check for updates** only says RecompLauncher keeps the launcher up to date. `sh3-pc.ini` is kept in
  `RECOMPLAUNCHER_DATA` when the launcher sets it.
- **Play on Linux** now starts the copy's own `sh3.exe` through Wine (`wine`, `wine64` or `wine-stable` on `PATH`)
  or, when Wine is not installed, through Steam's Proton. With neither installed it says so in a message box.
  The AppImage's `AppRun` runs in place under RecompLauncher instead of copying itself to `~/.local/share/sh3-pc`.
- **Release files** are named `sh3-pc-<version>-Windows-x64.zip`, `sh3-pc-<version>-Linux-x64.AppImage` and
  `sh3-pc-<version>-Linux-x64.tar.gz`; `tools/make-windows-zip.sh` builds the zip with `recomplauncher.json` in it,
  and `tools/make-appimage.sh` packs the manifest and the tarball. The self-updater accepts the new zip name.
- **Not tested**: the Linux build, the Wine and Proton launch and the AppImage were compiled and packed by CI but
  not run - there is no Linux machine here. The RecompLauncher file passed the schema check; its Developer tab was
  not opened.

## 1.16.1 - the Discord, in the credits and on the page

- **The credits roll names the Discord**, `discord.gg/Wae7g6Tffn`. It is one line in the roll, not a screen of
  its own, and the menu keeps its single dim line under the title.
- **The repository page has a Discord badge** under the version, and the repository's description and topics say
  what it is, so the page answers "where do I ask" without a paragraph in the readme.
- **The release has a launcher AppImage**: `sh3-pc-1.16.1-x86_64.AppImage`, built on Ubuntu by
  `.github/workflows/appimage.yml` and attached to this release. It is the launcher only, with SDL2 inside it. The
  tree also compiles for Linux for the first time: the launcher, the runtime and the mod code now build without a
  Windows header or a lifted game, which is what the AppImage needed.
- Nothing else changed: same launcher, same Options.

## 1.16.0 - a guided graphics import, a Discord, and a Linux build with an AppImage

- **Drop the graphics downloads on the window.** A `.zip` holding Steam006's PC Fix is unpacked into
  `mods/pc-fix/` and one holding a texture pack into `mods/texture-pack/`, by what its files are, with a wrapper
  folder (`PC_Fix_2.9/`, `SH3 HD/`) stripped and Mac junk skipped. A newer download replaces the one before it,
  so files from two packs are never staged together. A `.7z` or `.rar` is refused in one sentence, with what to do
  instead. A zip with `sh3.exe`, a root `mod.ini` or a `files/` tree is not a graphics mod and still goes to the
  mod installer.
- **The Graphics mod row says what it found**: `PC Fix + 14 textures`, `PC Fix (no d3d8.dll)`, `PC Fix only`, or
  `nothing in mods/`, plus `(2 not in data/)` when the pack has an `.arc` the game has no file of its own to
  replace - a pack for another version, or one unpacked into the wrong shape.
- **The menu shows the Discord**: `discord.gg/Wae7g6Tffn`, under the title, where news and help are.
- **Linux**: `tools/build-linux.sh` builds the port from your own copy (`build/linux/sh3`), and says which
  package is missing when something is.
- **AppImage**: `tools/make-appimage.sh` (or `tools/build-linux.sh --appimage`) packs that build into one file.
  The inside of an AppImage is read only and the port keeps its settings, saves and shader cache beside its own
  executable, so `AppRun` runs a copy from `~/.local/share/sh3-pc` (`SH3_HOME` moves it) and asks for the game
  folder once with zenity or kdialog. `LINUXDEPLOY` bundles SDL2; `--appdir-only` stops at `build/AppDir`.
- **`SH3_SHOT=dir` now also works in the launcher**, keeping its latest screen in `dir/menu.ppm`, which is what
  the menu picture in this release was made from.
- Tested: `bash tests/run.sh` passes every step, including the new drop import, the row's status line and the
  AppDir build of the AppImage recipe (`--appdir-only`, checked on Windows with a stub binary).
  **Not tested**: the Linux build and the AppImage were not compiled or run - there is no Linux machine here -
  and the `d3d8.dll` graphics downloads were staged, not seen rendering in the retail game.

## 1.15.0 - graphics that work today: Steam006's PC Fix and a texture pack, staged

- **Options > Graphics mod** is one reversible switch for the two graphics downloads the retail game actually
  takes: [Steam006's Silent Hill 3 PC
  Fix](https://community.pcgamingwiki.com/files/file/1331-silent-hill-3-pc-fix-by-steam006/) and a texture pack.
  The fix is the community patch for the 2003 executable - widescreen, the FOV fixes, 4:3 and fullscreen FMVs,
  the options-menu fix, higher shadow, depth-of-field and inventory resolution, anisotropic filtering, restored
  audio, the memory-corruption fix - and it installs by copying its files into the game folder. A texture pack is
  the game's `data/*.arc` files, replaced.
- **Each download goes where its own readme says.** The player unpacks the fix into `mods/pc-fix/` and the pack
  into `mods/texture-pack/`; the row copies the fix's files (subfolders included) beside `sh3.exe`, and the
  pack's `data/` tree over the game's own in `data/`. A pack unpacked flat - loose `.arc` files - goes to `data/`
  as well. Anything replaced is kept as `<name>.sh3-pc-backup` and listed in `graphics-mod.staged`; **Off**
  deletes what was copied and restores those backups, byte for byte, leaving the rest of the game folder alone.
- **Nothing is downloaded or shipped**: both folders are the player's own copies, and the row makes them (and
  says where the downloads go) when they are empty.
- **The fix and the camera mod are both a `d3d8.dll`**, so only one can sit beside `sh3.exe`: each row refuses
  while the other is staged, with a sentence saying to turn it off first, instead of copying one over the other.
- **`gfx_mod=1` follows the game folder**, like `cam_mod=1`: the staging is applied when the launcher starts and
  again after Options > Game folder changes it.
- **Options has sixteen rows**, so the list is 30 px text in 33 px steps from 126: the last row lands at 621 and
  the hint line and the row's note still fit under it.
- Tested: `tests/gfx_mod_test.c` (new, in `bash tests/run.sh`) stages a fake game folder - the fix flat and in a
  subfolder, a pack with `data/` and a loose `.arc` - and checks every byte: the game's own `arc.arc` returns
  exactly, a file neither download replaces is untouched, the player's copies under `mods/` survive, staging
  twice keeps the first backup, and the row refuses while the camera mod is staged.
  `tests/graphics_mod_e2e.sh` (new) drives the real menu - Down to Options, Return, eight Downs, Right, Escape -
  and checks the fix's `d3d8.dll` and `.ini` beside `sh3.exe`, the pack's `data/arc.arc` with
  `data/arc.arc.sh3-pc-backup` beside it, `graphics-mod.staged`, and `gfx_mod=1` in `sh3.ini`. `bash tests/run.sh`
  passes every step, including the camera mod, Modernized and Play runs (Modernized's key script gained the one
  Down the extra row added). Not tested: the fix and a pack running in the real game, which needs the retail
  `sh3.exe` and the downloads themselves - what was exercised here is the staging, not their rendering.

## 1.14.0 - Silent Hill 3 Modernized, started from the launcher

- **Options > Silent Hill 3 Modernized** starts Lorean The Gamer's rebuild of the game (path traced lighting,
  ray-traced shadows, reflections and bounce light, textures at up to four times the detail, up to 4K with DLSS,
  an over the shoulder and a first person camera, reworked combat, each switchable back to the original). It is a
  program of its own rather than files that go beside `sh3.exe`, so nothing is staged: the row starts the `.exe`
  in `mods/sh3-modernized/` - the first by name - from that folder, behind the same watcher as **Play**, so
  **Ctrl+Alt+End** ends it if it stops answering.
- **Nothing is downloaded or shipped**, and the row says so. The project had no public build when this launcher
  was made, so the row reads the folder whenever Options is drawn (`Ready` or `Not installed`), and with no build
  there it names the folder - which it makes - as the place the build goes. That is the whole install the day one
  exists: unpack it there, press the row.
- **Options has fifteen rows**, so the list is 30 px text in 35 px steps from 132: the last row lands at 622 and
  the hint line and the row's note still fit under it.
- Tested: `tests/modernized_e2e.sh` (new, in `bash tests/run.sh`) drives the real menu - Down to Options, Return,
  thirteen Downs, Return - with `tests/stub_game.c` in `mods/sh3-modernized/` as the stand-in build, and the run
  passes only if the launcher logs `started Silent Hill 3 Modernized`, the watcher ends it, the stub's
  `stub-survived.txt` was never written and the launcher exits 0. `bash tests/run.sh` passes every step. Not
  tested: a real Modernized build, which does not exist yet - what the row starts here is that stub - and the box
  shown when the folder is empty, which is a Windows message box a scripted run cannot answer.

## 1.13.0 - the over the shoulder camera mod, wired to an Options row

- **Options > Camera mod** works with [ZealotTormunds' Silent Hill 3 Camera
  Mod](https://github.com/zealottormunds/sh3cammod): **Off** or **Over the shoulder**. The launcher-only build
  plays the copy's own `sh3.exe`, whose renderer `camera=` in `sh3.ini` cannot reach, so the retail game's over
  the shoulder view is that mod - a `d3d8.dll` wrapper that sits beside the executable.
- **The row owns the files, so the switch is reversible.** Over the shoulder copies the player's copy of the mod
  out of `mods/camera-mod/` (making the folder when it is empty, and saying where the `.rar`'s files go), moving
  anything they replace - a Steam006 fix's `d3d8.dll`, for one - to `<name>.sh3-pc-backup` and listing what it
  copied in `camera-mod.staged`. Off deletes what it copied and restores those backups, leaving the rest of the
  game folder alone. Nothing of the mod is in this repository or downloaded by the launcher.
- **The setting follows the game folder.** `cam_mod=1` in `sh3.ini` is applied when the launcher starts and again
  after Options > Game folder changes it, so the folder the next Play runs in is the one that has the mod.
- Tested: `tests/cam_mod_test.c` (new, in `bash tests/run.sh`) stages and unstages a fake game folder and checks
  the bytes - the fix's `d3d8.dll` comes back exactly, a file the mod does not replace is untouched, the player's
  own copy under `mods/camera-mod/` survives, and an empty folder turns the row into a note without writing a
  manifest. `tests/play_e2e.sh` now starts with `cam_mod=1` and a mod in `mods/camera-mod/`, and checks the real
  launcher staged it (`camera mod: staged d3d8.dll`, `d3d8.dll` and `camera-mod.staged` in the game folder)
  before the same Play run starts the stub game and ends it. `tests/camera_mod_e2e.sh` drives the menu itself -
  Down to Options, Return, six Downs to the row, Right - and checks what the row left behind: the mod's `d3d8.dll`
  beside `sh3.exe`, the dll that was in the way kept as `d3d8.dll.sh3-pc-backup`, and `cam_mod=1` written to
  `sh3.ini`. Not tested: the mod itself running, which needs the retail game and the mod's own download.


## 1.12.3 - the Play path tested end to end, and the tests tracked

- **The launcher's Play row is tested end to end.** `tests/play_e2e.sh` puts `tests/stub_game.c` in a game folder as
  `sh3.exe`, writes the launcher's own `sh3-pc.ini` beside a copy of the launcher, and drives the real menu with
  scripted keys: Play, the Play path's two prompts, `CreateProcess`, the hidden launcher window, the watcher
  registering Ctrl+Alt+End, the kill, and exit 0. The stub writes a file only if it is still alive after six
  seconds, so a kill that did not land fails the run instead of passing quietly. That is what 1.12.2's
  `watchdog_test.c` could not reach: this proves the menu wiring, not only `rt_watch_child`.
- **Two test-only hooks.** `SH3_CONFIRM=yes|no` answers every yes/no box without a dialog, and
  `SH3_REGISTRY_READY=1` stands in for the machine registry entry, which writing needs an administrator prompt for.
  Neither does anything unless it is set, and the answer is logged as `confirm: ... -> yes` so a run's log says what
  was answered.
- **The tests live in `tests/`.** `modes_test.c`, `ini_test.c` and `watchdog_test.c` moved out of the ignored
  `build/` into the repository, with `tests/run.sh` as the single runner: it builds the launcher, runs the three
  host tests and then the Play test, and exits non-zero if any of them fails.
- Tested: `bash tests/run.sh` passes every step; the Play run's log carries `confirm: ... -> yes`,
  `launcher: started the copy's own ...`, `watchdog: Ctrl+Alt+End ends the game if it stops answering` and
  `watchdog: SH3_WATCH_KILL_MS, ending the game`, and the launcher exits 0. Still not tested: the in-game Options
  pick (no game files here) and a real Ctrl+Alt+End keystroke, which the tests reach through `SH3_WATCH_KILL_MS` and
  a posted `WM_HOTKEY`.


## 1.12.2 - one owner for the resolution, and the kill tested

- **One path owns the resolution pick.** 1.12.1 took an offered mode in two places: `ChangeDisplaySettingsA` and
  the device reset the game runs after a mode change. The Options screen calls `ChangeDisplaySettingsA` once for
  every mode it tests, so on a machine where that loop runs the pick could have changed again per test and
  `sh3.ini` been rewritten sixteen times. `ChangeDisplaySettingsA` now only answers, as it must, and the device
  reset is the single place that adopts the mode (`force_mode`, `src/game/sh3.c`, through `rt_set_resolution`).
  Nothing is lost by it: the reset is what sizes the render target, so a mode not adopted there was never going to
  render at that size.
- **The Ctrl+Alt+End kill is tested with a stub child.** The watcher moved out of `rt_core.c` into
  `src/runtime/watchdog.c` (`rt_watch_child`), and `build/watchdog_test.c` starts its own binary as the stub game
  and checks all three ways out: `SH3_WATCH_KILL_MS=800` ends a child that never exits and the child is gone; a
  `WM_HOTKEY` with id 1 - the message the registered Ctrl+Alt+End delivers - ends it too; and a child that exits
  by itself is left alone and reported as not killed.
- Tested: `build/watchdog_test.c` passes all three cases, with no stub process left behind; `build/modes_test.c`
  and `build/ini_test.c` still pass; `build/wcheck.sh` compiles 28 units and links. The launcher was not clicked
  through for this one: nothing in its menu changed, only which host function waits for the game.


## 1.12.1 - the resolution row switches, and the port starts in a window

- **Picking a resolution switches to it, and keeps it.** The row listed sixteen modes and every pick was answered
  with success, but the port went on rendering at `resolution=`: `ChangeDisplaySettingsA` threw the mode away and
  the device reset the game runs after a mode change was pinned back to the old size. The pick now becomes the
  port's mode (`rt_set_resolution`, `src/win32/user32.c`): the reset is built at that size (`src/game/sh3.c`), a
  windowed port resizes its window, and `resolution=` is rewritten through the new `src/runtime/rt_ini.c`, so the
  next start begins there. Only the modes the screen was offered are taken, so the game's own default at start
  cannot replace `resolution=`, and `resolution=` now reads up to 4096 - 2560x1920 and 3200x2400 are on the list
  and used to be clamped back to 1280x720 on the next start.
- **The port starts in a window again.** `fullscreen` defaults to `0` in `sh3.ini`, Options > Window and the
  launcher's own row, so the game opens as a window at `resolution=`; `fullscreen=1` is still the desktop without
  a border, and Alt+Enter still switches in game.
- **The launcher can end the copy's own sh3.exe.** The retail Options freeze is inside that executable, and no
  launcher can change another process from outside it, so the launcher now stays running while the game runs and
  **Ctrl+Alt+End** terminates it - a registered hotkey, which Windows delivers even while a hung fullscreen window
  has the focus. The confirm dialog says so. The port's own build needs none of this: Alt+F4 closes it.
- `src/runtime/rt_ini.c` is the one writer for `sh3.ini` (the game's Alt+Enter, the resolution pick); it rewrites
  only the key asked for and copies everything else back byte for byte.
- Tested: `build/modes_test.c` passes, now including the offered-mode check the resolution pick depends on;
  `build/ini_test.c` passes six cases (a rewrite keeps comments, `cores=3   ; three` and `nexus_key`, replaces one
  line, appends to a file whose last line has no newline, and writes a new file); `build/wcheck.sh` compiles 27
  units and links. In the launcher with scripted keys, the port started `window: windowed, 1280x720` with no
  `fullscreen=` in the file, and Options > Window switched it to `window: fullscreen` with `fullscreen=1` written.
  Not tested: the in-game resolution pick (no game files here, so the device reset it feeds was not run), and
  Ctrl+Alt+End (it ends the retail `sh3.exe`, which this machine does not have).


## 1.12.0 - the Options screen comes back, and a stuck screen can be closed

- **The in-game Options screen no longer sits on a dimmed frame.** Two things in the host layer were wrong. The
  port answered `EnumDisplaySettingsA` with a single mode, and that list is what the screen's resolution row is
  built from; it now gets sixteen, 4:3 at 32 bits and 60 Hz with the resolution the port renders at first
  (`src/runtime/display_modes.h`). That is the state every community fix forces the original executable into,
  because it tests every mode the driver reports before the screen appears - 1100+ on a modern PC, the retail
  game's own options-menu freeze. And a mode change is now acknowledged the way Windows acknowledges it:
  `ChangeDisplaySettingsA` answers `DISP_CHANGE_SUCCESSFUL` and sends the window `WM_DISPLAYCHANGE`, which the
  screen waits for before it comes back. With no message it stayed dimmed.
- **Alt+F4 (or Alt+Q) always closes the port**, and so does closing the window: the game is asked to quit and, if
  it does not within two seconds, the port stops itself. A stuck screen no longer leaves logging off Windows as
  the only way out.
- **Alt+Enter switches fullscreen and window**, and **Options > Window** (`fullscreen=1`/`0`) picks what the port
  starts in. Fullscreen is a borderless desktop window, so the desktop mode never changes; before, the window was
  1280x720 whatever `resolution=` said, which scaled 1080p back down into 720p. Alt+Enter keeps its answer in
  `sh3.ini`.
- **The Windows Options screen fits again.** Its rows began at y=190 in 56 px steps with 36 px text, so the
  twelfth row was at 806 on a 720 px canvas: Install a mod and Back were drawn off-screen, invisible even while
  selected. 30 px text in 42 px steps from 150 fits all thirteen rows.
- The launcher's on-screen hints name the keys that work - `Enter: select`, `Esc: back` - instead of the pad's A
  and B, and the warning screen says "Press Enter or A". Keyboard and pad still both work.
- Tested: `build/modes_test.c` passes (sixteen modes, the current one first, no repeats, the DEVMODE written and
  read back, bad sizes refused), and `build/wcheck.sh` compiles 26 units and links. In the launcher with scripted
  keys, `fullscreen=0` logged `window: windowed` at start, and the new Window row switched it and wrote
  `fullscreen=1` to `sh3.ini`. Not tested in the game itself: there are no game files here, so the Options screen
  returning is checked in the host layer (the list it is given, the message it waits for), not on screen.


## 1.11.2 - the whole mod list, and a key that does not need a restart

- **The list is the game's whole catalogue again**, not the ten newest: it comes from Nexus's v2 GraphQL API
  (`mods(filter: { gameDomainName: { value: "silenthill3" } }, sort: { endorsements: { direction: DESC } })`),
  which answered 76 mods for Silent Hill 3, most endorsed first. `latest_added.json` - the 1.11.1 stopgap - only
  carries ten.
- **`sh3.ini` is read again whenever the Mods screen opens**, so a key added while the launcher is running takes
  effect the next time the screen opens; a different key throws away the list that was already fetched. The hint
  now says that instead of leaving people to guess whether it needs a restart.
- POST is now part of the same WinHTTP helper as the GETs (`http_send`), which is what the GraphQL call needs.
- Tested live with a real key: 76 mods listed, sorted by endorsements, and the file picker and the Premium gate
  re-checked. In the launcher, with a key written into `sh3.ini` while it was running: the first open showed the
  hint, the second logged `mods: Nexus list: 76`, no restart. Not tested with a Premium account, so a real
  download-and-install is still only covered by the local stand-in from 1.9.0.

## 1.11.1 - the Mods list, against the API as it is now

- **Nexus retired `/v1/games/{game}/mods.json`** and it answers 404, so the Mods screen's right column never
  loaded. It now asks `latest_added.json`, which still lists a game's mods newest first with the id, name and
  author the screen shows (ten of them for Silent Hill 3).
- **A mod's files are read from the `files` array.** `files.json` answers `{"files":[...],"file_updates":[...]}`,
  and the picker walked the whole body as one object, so it only ever looked at the first file in the list; it
  now finds the newest MAIN `.zip` among all of them.
- **The launcher reads `nexus_key=` itself.** It used to be read only when the game started, which is after the
  launcher has gone, so the Mods screen said "Add your own API key" however correct the key in `sh3.ini` was:
  only `SH3_NEXUS_KEY` in the environment worked. The launcher now parses it with the other settings, keeps it
  when it switches game folders, and logs the list it got (`mods: Nexus list: 10`).
- Tested against the live API with a real key: the account and its Premium flag are read, the newest ten Silent
  Hill 3 mods are listed, and a mod's file list parses down to its MAIN zip; the download then stops at the
  Premium gate with that explanation, which is what a free key should get. The shipped launcher was then driven
  from its own folder with the key in `sh3.ini` and no environment variable, and listed the ten mods. Not tested
  with a Premium account, so the download-and-install path itself is still only covered by the local stand-in
  from 1.9.0.

## 1.11.0 - check for updates, and install them

- **The launcher updates itself from this repository's releases.** It asks `api.github.com` for the newest
  release of `phoenixd123/sh3-pc` (no key, no account), compares its tag with the version it was built as, and
  when there is a newer one it opens an **Updates** screen at start-up: A downloads the release's
  `-win64.zip`, puts its `sh3-pc-launcher.exe`, `SDL2.dll` and `README.txt` beside the launcher and starts the
  launcher again; B plays the version you have. `sh3.ini`, `sh3-pc.ini`, `savedata/` and `mods/` are not touched.
- **Check for updates** is a menu row too, for asking by hand; it shows the release's name and size, and the
  reason when the check cannot be made (no connection, GitHub rate limiting, no release yet).
- **Options > Auto update** (`autoupdate=1`/`0`) turns the start-up check off. The check runs on its own thread,
  while the warning screen is up, so it never holds the menu.
- Windows locks a running `.exe` and the DLLs it has loaded, so the files are replaced by a one-shot script that
  waits for this process to end, copies them in (retrying while the lock is held), and starts the launcher again.
- New files `src/d3d8/updater.c|h` (WinHTTP + miniz, linked against `winhttp`), and `PORT_VERSION` in
  `CMakeLists.txt` as the version the check compares with and the NACP is stamped from.
- Tested against a local stand-in for the GitHub API (`build/mock_update.py`): the version comparison (1.11.0
  newer than 1.10.1, 1.9.0 not newer than 1.10.0, a leading `v` ignored), the newest release found with its
  win64 zip (not the other assets), the download, and the staging step - the release's two files unpacked flat,
  a nested entry skipped, and the script naming the launcher's own folder. In the launcher itself, with scripted
  keys: **Check for updates** down the menu ran the check and A staged `v9.9.9` and exited for the restart; with
  `autoupdate=1` the same happened without touching the menu; when the newest release is this build (1.11.0) the
  screen said so and B went back; and from a build named `sh3.exe` A installs nothing. The script was not allowed
  to run in these tests (`SH3_UPDATE_DRYRUN=1`), so no real file was replaced here, and nothing was tried against
  the live GitHub API or on a Deck.

## 1.10.1 - the camera's distances, in game

- **Alt + arrows / Page Up / Page Down** while `camera=` is on move the eye a step at a time (Shift for a
  bigger step) and log `cam_forward=`, `cam_right=` and `cam_up=` in the form to paste into `sh3.ini`. F2
  starts again from the presets.
- The keys are kept from the guest while Alt is held in a camera mode, as the freecam's own keys are.
- Tested: the launcher's **Camera** row walked with scripted keys now that the "Press A" screen is passed
  (`SH3_LAUNCHER=1`, `SH3_KEYS`): `filter=0` in `sh3.ini` became `filter=0` + `camera=ots`, and a second run
  from `camera=ots` wrote `camera=first`, and a third from `camera=first` wrote `camera=off`: the row cycles and
  the file is rewritten in place. (What held the keys up was not a Windows dialog but the launcher's own "Press A"
  warning screen, which swallows input until it is passed.) The nudge keys
  were not tried in game (no sh3.exe here); the shift math they feed is the same tested in 1.10.0.

## 1.10.0 - the camera: over the shoulder and first person

- **`camera=` and F2.** F2 cycles off, over the shoulder and first person in game; `camera=ots` or
  `camera=first` starts in one, and the launcher's Options has a **Camera** row for it. The game's view is
  shifted along its own axes as it is handed to the shaders, so the game's camera, collision, aiming and
  culling are untouched: it is a camera, not a game mode. `cam_forward=`, `cam_right=` and `cam_up=` set the
  distance instead of the preset's.
- New files `src/d3d8/camera.c|h`; `freecam_view_shift` in `src/d3d8/freecam_math.c` moves the eye of a view
  matrix.
- Tested: a shift moves the eye by exactly the distances asked for along the view's own axes and does not
  turn it, a zero shift changes nothing and a degenerate matrix is left alone; the launcher builds and links
  with the new Options row, whose values are the words the parser above reads. Not tested in game (no sh3.exe
  here) and the row was not walked on screen: the preset distances are starting points, and the camera is
  visual only.

## 1.9.0 - the Mods screen and Nexus Mods

- **Mods screen** (menu entry, or **M** anywhere in the launcher): installed mods on the left, the Nexus Mods list
  for Silent Hill 3 on the right. A downloads the selected mod's main file and installs it into `mods/` in the
  background; N opens the mod's page; R refreshes; B goes back.
- **Nexus API, not scraping**: the list and the download come from `api.nexusmods.com` with the player's own
  `nexus_key=` from sh3.ini. Automatic downloads are Premium-only in the API, so a free key is told that plainly
  and pointed at the page instead of being worked around.
- New files `src/d3d8/nexus.c|h` (WinHTTP + a small JSON reader), linked against `winhttp`.
- Tested against a local stand-in for the API: the list shows, a Premium account downloads and installs a mod
  into `mods/` with its `files/` layout intact, and a free account is refused with the Premium message and no
  files written. Not tested against the live API (no account here).

## 1.8.0 - Steam Deck (Proton)

- **Import without `tar.exe`.** A Proton prefix has no `tar.exe`, so Import (and mod zips) failed on the Deck.
  The archive is now unpacked by the launcher itself with miniz: entries stream to disk, `/` becomes `\`, and
  `..` paths are skipped. Windows still uses `tar.exe` when it has one; `SH3_NO_TAR=1` forces the built-in reader.
- **Install entry in the Proton prefix.** `wine_get_version` in `ntdll` is the test; under it the launcher writes
  `HKLM\SOFTWARE\WOW6432Node\KONAMI\SILENT HILL 3` and the 32-bit view directly instead of asking for
  administrator rights, which Proton does not have. Windows behaviour is unchanged.
- Controller navigation (A/B, D-pad, left stick, Start) was already in the launcher; the README now documents the
  Deck setup with it, and how to add the launcher to Steam with Proton.
- Tested on Windows: the built-in reader unpacks a 369 KB zip with nested folders to byte-identical files
  (300 KB deflate payload), finds `sh3.exe` with `data/`, and saves the folder; the `tar.exe` path still works.
  Not tested on a Deck or under Proton.

## 1.7.1 - the copy's registry entry

- **"The game is not installed properly".** That box is the game's own: it asks Windows where it was installed
  and stops when the answer is missing, which is what a copied install (a Full-Rip) has. Play now writes the
  entry for the folder it is about to start: HKCU directly (what the PC Fix reads) and, with the permission
  prompt, HKLM for the unpatched game. Declining leaves everything as it was.
- The keys are the installer's: `movie`, `sound`, `data`, `installdir` as `<folder>\`, `save` as
  `<folder>\savedata\`.

## 1.7.0 - switches

- **Widescreen is a toggle.** `widescreen=0` in `sh3.ini`, or **Options > Widescreen**, restores the original
  4:3 camera, the centered menus and the cutscene borders; `1` (the default) is ThirteenAG's fix.
- **Filters**, for the look of it: `filter=1` draws the frame through a CRT pass (scanlines, a warm tube, darker
  corners) and `filter=2` through a VHS pass (colour bleed, grain, a slow roll). **Options > Filter** sets it; the
  default is off, and a shader that fails to build leaves the plain blit alone.
- **Steam Deck notes** in the README: the Linux build is the one to use, and the release has no game code.

## 1.6.4 - Check this copy, and drops

- **Options > Check this copy** names what you picked and what to do with it: an installed copy (it offers to use
  it), a PlayStation 2 disc (it offers PCSX2), the PC installation disc (install it first), the Full-Rip `.zip`
  (it offers to import it), a mod archive, or something that is not Silent Hill 3.
- **The PS2 message opens pcsx2.net when PCSX2 is not installed**, instead of only naming the site.
- **Drag onto the launcher window**: a game folder, the game's `sh3.exe`, a disc image, the Full-Rip `.zip` or a
  mod `.zip` is recognised and used on the spot. Dropping onto the exe still works too.

## 1.6.3 - the launcher opens without a game

- **No more blank console.** The release is linked as a Windows program, so double-clicking it no longer opens a
  command prompt behind the launcher.
- **The launcher shows itself even with no game installed.** It used to ask for a folder first and exit when it
  could not find `sh3.exe`; now it opens the menu, and **Options** holds Import a .zip download, Game folder,
  Game disc or file and Mods.
- Play with no game folder says so and points at Options.

## 1.6.2 - cue sheets

- **A .cue with an absolute FILE path now works.** It used to have the cue's folder glued in front of the path,
  so the image was never found; the absolute path is used as it is.
- **A .cue whose .bin is missing says so**, naming the cue and the FILE line to check, instead of "that file is
  not part of Silent Hill 3". Both files have to be in the same folder.
- The Options row is now **Import a .zip download**: a disc image (.bin/.cue/.iso) goes through **Game disc or
  file**, where it is read and either handed to PCSX2 (PS2) or named as an installation disc (PC).

## 1.6.1 - Play hands over to the copy's own game

- **The launcher-only build can start the imported download.** Play used to say only that the recompiled code
  was missing. It now asks whether to start the copy's own `sh3.exe` in the game folder (the NoCD executable the
  Full-Rip ships), starts it there and exits; nothing is copied or replaced. A build made from your own copy
  still runs the port instead.
- **No accidental self-start.** If the "game" executable is this launcher, or a copy of it, Play says so
  instead of starting a loop.

## 1.6.0 - the download, imported

- **Options > Import the game download** takes the Full-Rip zip (a pre-installed copy with `sh3.exe` and
  `data/` inside), unpacks it beside itself and makes that folder the game. A 2.6 GB archive is unpacked by
  Windows' own `tar.exe` in its own console, so nothing is held in memory and the file list shows progress; a
  folder that is already unpacked is reused. Dropping the zip on the executable does the same.
- **A zip is still a mod** when it has no `sh3.exe` and `data/`: the same drop installs it into `mods/`, as
  before. The decision is made from the archive's own file list, without unpacking it.
- **Play in the launcher-only build says why it cannot start.** It used to drop into the crash handler; now it
  explains that the recompiled game code is what a build of your own copy adds.

## 1.5.0 - the PS2 disc, handed to PCSX2

- **A PS2 disc is no longer a dead end.** Picking one - in Options, by dropping it on the executable, or on the
  command line - still says that this port recompiles the 2003 PC release and cannot run MIPS code, but when
  PCSX2 is installed the same dialog offers to open the disc in it. A `.cue` hands over the `.bin` it names.
- **PCSX2 is found where it installs** (`%LOCALAPPDATA%\Programs\PCSX2`, `%ProgramFiles%\PCSX2`, then PATH) and
  started with the image as its argument. Without PCSX2 the dialog says where to get it, and nothing else changes.
- **The note under the Options row tells the truth.** It says "Opened in PCSX2" only when the emulator actually
  started, and otherwise says either that the disc was not opened or that PCSX2 is not installed.

## 1.4.0 - freecam

- **F1 detaches the camera and holds the game's clock.** The game keeps drawing, so the view moves smoothly
  while the world stands still: WASD and Q/E move, the mouse looks, Shift and Ctrl change the speed, and the
  wheel scales the field of view without touching near or far. F1 returns to the game where it stopped.
- **Frame stepping.** `,` and `.` advance the held clock one frame at a time, `[` and `]` ten, which is how a
  model is posed for a shot. Named animation keyframes are not exposed: their table is in model data the
  render layer does not read.
- **A freeze that cannot hang the game.** If nothing presents for 400 ms the port releases one frame and logs
  it, so a build that waits on its own frame limiter slows down instead of deadlocking.

## 1.3.0 - PS2 costume tooling, all local

- **`tools/ps2_outfits.py`** builds a mod from converted PS2 costume models: it appends them to copies of the
  player's own `data/chrpl.arc` and `data/arc.arc`, writes `mods/ps2-outfit-models/`, and can emit the `.zip`
  that **Options > Install a mod** takes. No models, paths or passwords are bundled.
- **`patches/*.patch`** applies build-time byte edits to `sh3.exe` before it is lifted (the outfit tables, the
  password lookup), each checked against the original bytes; `tools/patch_image.py` applies or checks one file
  on its own. The addresses and table shapes are in MODDING.md.

## 1.2.0 � mods, installed from the launcher

- **Install a mod, from the game.** Options has an **Install a mod** row that asks for a `.zip`, unpacks it into
  `mods/<archive name>/` and loads it straight away; dropping the archive on the executable does the same and starts
  the game. The archive's layout is worked out from what is inside: a `files/` folder or `mod.ini` as it stands, a
  single wrapper folder stripped, and loose game paths (`data/...`) wrapped in `files/`.
- **A ZIP reader in the port**, so none of this needs an unzip tool, a shell or a network: stored and deflated
  entries, and a refusal with the reason for a file that is not an archive, an archive with nothing in it, a path
  that would land outside the game folder, and a mod name that is already taken.
- **The credits roll names only this port's author.** The recompilation it stands on is credited in
  [CREDITS.md](CREDITS.md), which is where the licences require it.

## 1.1.1 � the launcher as a download, and a picker that takes files

- **Download the launcher.** The Windows launcher is attached to this release as a zip (`sh3-pc-launcher.exe`,
  `SDL2.dll`, `README.txt`), so it runs without a build. It is the launcher only: the recompiled game code is
  generated from the player's own `sh3.exe` and is not distributed here, and Play stops at the crash handler until
  that build exists ([docs/BUILD-WINDOWS.md](docs/BUILD-WINDOWS.md)).
- **Options picks a disc or a single file for real.** The previous try asked the shell's folder browser to show
  files (`BIF_BROWSEINCLUDEFILES`), which lists them but gives no dependable way to return one. **Game folder** is
  the plain folder browser again, and a new **Game disc or file** row opens the standard Windows open-file dialog
  for `sh3.exe` or a `.iso`/`.bin`/`.cue`/`.img` disc. Both rows resolve the path the same way the command line
  does, save it in `sh3-pc.ini` and reload `sh3.ini`, `mods/` and the menu sounds; a path that is not the game is
  refused with the same message and nothing changes.

## 1.1.0 � a launcher that finds the game, a real credit roll, F12 screenshots

- **The port asks for the game.** Started without an argument it opens the Windows folder picker, checks that
  `sh3.exe` and `data/` are in the folder and saves it in `sh3-pc.ini` beside its own executable; later launches go
  straight to the launcher. A path argument, `SH3_DIR` and "drop the executable in the game folder" still work, a
  folder that is not the game is refused with a message, and an `sh3.exe` of the wrong size is logged instead of
  crashing silently.
- **Options > Game folder, and a disc.** The launcher's Options screen shows the folder the game runs from. Its
  **Game folder** row picks another one with the Windows folder dialog, and a **Game disc or file** row opens the
  real open-file dialog for the game's own `sh3.exe` or a disc image (`.iso`, `.bin`, `.cue`). Whichever row is
  used, the path is resolved exactly as on the command line, saved in `sh3-pc.ini`, and `sh3.ini`, `mods/` and the
  menu sounds are reloaded from it without a restart. A path that is not the game is refused with the same message
  as at startup, and nothing changes.
- **Any path works, and a disc is named.** The path given to the launcher can be the game's folder, its own
  `sh3.exe`, or a disc. A disc is read as ISO 9660 (2048-byte `.iso` or a 2352-byte `.bin` rip, with or without a
  `.cue`): a `SYSTEM.CNF` boot record makes it the PlayStation 2 game, so the message says so and names the program
  it starts, and `sh3.exe`/`setup.exe` at the root makes it a PC installation disc. An ELF is read as far as its
  MIPS header. Nothing is guessed from the file extension, and nothing pretends the PS2 release can run here.
- **The credits are a credit roll**, not a card: letterspaced capitals, the names under the labels, scrolling out of
  and back into black in about 26 seconds, skippable with A.
- **F12** writes the presented frame to `screenshots/sh3-<date>-<time>.png`, at the game's resolution.
- Docs: what the 2003 release shipped on, what its copy protection did, why the recompiler needs the unprotected
  executable, and that the PS2 release is not a substitute.

## 1.0.0 — first full release

The port is feature-complete for what it set out to be: a Windows build of the recompiled game with mods, HD
texture packs and one-command settings. 1.0.0 is 0.1.0 with the naming settled and the documentation finished.

- **One name.** The port is credited as `phoenixd123` in the launcher, the splash, the README and the repo URLs.
- **Screenshots** of the launcher and the credits screen in the README, taken from a build of this tree.
- **`LICENSE`** is MIT, with the third-party licences spelled out in [CREDITS.md](CREDITS.md).

What 1.0 does *not* mean: that the game has been played through. Nothing past the first areas has been tested in
this fork, and no build has been run against a real copy of the game on the machine it was written on. The known
issues in [BUGS.md](BUGS.md) are unchanged and each one says what a fix needs.

## 0.1.0 — first release

The first public release of this project: sh3-nx, which was a Nintendo Switch port, becomes a PC port with mods.
Everything below was written for this release; the Switch history it came from is in the README and in
[CREDITS.md](CREDITS.md).

### Added

- **Windows (x86-64).** The recompiled code was already portable; the platform layer was not. `src/runtime/host.c`
  gained a Win32 thread backend with pause/resume, a 4 GB guest arena and vectored exception handling,
  `src/runtime/win_posix.c` supplies the locks, clocks and folder listing the runtime expects, and three PE-COFF
  assumptions were fixed (bridge tables registered by a CRT constructor instead of `__start_/__stop_`, the
  launcher's `.incbin` assets emitted as COFF sections, and the `WINAPI`/`APIENTRY` collision with the SDK).
  See [docs/BUILD-WINDOWS.md](docs/BUILD-WINDOWS.md).
- **Mod support.** `mods/<name>/files/...` replaces any file the game opens for reading; `mods/load_order.txt` and
  `mod.ini` (`name=`, `enabled=`, `priority=`) set the order. See [MODDING.md](MODDING.md).
- **HD texture packs.** `texdump=1` writes every texture the game uploads to `texdump/<key>.png`;
  `tools/make_hd_pack.py` upscales them into a pack. Textures are keyed by a hash of the pixels the game uploads,
  because the game reads `.tex` archives by offset and no filename reaches the renderer.
- **Anisotropic filtering** (`aniso=` in `sh3.ini`, default 8) and mip filtering for stages that asked for none,
  which is what keeps an HD texture sharp at grazing angles.
- **A credits screen** on first launch, and from the launcher menu, naming the port author, Konami and Team Silent,
  and the two upstream projects the running code comes from.
- `log=1` now writes `sh3.log` next to the executable on every platform, not just the Switch.

### Fixed

- The launcher's font dropped its last glyph: the atlas is 96 cells (ASCII 32-127) and the bounds stopped at 95,
  so `_` never printed.
- `mod.ini` `priority=` never applied: an ini parser reused one buffer for the path and the value, and every mod
  was given a unique sort key, so the priority tiebreak could not run.
- `GetFileAttributesA` ignored mods, so a size probe saw the game's copy of a file that a mod had replaced.

### Changed

- The project is **sh3-pc**: CMake project name, launcher title, NACP author, the Switch output (`sh3-pc.nro`) and
  its folder (`/switch/sh3-pc/`). The generated code and the game's behaviour are unchanged.

### Not in this release

- **No binary download.** The recompiler turns *your* `sh3.exe` into C, so a build is specific to the copy of the
  game you own; shipping one would ship the game's code. Build it with [docs/BUILD-WINDOWS.md](docs/BUILD-WINDOWS.md).
- The FMVs are still skipped, the black screen after the Office Building bathroom and the stretched logos and
  credits on a wide screen are still there: they need the game running to diagnose, and this machine never had it.
  [BUGS.md](BUGS.md) has the root-cause analysis and what each fix needs.
- Nothing past the first areas of the game has been played in this fork.
