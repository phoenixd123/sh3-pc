<div align=center>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/logo.png">
  <img src="docs/logo-dark.png" alt="Silent Hill 3" width="70%">
</picture>

</div>
<h1 align=center>Silent Hill 3 — PC (and Switch)</h1>

<p align=center><b>1.20.0</b> — ported to PC by <b>phoenixd123</b></p>

<p align=center><a href="https://discord.gg/Wae7g6Tffn"><img alt="Discord: news, ports and help"
src="https://img.shields.io/badge/Discord-join-5865F2?logo=discord&amp;logoColor=white"></a></p>

<p align=center><a href="https://recomplauncher.com"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a></p>

> [!NOTE]
> **On RecompLauncher.** Get it from [recomplauncher.com/game/sh3-pc](https://recomplauncher.com/game/sh3-pc):
> RecompLauncher installs the port, asks for your Silent Hill 3 folder once, and shows the port's settings on its
> game page. Every release carries its `recomplauncher.json`.

A native, statically recompiled port of the PC version of **Silent Hill 3**, for **Windows**, Linux and the
Nintendo Switch, plus the launcher for macOS and a launcher-only Android APK ([Android](#android)). It's not an emulator: the game's x86 executable is recompiled to C ahead of time, and that C is
compiled for the host. The Windows layer the game expects (Direct3D 8, DirectSound, DirectInput, kernel32...) is
reimplemented on top of SDL2 and OpenGL.

<p align=center><b><a href="https://github.com/phoenixd123/sh3-pc/releases/latest">Download the Windows launcher</a></b>
(no build needed). It is the launcher only: the game's code is recompiled from your own <code>sh3.exe</code>, so the full
game is built from your copy, not downloaded — see <a href="docs/BUILD-WINDOWS.md">docs/BUILD-WINDOWS.md</a>.</p>

This is a separate project that started from [sh3-nx](https://github.com/cutarev/sh3-nx) by cutarev, whose work is
most of what makes the game run at all: **who did what is in [CREDITS.md](CREDITS.md)**, and the state of every
known bug is in **[BUGS.md](BUGS.md)**.

> [!NOTE]
> No game files are included. You need your own copy of the PC game, and you build the executable yourself from
> it ([Building](#building)); the recompiler reads your `sh3.exe`.

## Screenshots

<div align="center">

| First launch | Credits | Christmas |
| --- | --- | --- |
| ![Warning screen](docs/launcher-splash.png) | ![Credits roll](docs/launcher-credits.png) | ![Christmas menu](docs/launcher-christmas.png) |

</div>

All three are the port running from a build of this tree: the warning screen every launch starts with, the credits
roll (on the first launch, and again from the menu), and the menu on December 24 and 25, with its snow and the
MERRY CHRISTMAS line (see Features).

**There are no gameplay screenshots here yet, because they cannot be made without the game.** Taking one is a
single key: press **F12** in game and the frame it was pressed on is written to `screenshots/sh3-<date>-<time>.png`
in the game folder, at the game's own resolution. That is what belongs in this table � nothing here is a mock-up or
a render of what the port might look like.

## Getting it running on Windows

1. **Your own game.** Silent Hill 3 for PC installed � the 2003 release, `sh3.exe` of 3,338,240 bytes (SHA-1
   `aa2aca6dba19bf510c9c2e92eefdc15e98266581`) and its `data/` folder (about 5 GB). Which executable that is, and
   why the retail disc on its own is not enough, is
   [the next section](#where-the-game-files-come-from).
2. **Download the launcher, and build the game once from your copy.** The
   [releases page](https://github.com/phoenixd123/sh3-pc/releases/latest) has
   `sh3-pc-<version>-Windows-x64.zip` (no build needed): unzip it and it holds `sh3-pc-launcher.exe`, `SDL2.dll`,
   `README.txt` and `recomplauncher.json`. It is the launcher only, with no game code. To play the game, build the
   port once from your copy: the recompiler turns your `sh3.exe` into C, so a build belongs to the copy of the game
   it was made from. MSYS2, SDL2 and CMake, about 15 minutes: [docs/BUILD-WINDOWS.md](docs/BUILD-WINDOWS.md).
3. **Start it.** `sh3-pc-launcher.exe` from the release zip, or `build/windows/sh3.exe` from your build, with
   `SDL2.dll` beside it. The first launch asks for the game folder with
   the usual Windows folder picker; pick the folder that holds `sh3.exe` and `data/`, and the port checks it and
   remembers it in `sh3-pc.ini` beside its own executable, so later launches go straight to the launcher. A path
   argument or `SH3_DIR` answers the question up front, and so does dropping the port's executable into the game
   folder. The path can be the folder, the game's own `sh3.exe`, or a disc: a file dropped on the port is read far
   enough to say what it is, so a PlayStation 2 image and a PC installation disc each come back named, with what to
   do instead; a PS2 image is offered to PCSX2 when the emulator is installed.
4. **Mods are optional**: a `mods/` folder beside the game, with HD texture packs in it ([MODDING.md](MODDING.md)).
5. **Screenshots**: **F12** in game writes `screenshots/sh3-<date>-<time>.png`.
6. **If Play ends at a small black window**, the 2003 game may be trying to switch to a display mode Windows does
   not list for the display: its `savedata/disp.ini` has `mode=fullscreen` and a `size=WxH`. Before Play the
   launcher checks that size and changes one that is not there to the desktop's mode; a game that hangs is ended
   with **Ctrl+Alt+End**. Each run writes `sh3-pc.log` in the launcher's settings folder (`{data}/logs/sh3-pc.log`
   under RecompLauncher): which `sh3.exe` Play started, the registry entry, the display mode found and how the
   game ended. If the black window stays, send that log.

## Where the game files come from

Silent Hill 3 for PC was never sold digitally. In 2003 it shipped on **five CDs in North America** and on **one
DVD in Europe**, installed about 5 GB into a folder you chose, and checked that the disc was in the drive every
time it started (SecuROM 4.85). The installer's **Movies** option is the FMVs: leave it checked, or `data/movie/`
stays empty.

None of that runs here. The port reads the executable as a file, recompiles its functions and supplies its own
Windows layer, so at run time there is **no disc check, no SecuROM, no installer and no optical drive**.

What it does need is the *unprotected* executable, which is why the size and SHA-1 above are pinned:

- the retail `sh3.exe` is wrapped � part of its code is encrypted in the file and only becomes the code the game
  executes after SecuROM's loader has decrypted it;
- a static recompiler translates the bytes in the file. Given the wrapped executable it translates the wrapper,
  not the game.

So the executable to point at is the one the game actually runs as � the same one the community's no-CD/fixed
executables are. Install from your disc (or a backup image of it), then use the executable that belongs to that
install. If `sh3.exe` is a different size the port says so in the log instead of pretending: a build made from a
different executable will crash, not run.

**The PlayStation 2 release cannot be used.** It is a MIPS binary with its own data formats and no Win32 layer to
reimplement; this port is a recompilation of the PC build, and doing the PS2 version would be a different project
from the ground up. Point the launcher at a PS2 image and it says exactly that, naming the program the disc boots
(`SLUS_206.22` on the NTSC disc), instead of failing silently. If PCSX2 is installed, the same dialog offers to
open the image there, which is how the PS2 release is played on a PC; a `.cue` hands over the `.bin` it names.

**A pre-installed rip is the quickest source.** **Options > Import the game download** takes the Full-Rip zip
that abandonware sites host, unpacks it beside itself (Windows' own `tar.exe`, in its own console) and makes the
folder inside that holds `sh3.exe` and `data/` the game; dropping the zip on the port does the same, and a zip
without `sh3.exe` is still treated as a mod. Importing is only the unpack: the game code still has to be
recompiled from that copy, as `docs/BUILD-WINDOWS.md` does, and the 2003 game is still Konami's. In the
launcher-only build, **Play** then offers to start that copy's own `sh3.exe` (the download's NoCD executable),
which is how the imported download runs without a recompiled build; a full build runs the port instead. That
copy is the 2003 executable, so its own Options screen can still hang on the display-mode list, and nothing the
launcher does can change that from outside the process: it stays running for as long as the game runs; on
Windows **Ctrl+Alt+End** ends it, which is the way out of a hung fullscreen window, and on Linux and macOS
`--stop` on the launcher does ([Linux and AppImage](#linux-and-appimage)). One cause of a 2003 game that starts
to a small black window and nothing else (the same small black window players report in
ThirteenAG/WidescreenFixesPack#1114) is a display mode it cannot set: its `savedata/disp.ini` names a fullscreen
size (`mode=fullscreen`, `size=1920x1080`) the display does not offer. Before Play on Windows the launcher checks
that size against the display modes Windows lists for the PC, changes one that is not there to the desktop's
mode, and the log says what it found. Every run keeps a log for reports, `sh3-pc.log` in the launcher's settings
folder (`{data}/logs/sh3-pc.log` under RecompLauncher). After any start that did not end
cleanly the 2003 game finds its `savedata/disp.ini` empty at the next start and resets to safe graphics ("A crash
occurred the last time the game was played. Using safe graphics options."), so the launcher keeps the last
non-empty `disp.ini` in its settings folder and puts it back before and after Play (an empty file with nothing
kept is removed, and a deleted file drops the kept copy). A build compiled from that copy has this port's Options
fix instead.

## Features

- **Native code**: every function of `sh3.exe` runs as native code for the machine you build it on — x86-64 on PC, ARM64 on the Switch. No emulator, no Wine.
- **Launcher**: it asks for the game folder once and remembers it, then Play and Options before the game; Options changes the resolution and the game threads in `sh3.ini`
  on the console, and on Windows its **Game folder** and **Game disc or file** rows point the port at another
  install: the folder browser takes the install folder, the open-file dialog takes `sh3.exe` or a disc image.
- **Merry Christmas**: on December 24 and 25 the launcher is in Christmas mode: snow falls over the warning
  screen, the menu and the credits roll, a **MERRY CHRISTMAS** line sits over the logo, and the credits roll ends
  with a greeting. Nothing in the game or in `sh3.ini` changes. `SH3_XMAS=0` (or `off`, `no`, `false`) turns it
  off on those days and `SH3_XMAS=1` (or `on`, `yes`, `true`) turns it on any day.
- **A window by default, fullscreen when asked**: it starts as a window at `resolution=`; **Alt+Enter**
  switches, and **Options > Window** (`fullscreen=1`/`0`) sets what it starts in. Fullscreen is the desktop
  without a border. **Alt+F4** closes it from any screen, which a hung menu no longer blocks: the game is asked
  to quit and stopped if it does not. The game's own Options screen is given sixteen display modes and the
  `WM_DISPLAYCHANGE` it waits for, so it comes back instead of staying dimmed, and picking one of those modes
  switches the port to it and keeps it in `sh3.ini`.
- **Mods in one click**: Options > **Install a mod** takes a `.zip`, unpacks it into `mods/` under the game folder
  and loads it without a restart; dropping the archive on the executable installs it and starts the game. The layout
  is worked out from the archive itself: a `files/` folder, a wrapper folder, or loose `data/...`.
- **Check for updates**: the launcher asks GitHub for this port's newest release and, when there is one, offers it
  when it starts; **Check for updates** in the menu asks by hand. A downloads it, puts the new launcher in place and
  starts it again ([Updates](#updates)). **Options > Auto update** turns the start-up check off.
- **Widescreen**, with a switch: 16:9 at 1280x720 by default, 1920x1080 for docked play, or the original 4:3
  (`widescreen=0` in `sh3.ini`, or Options > Widescreen). ThirteenAG's WidescreenFix, ported. The camera widens in gameplay, cutscenes keep their framing without the
  letterbox, and menus and HUD stay in a centered 4:3 area.
- **Controller**: SDL2 gamepad (Xbox, PlayStation, Nintendo and generic pads) in the launcher's menus and in the
  port's own recompiled game (built from your copy): left stick or D-pad moves, the right stick is the camera,
  X A B Y, LB/RB, analog LT/RT, Back/Start and the stick clicks. The sticks get a radial dead zone (drift around
  the center reads as 0) and the rest of the travel is stretched back to full scale, so the first movement is
  smooth and a diagonal push is no longer than a straight one (in the launcher's menus too); LT and RT count as
  pressed past about a third of the pull; pads hot-plug while playing and force feedback rumbles them. The
  Windows launcher-only release starts the copy's own 2003 `sh3.exe`, which reads the pad through Windows'
  DirectInput itself, so the shaping applies to a build from your own copy. Nintendo's layout (A confirms, B
  cancels), remappable in Options > Button Config.
- **Shader cache**: shaders are compiled once and kept on the SD card, so areas only stutter the first time.
- **Linux**: the port builds for x86-64 with `tools/build-linux.sh`, and `tools/make-appimage.sh` packs it into
  one file ([Linux and AppImage](#linux-and-appimage)); Windows x86-64 has its own page
  ([docs/BUILD-WINDOWS.md](docs/BUILD-WINDOWS.md)).
- **macOS**: the launcher builds for Apple Silicon with `tools/build-macos.sh`, and `tools/make-macos-app.sh` packs
  it into `sh3-pc.app` ([macOS](#macos)); **Play** starts the copy's own `sh3.exe` through Wine. The recompiled game
  itself does not build for macOS: its renderer needs OpenGL 4.3, and macOS offers 4.1.
- **Android**: `tools/build-android.sh` builds an arm64-v8a APK on SDL2's `android-project` with the scaffold in
  `android/` ([Android](#android), [docs/BUILD-ANDROID.md](docs/BUILD-ANDROID.md)). The launcher and the game's
  renderer run on OpenGL ES 3.0 (GLSL ES 3.00, one shared context); the launcher takes touch (swipes and taps)
  and the back button. With `src/recomp/gen` filled the APK carries the full game and looks for it in
  `Android/data/org.phoenixd123.sh3pc/files/game`; without it the APK is the launcher only and **Play cannot start
  the game** (as on the PC without the game code).
- **Mods**: a `mods/` folder next to the game, with loose-file overrides for any file the game reads and **HD
  texture packs** ([MODDING.md](MODDING.md)). No game content ships with them; a pack is built from your own copy
  with `tools/make_hd_pack.py`.
- **Freecam**: **F1** holds the game's clock and detaches the camera, with mouse and WASD movement, a
  wheel-driven field of view, and frame-by-frame stepping to pose a model ([Freecam](#freecam)).
- **PS2-exclusive costumes, from your own copy**: `tools/ps2_outfits.py` appends models you convert from your own
  PS2 disc to copies of `chrpl.arc` and `arc.arc` and writes them as a mod folder, and `patches/*.patch` carries
  the executable's outfit tables into the build ([MODDING.md](MODDING.md)). Nothing from the game ships here.
- **Anisotropic filtering** (`aniso=` in `sh3.ini`), which is also what keeps an HD texture sharp at grazing
  angles.

## What this fork adds to sh3-nx

- **macOS launcher.** The launcher builds on Apple Silicon and runs on OpenGL 4.1 core (the one GL 4.5 call it
  loads, `glClipControl`, is optional now); the port's own folder comes from `_NSGetExecutablePath`, Mach-O gets the
  bridge list Windows has, the folder dialog is `osascript` and Play runs the copy's own `sh3.exe` through Wine.
  See [macOS](#macos).
- **Android.** `tools/build-android.sh` builds an arm64-v8a APK on SDL2's `android-project` with the scaffold in
  `android/` (package `org.phoenixd123.sh3pc`): the D3D8 renderer is ported to OpenGL ES 3.0 (GLSL ES 3.00
  shaders, an ES screen blit, CPU fallbacks for formats and features the driver may lack) and the launcher shares
  its GLES 3.0 context, so the Android build carries the full recompiled game whenever `src/recomp/gen` has code
  and stays the launcher only when it is empty. The game folder is
  `Android/data/org.phoenixd123.sh3pc/files/game` (Options > Game folder rescans it), the port's files stay in
  `.../files/recompdata`. The release APK is optimized: `-O3`, ThinLTO, `--gc-sections`, R8, zipalign and apksigner
  in `tools/build-android.sh --release`. See [Android](#android).
- **Windows build.** The recompiled code is portable C, so the Switch's ARM64 build and the PC's x86-64 build run
  the same functions. What was missing was the platform layer: `src/runtime/host.c` now has a Win32 thread, arena,
  crash-handler and backtrace backend, `src/runtime/win_posix.c` supplies the locks, clock and folder listing, and
  three PE-COFF problems are fixed (`__start_/__stop_` bridge sections, the launcher's `.incbin` assets, and
  `WINAPI`/`APIENTRY` colliding with the SDK's macros). See [docs/BUILD-WINDOWS.md](docs/BUILD-WINDOWS.md).
- **Mods.** `mods/<name>/files/...` replaces any file the game opens for reading; `mods/<name>/textures/<key>.png`
  replaces a texture at its own resolution with a generated mip chain. `mods/load_order.txt` and `mod.ini`
  (`name=`, `enabled=`, `priority=`) control the order, first match wins.
- **Texture packs.** `texdump=1` (or `SH3_TEXDUMP`) writes every texture the game uploads as
  `texdump/<key>.png`; `tools/make_hd_pack.py` upscales them into a mod. Textures are keyed by a hash of the
  pixels the game uploads, because the game reads `.tex` archives by offset and no name reaches the renderer.
- **Anisotropic filtering** and mip filtering for stages that asked for none (`aniso=`, default 8, `1` = off): a
  texture with a single level samples exactly as before, an HD one keeps its detail.

Still open from the list below: the FMVs, the black screen after the Office Building bathroom, and the stretched
logos and credits. Those are unchanged here; the texture and mod work does not touch them.

## Upstream history

The releases below are sh3-nx's, kept for reference; each one is in this tree.

### v0.06

- **Launcher**: after a warning screen, Play and Options come before the game, with the game's own menu sounds.
  Options sets the resolution (720p, 1080p or the original 4:3) and the game threads, and writes them to `sh3.ini`
  (see [Settings](#settings)).
- Pause menu: the black box behind it is gone, so the game stays visible behind the menu text.
- Pause menu: Save and Load were greyed out when the game was paused during a fade-in (back from the save screen,
  after a load or a door) until the menu was reopened.
- Fixed large triangles drawn over the car windows in the cutscene after the Missionary fight
  ([#6](https://github.com/cutarev/sh3-nx/pull/6), by [Ligux01](https://github.com/Ligux01)): where two paths
  joined, the recompiler read the zero flag back from a register that had been overwritten since, so some
  triangles got the wrong winding. It now uses the saved flag, with regression tests in the lifter.

### v0.05

- ZL and ZR swapped to match sh2-nx: ZL is the search view, ZR readies the weapon (see [Controls](#controls)).

### v0.04

- Controls laid out as in sh2-nx: L / R strafe, ZL is the search view, ZR readies the weapon (see
  [Controls](#controls)).
- Fixed a crash breaking the white rubble wall with the silencer in the construction site (a callback that was
  only partly recompiled; nine others like it fixed too).

### v0.03

- Better crash logs: `sh3-crash.log` lists the last calls of the thread that crashed (they were mixed from every
  thread), and with `log=1` in `sh3.ini`, `sh3.log` names any file the game fails to open.
- Fixed a crash entering the area past the Hazel Street station stairs (a monster callback that was never
  recompiled; another one like it fixed too).

### v0.02

- Heather's hair in the real-time cutscenes was drawn as solid blocks
  ([#1](https://github.com/cutarev/sh3-nx/issues/1)): the alpha of the game's paletted (P8) textures was dropped
  when they were expanded for OpenGL. The palette's alpha is now honored, and palettes are handled as Direct3D 8
  does (numbers up to 65535, a texture expanded again when its palette changes).

### v0.01

The first release: from the title screen into the game, with New Game, the opening, gameplay, the pause menu,
inventory, options and Button Config.

Known issues:

- The FMVs (`data/movie/*.000`, played through DirectShow on PC) are skipped.
- After the cutscene in the Office Building bathroom the screen can stay black: press a button to continue.
- The Konami and KCET logos and the credits are stretched on a wide screen.
- Little tested past the first areas: if it crashes, `sh3-crash.log` next to the NRO says where (please attach it
  to an issue).

## How to install on the Switch

1. Install Silent Hill 3 on your PC. The port is built for the `sh3.exe` of 3,338,240 bytes, SHA-1
   `aa2aca6dba19bf510c9c2e92eefdc15e98266581`.
2. Copy to the SD card, with the card (or its folder) mounted on the PC:

   ```sh
   .venv/bin/python tools/make_sd.py /path/to/sd      # from a clone of this repository
   ```

   or by hand. Your `sh3-pc` folder should look like this:

   ```text
   /switch/sh3-pc/
     sh3-pc.nro       (the built NRO)
     sh3.exe          (from your PC install)
     data/            (from your PC install, about 5 GB)
     savedata/        (an empty folder: saves and settings go here)
     sh3.ini          (optional, see Settings)
   ```

3. Launch it from the homebrew menu in **title takeover** mode (hold **R** while starting an installed game). Not
   from the album: applet mode does not give homebrew enough memory.

Saves, settings and the shader cache are written next to the NRO.

> [!CAUTION]
> The first time you enter an area its shaders are compiled, so **it can stutter for a moment**. They are kept in
> `sh3-progs.bin` and later visits are smooth.

## Controls

<div align="center">

| Switch | Xbox (PC) | Action |
| --- | --- | --- |
| A | A | Action, confirm |
| B | B | Flashlight, cancel |
| Y | X | Dash |
| X | Y | Map |
| L / R | LB / RB | Strafe left / right |
| ZL | LT | Search view |
| ZR | RT | Ready weapon |
| + | Start | Inventory |
| − | Back | Pause, skip |
| Left stick, d-pad | Left stick, d-pad | Move |
| Right stick | Right stick | Camera |
| L stick click | LS | Supplies |
| R stick click | RS | Zoom |

</div>

Laid out as in sh2-nx; change them in Options > Button Config. A `savedata/key.ini` saved by an older version keeps
its old layout: delete it to get this one. With a keyboard on PC: W A S D and Q E
to move and turn, Space for action, Return / Escape to confirm / cancel. Alt+Enter switches fullscreen and a
window; Alt+F4 (or Alt+Q) closes the port from any screen.

## Freecam

**F1** in game detaches the camera from the game's own and holds the game's clock, so the frame stands still
while you move around it; **F1** again returns to the game. The scene is still drawn by the game every frame,
which is why the camera moves smoothly and the HUD and cutscene framing stay right.

| Key | Action |
| --- | --- |
| W A S D | move, along the way the camera looks |
| Q / E | down / up |
| Shift / Ctrl | four times faster / four times slower |
| mouse | look |
| wheel | field of view, 0.25x to 4x |
| `,` `.` | step the held clock back / forward one frame |
| `[` `]` | step ten frames |

Stepping is what poses a model: each step advances every animation by exactly one frame of the game's 30 Hz, so
a walk, an idle or a cutscene can be left on a chosen frame and photographed from any angle. It is frame by
frame rather than by named keyframes, because an animation's keyframe table lives in model data the render layer
never sees.

The clock is what stops, not the threads: the game keeps rendering, so nothing has to be suspended and the
window stays responsive. A game that waits for its clock before drawing the next frame is the one case that
would hang, so after 400 ms without a frame the port lets one frame through and says so in the log; there the
freeze becomes a slow advance instead of a deadlock.

It moves the render camera, not the game's: the game still culls what its own camera cannot see, so a view
pushed far from it can leave geometry out, and the near and far planes stay the game's.

## Camera

**F2** cycles the camera between off, an **over the shoulder** view and a **first person** view, and
`camera=ots` or `camera=first` in `sh3.ini` starts the game with one. The view is moved along the axes the
game's own camera looks along: the scene is drawn from a point closer to Heather, while collision, aiming,
the game's culling and the menus stay where the game put them, so this is a camera, not a new game mode.
An object between the game's camera and the moved eye is still drawn, because the game drew it.

| Mode | `camera=` | forward | right | up |
| --- | --- | --- | --- | --- |
| off | `off` (or `0`) | 0 | 0 | 0 |
| over the shoulder | `ots` (or `1`) | 1.10 | 0.45 | 0.10 |
| first person | `first` (or `2`) | 2.20 | 0.00 | 0.20 |

The distances are in the game's units, along the view's forward, right and up; `cam_forward=`, `cam_right=`
and `cam_up=` in `sh3.ini` replace the preset's, which is what to do when the camera sits inside Heather or
too far behind her for the area being played.

While a camera mode is on, **Alt** with the **arrow keys** and **Page Up / Page Down** move the eye a step at a
time (0.05; hold **Shift** for 0.25): Up / Down are forward, Left / Right are right, Page Up / Page Down are up.
Each step logs the three numbers in the form to paste, so a distance found by looking can go straight into
`sh3.ini`:

```
camera: sh3.ini  cam_forward=2.35  cam_right=0.45  cam_up=0.20
```

**F2** starts again from the presets and forgets the nudges; the first nudge after it continues from the
preset the mode was showing.

### The camera mod, for the copy's own game

The launcher-only build plays the copy's own `sh3.exe`, which has its own renderer: `camera=` cannot reach it.
For that game the launcher's **Options > Camera mod** stages [ZealotTormunds' Silent Hill 3 Camera
Mod](https://github.com/zealottormunds/sh3cammod), an over the shoulder (and first person) camera that works on
the retail executable:

1. Download the mod's `.rar` from its release page and unpack the files into `mods/camera-mod/` in the game
   folder. The row makes that folder the first time it is switched on.
2. Set **Options > Camera mod** to **Over the shoulder**. The files are copied beside `sh3.exe`, which is how the
   mod installs itself; anything they replace - a Steam006 fix's `d3d8.dll`, for one - is kept as
   `<name>.sh3-pc-backup` and listed in `camera-mod.staged`.
3. Play. **F2** turns the mod on and off in game, and **F1** while the game is paused opens its own settings,
   where its first person view is too.

Setting the row back to **Off** removes what was copied and puts the game's own files back, so the switch is
reversible. The mod is ZealotTormunds' work and is not part of this repository: none of it is downloaded by the
launcher or shipped with it, and the advice in its readme (2D controls, mono audio, realtime shadows off in first
person) applies as written there.

### Better graphics, today: the PC Fix and a texture pack

**Options > Graphics mod** stages two graphics downloads into the game folder, and puts the game's own files
back when it is turned off. Both are the player's own: nothing is downloaded or shipped here.

1. **Steam006's Silent Hill 3 PC Fix** (the fix the community uses for the retail game: widescreen, the FOV and
   cutscene fixes, 4:3 FMVs, the options-menu fix, higher shadow and depth-of-field resolution, anisotropic
   filtering, restored audio and more). Download it from
   [PCGamingWiki](https://community.pcgamingwiki.com/files/file/1331-silent-hill-3-pc-fix-by-steam006/) and drop
   the `.zip` on the launcher window: its files are unpacked into `mods/pc-fix/` in the game folder, with a folder
   the archive wraps them in (`PC_Fix_2.9/`) stripped. Unpacking them there by hand works too.
2. **A texture pack** for the PC release. Drop its `.zip` as well: its `data/` tree is unpacked into
   `mods/texture-pack/`, and a flat folder of `.arc` files is fine - those go to `data/`, where the game reads
   them. A `.7z` or `.rar` is not read here: unpack it with 7-Zip first, and the launcher says so if one is
   dropped. Dropping a newer download replaces the one before it rather than adding its files to the old ones.
3. Set **Options > Graphics mod** to **On**. The fix's files are copied beside `sh3.exe` and the pack's over the
   game's own in `data/`; anything replaced is kept as `<name>.sh3-pc-backup` and listed in
   `graphics-mod.staged`. **Off** deletes what was copied and restores those backups, so the switch is reversible.
   The row itself says what it found - `PC Fix + 14 textures`, or `PC Fix (no d3d8.dll)` - and adds
   `(2 not in data/)` when the pack has an `.arc` the game has no file of its own to replace, which means a pack
   for another version or one unpacked into the wrong shape.

The fix and the camera mod above are both a `d3d8.dll`, so only one can sit beside `sh3.exe`: turning one on
while the other is staged says to turn that one off first, instead of copying one over the other. A retail
`sh3.exe` loads the fix and the pack as the game starts, so Play after setting the row.

### Discord Rich Presence, for the copy's own game

**Options > Discord Rich Presence** stages [tenus69's Silent Hill 3 Discord Rich Presence
(SH3RichPresence)](https://github.com/tenus69/SH3RichPresence) beside `sh3.exe`, so Discord shows the game and
the area you are in while you play. The mod is the player's own download: nothing of it is in this repository,
and the launcher does not download it.

1. Get the mod's **ASI edition**, for the 2003 PC game: Nexus mod 85
   ([nexusmods.com/silenthill3/mods/85](https://www.nexusmods.com/silenthill3/mods/85)) or the
   [GitHub repository](https://github.com/tenus69/SH3RichPresence). It holds `SH3RichPresence.asi`, Ultimate ASI
   Loader's `dinput8.dll` (which makes `sh3.exe` load the `.asi`) and `discord-rpc.dll`.
2. Drop its `.zip` on the launcher window: it is unpacked into `mods/discord-rpc/` in the game folder, with a
   folder the archive wraps its files in stripped and the junk a Mac zip leaves skipped. Unpacking the files into
   `mods/discord-rpc/` by hand works too. A newer drop replaces the files from the one before it.
3. Set **Options > Discord Rich Presence** to **On**. The files are copied beside `sh3.exe`; anything they
   replace - a `dinput8.dll` from another ASI mod, for one - is kept as `<name>.sh3-pc-backup` and listed in
   `discord-rpc.staged`. The row itself says what `mods/discord-rpc/` holds: `SH3RichPresence.asi + dinput8.dll`,
   `SH3RichPresence.asi only` (no loader dll, so nothing loads), `dinput8.dll only` (no `.asi`) or
   `no SH3RichPresence.asi`. A folder without the `.asi` is refused rather than staged.
4. Play with the Discord desktop app running. The mod writes `SH3RichPresence.log` in the game folder.

**Off** deletes what was copied and puts the game's own files back, so the switch is reversible. It works with
**Play on Windows only**: SH3RichPresence runs inside the retail 32-bit `sh3.exe` that Play starts, and the
port's own recompiled game is 64-bit and never loads a 32-bit ASI. **Not tested with Discord or the real game**:
no copy of the mod, the game or Discord is here; the staging, the drop, the row and the setting are checked on a
fake game folder by `tests/rpc_mod_test.c` and `tests/discord_rpc_e2e.sh`.

## Silent Hill 3 Modernized

**Options > Silent Hill 3 Modernized** starts [Silent Hill 3
Modernized](https://www.dsogaming.com/videotrailer-news/silent-hill-3-fan-remaster-will-add-hd-textures-first-person-mode-path-tracing-new-combat-and-more/),
Lorean The Gamer's rebuild of the 2003 game on the Hallway Engine, the engine behind his PC port of P.T.: path
traced lighting, ray-traced shadows, reflections and bounce light, textures at up to four times the detail, up to
4K with DLSS, an over the shoulder and a first person camera, and reworked combat with free aiming - each of them
switchable back to the original.

It is a program of its own, not files that go beside `sh3.exe`, so nothing is staged for it and nothing about it is
downloaded or shipped here: unpack its build into `mods/sh3-modernized/` in the game folder, and the row starts the
`.exe` in there (the first by name), from that folder, behind the same watcher as **Play** - **Ctrl+Alt+End** ends
it if it stops answering. The row reads that folder every time the Options screen is drawn, so it says **Ready**
as soon as a build is there. There was no public build when this launcher was released, so **Not installed** is
what it says today, with a box naming the folder (which the row makes) - that is where the build goes, and then
the row starts it as it is.

## Settings

`sh3.ini`, next to the NRO (every line is optional); the launcher's Options screen sets `resolution` and `cores`:

| Setting | Effect |
| --- | --- |
| `resolution=1280x720` | the default; `1920x1080` for docked play, `2560x1440` (1440p), `3840x2160` (4K), `2560x1080` or `3440x1440` (ultrawide 21:9), `960x720` or `640x480` for the original 4:3; up to 7680x4320 in the file |
| `vsync=1` | on by default: the frame rate follows the display's refresh rate (60, 120, 144 FPS on a matching screen). `0` unlocks the frame rate |
| `fullscreen=0` | a window at `resolution=` (default); `1` is the desktop without a border. Alt+Enter switches in game, Options > Window sets it |
| `cores=1` | every game thread on one core, a fallback if the audio misbehaves |
| `log=1` | also write `sh3.log` next to the executable, for bug reports (off by default on the Switch, where it costs an SD card write per line). Crashes always go to `sh3-crash.log`. Every run on PC also writes `sh3-pc.log` in the launcher's settings folder (`{data}/logs/sh3-pc.log` under RecompLauncher) |
| `trace=1` | with `log=1`, log every Windows call the game makes (very slow) |
| `hd=1` | read HD texture packs from `mods/` (the default); `hd=0` uses the game's own textures |
| `aniso=8` | anisotropic filtering, 1-16 (default 8, `1` = off) |
| `widescreen=1` | the 16:9 framing (default); `0` restores the original 4:3 camera, menus and cutscene borders |
| `filter=0` | a look over the whole frame: `0` off, `1` CRT (scanlines, warm tube, darker corners), `2` VHS (colour bleed, grain, slow roll) |
| `texdump=1` | write every texture the game uploads to `texdump/`, for making a pack |
| `autoupdate=1` | the launcher checks GitHub for a newer release when it starts (default; `0` only answers **Check for updates** in the menu). Windows only |
| `cam_mod=1` | Windows: stages the camera mod from `mods/camera-mod/` beside `sh3.exe` (Options > Camera mod); `0` (default) puts the game's own files back |
| `gfx_mod=1` | Windows: stages Steam006's PC Fix and a texture pack from `mods/pc-fix/` and `mods/texture-pack/` (Options > Graphics mod); `0` (default) puts the game's own files back |
| `discord_rpc=1` | Windows: stages tenus69's SH3RichPresence (Discord Rich Presence) from `mods/discord-rpc/` beside `sh3.exe` (Options > Discord Rich Presence); `0` (default) puts the game's own files back. The port's own build ignores it |
| `stop_key=ctrl+alt+end` | Linux, Play: the key that ends the 2003 game if it stops answering; the launcher holds it grabbed on the X display while the game runs (Options > Stop key). The row has `ctrl+alt+end`, `ctrl+alt+home`, `ctrl+alt+f12`, `ctrl+alt+pause` and `off`; in the file any of `ctrl`, `alt`, `shift`, `super` plus `end`, `home`, `insert`, `delete`, `pause`, `esc`, `f1`-`f12`, `a`-`z` or `0`-`9` works (at least one of Ctrl, Alt or Super), and `off` turns it off. The port's own build ignores it |
| `skip_intro=1` | Linux, Play: on by default; `data/movie/op.000`, the 2003 game's opening movie, is emptied while Play runs and the original is put back after (Options > Skip intro). `0` plays the movie as the game wrote it. The port's own build ignores it |
| `runner=auto` | Linux, Play: which program starts the copy's own `sh3.exe`. `auto` is Wine when one is installed (Steam's Proton otherwise); `proton` tries Proton first, with Wine as the fallback (Options > Runner; `SH3_RUNNER=proton` in the environment does the same for one run, and `SH3_RUNNER=wine` keeps Wine first for one run whatever the file says). Wine is looked for on `PATH` and at `/opt/wine-cachyos/bin/wine` (CachyOS's `wine-cachyos-opt`); Proton in the Steam folder and in `/usr/share/steam/compatibilitytools.d` (CachyOS's `proton-cachyos-native` and `proton-cachyos-slr`; the launcher prefers the native one, which needs no Steam runtime). The port's own build ignores it |

The port keeps one file of its own beside its executable: `sh3-pc.ini`, holding `game=`, the folder the launcher
was pointed at. **Options > Game folder** picks it again with the Windows folder dialog, starting where it is now,
and **Options > Game disc or file** takes the game's own `sh3.exe` or a disc image through the open-file dialog;
anything that is not the game is refused with the same words the command line uses, and nothing is written. In game, **F12** writes `screenshots/sh3-<date>-<time>.png` next to `sh3.exe`.

### Mods

The launcher has a Mods screen: **Mods** in its menu, or press **M** anywhere in it. The left column is what is
installed from `mods/`; the right column is Silent Hill 3's mods from the official v2 GraphQL API
(`api.nexusmods.com/v2/graphql`), most endorsed first - nothing is scraped, which the site's terms forbid. The
v1 endpoint that used to list a game's mods was retired, and the newest-only list that stood in for it carried
ten; this asks for the whole game.

To see the list, put your own personal API key (nexusmods.com, **API Access**) into `sh3.ini`:

```ini
nexus_key=your-key-here
```

The key stays on your machine; it is not part of the repository, and `SH3_NEXUS_KEY` in the environment does the
same thing for a test run. `sh3.ini` is read again every time the Mods screen opens, so a key added while the
launcher is running is picked up without a restart.

- **A** downloads the selected mod's main file and installs it into `mods/`, in the background, with progress on
  the screen. This uses the API's download endpoint, which Nexus only allows for **Premium** accounts: a free key
  can list mods but gets 403 for the file. When that happens the launcher says so and offers the page instead.
- **N** opens the selected mod's page, which is the way to download it without Premium: download the file there,
  then drop the `.zip` on the launcher window and it is installed into `mods/` like any other mod.
- **R** asks Nexus for the list again, **B** goes back. A `.zip` dropped on the window works from any screen.

The same installer as before handles both routes: a zip is unpacked into `mods/<name>/`, its shape is worked out
(`files/`, or `mod.ini` as it stands), and the game picks it up on the next start.

### Updates

The launcher updates itself from this repository's releases. It asks `api.github.com` for the newest release of
`phoenixd123/sh3-pc` - no key and no account - and compares its tag with the version the launcher was built as.

- **At start-up**, when `autoupdate=1` (the default), the check runs in the background while the warning screen is
  up. A newer release opens the **Updates** screen once: **A** downloads and installs it, **B** plays this version.
- **Check for updates** in the menu asks again at any time and shows what it found, including the error when there
  is no connection.
- Installing downloads the release's `sh3-pc-<version>-Windows-x64.zip`, unpacks its `sh3-pc-launcher.exe`,
  `SDL2.dll`, `README.txt` and `recomplauncher.json` into `%TEMP%\sh3-pc-update`, and writes a small script that
  copies them beside the launcher once the process has ended - Windows locks a running `.exe` and its DLLs - then
  starts the launcher again. Only those files are written: `sh3.ini`, `sh3-pc.ini`, `savedata/` and `mods/` are
  left alone.
- **Under RecompLauncher** (`RECOMPLAUNCHER=1`) the self-update stays off: RecompLauncher installs each release
  itself, and **Check for updates** only says so.
- A build made from source (named `sh3.exe`) is told that it is updated by rebuilding, and the screen offers
  nothing to install: the release is the launcher, not a build of your copy.

For a test run, `SH3_UPDATE_API` points the check at another address (a local stand-in is in
`build/mock_update.py`) and `SH3_UPDATE_DRYRUN=1` writes the install script without starting it.

## Linux and AppImage

The port builds on Linux x86-64 from your own copy of the game, and the launcher is the same one Windows gets —
Resolution, Window, Game threads, Widescreen, Filter and Camera, plus **Game folder** to pick the install, with
the game's own menu sounds. Two commands:

```sh
bash tools/regen.sh          # once, from your own game/sh3.exe
tools/build-linux.sh         # -> build/linux/sh3
build/linux/sh3 "/path/to/Silent Hill 3"
```

`tools/build-linux.sh` needs CMake, Ninja, a C compiler and SDL2's development files, and says which one is
missing if it is.

**CachyOS**: `tools/build-linux.sh` reads `/etc/os-release` and, on CachyOS, builds the port for this PC's CPU
with `-O3 -march=native -mtune=native`. The game's recompiled code runs on the CPU, so this is where the speed
comes from: the compiler uses this CPU's own instructions (AVX2 and newer), the same way CachyOS builds its own
x86-64-v3 packages. The binary then runs on this PC only; `NATIVE=0` (or `--portable`) makes a portable build,
and `--native` asks for the same build on another distribution. Packages: `sudo pacman -S --needed base-devel
cmake ninja sdl2`, and Python 3 with `requirements.txt` for `tools/regen.sh`. For play through Wine or Proton:
`proton-cachyos-native` with **Options > Runner > Proton first** (Proton uses DXVK on Vulkan and NTSync), and
`vsync=0`, `filter=0` in `sh3.ini` for the most frames. **Not measured here**: there is no CachyOS machine in
front of this project.

**An AppImage** is one file that carries the port:

```sh
tools/build-linux.sh --appimage           # or: bash tools/make-appimage.sh
# -> dist/sh3-pc-1.20.0-Linux-x64.AppImage and dist/sh3-pc-1.20.0-Linux-x64.tar.gz
```

- The inside of an AppImage is read only, and the port writes its settings, saves and shader cache beside its own
  executable, so `AppRun` runs a copy of it from `~/.local/share/sh3-pc` (`SH3_HOME` moves it). That is also where
  `sh3-pc.ini` lives, so the game folder is remembered between runs. Under RecompLauncher the AppImage is unpacked
  into a plain folder and kept by the launcher: `AppRun` runs in place, copies nothing, and everything the port
  writes goes in `RECOMPLAUNCHER_DATA`.
- **The first run finds the game folder**: a copy unpacked beside the AppImage, or in the folder the AppImage
  (or `sh3`) was started from, up to four folders down, is used straight away. Otherwise the port opens the
  desktop's folder dialog (zenity, kdialog, yad, qarma or matedialog) when neither a folder argument nor a saved
  one is there. The port runs that dialog itself, so the AppImage, the `.tar.gz` and **Options > Game folder** all
  ask the same way. A picked folder that holds the game in a folder of its own (the wrapper an archive unpacked
  into), or spells it `SH3.EXE` or `DATA`, is accepted: Linux file systems tell letter case apart. A linked
  folder is followed, the dialog runs on the system's own libraries (the AppImage's bundled ones are kept out of
  its environment), a `file://` URI the dialog prints is decoded, and a folder that is refused says what it is
  missing (`sh3.exe`, `data/`, or both). With none of
  those dialogs installed, the port looks once in `~/Downloads`, `~/Desktop`, `~/Documents`, `~/Games` and the
  folder the 2003 installer makes under Wine, Steam's Proton and Lutris, and otherwise opens the launcher with no
  game; start it with the folder as its argument or set `SH3_DIR`
  (`SH3_DIR="/path/to/Silent Hill 3" ./sh3-pc-1.20.0-Linux-x64.AppImage`).
- **Play on Linux** starts the copy's own `sh3.exe` through Wine when one is installed (`wine`, `wine64` or
  `wine-stable` on `PATH`, or CachyOS's `/opt/wine-cachyos/bin/wine`), or through Steam's Proton when Wine is
  not there (the Steam folder, or a system-wide one such as CachyOS's `proton-cachyos-native` in
  `/usr/share/steam/compatibilitytools.d`). With neither installed it says so on screen and starts nothing. The
  log line `launcher: starting the copy's own ... with ...` names the program it used.
- **Options > Runner** (Linux, `runner=` in `sh3.ini`) picks the program: **Wine first** (the default) or
  **Proton first**, with the other as the fallback. This is the way to play under Proton on CachyOS when Wine is
  installed: `sudo pacman -S proton-cachyos-native`, then set Runner to Proton first. That is the host-native
  Proton-CachyOS build, the one for a program started outside Steam (the `-slr` package is built for Steam's
  Linux Runtime; the launcher still uses it when it is the only Proton there is). Proton brings DXVK (Direct3D
  8 through Vulkan) and NTSync. `SH3_RUNNER=proton` does the same as the row for one run; `SH3_RUNNER=wine`
  keeps Wine first for one run whatever the file says.
- **Performance defaults for the Wine run (Linux)**: before the copy's own `sh3.exe` starts, the launcher sets
  `WINEDEBUG=-all` (Wine's debug channels off: less checking and logging, as Wine's own performance notes
  suggest) and the threaded GL variables `mesa_glthread=true` (Mesa) and `__GL_THREADED_OPTIMIZATIONS=1`
  (NVIDIA's driver; ignored by Mesa and by Proton's DXVK), only where the player has not set the variable
  already. `WINEDEBUG` is left alone for Proton runs. The log line is `launcher: Linux performance defaults for
  this run: ...`. **Not measured here** with the real game: there is no Linux machine and no copy of the game in
  front of this project.
- **The stop key ends a hung Play without a restart (Linux)**: while the game runs the launcher holds the stop key
  grabbed on the X display (`XGrabKey`; on a Wayland desktop through XWayland, not tried here), so the combination
  reaches the launcher even while the hung game's window is in front: **Ctrl+Alt+End** by default. It ends the game's whole process group (SIGTERM,
  then SIGKILL after two seconds), the launcher puts `disp.ini` and the opening movie back, logs `launcher: stop
  key Ctrl+Alt+End pressed: ending the game` and exits 0. **Options > Stop key** changes it (Ctrl+Alt+Home,
  Ctrl+Alt+F12, Ctrl+Alt+Pause, Off; any combination can be written into `sh3.ini`, see Settings). The log says
  `launcher: stop key ... ends the game if it stops answering` when the key is held, or that another program
  holds the combination / the key is not on the keyboard / there is no X display, and the game then runs without
  it. Under X11, Wine's windows are X11 windows (a Wayland desktop runs them through XWayland, expected to work
  the same, not tried here), so the grab is expected to work while a Wine window has the focus; with no X display
  at all the key cannot be grabbed, and `--stop` from a terminal or a text console (below) still works.
- **Options > Skip intro (on by default on Linux) leaves the opening movie out of the run**: under Wine the 2003
  game stops at its warning screen ("Some parts of this game may be considered violent or cruel") when its
  DirectShow video player starts the opening movie `data/movie/op.000`, the same hang players reported on Windows
  with a broken codec pack. The known way past it is the game's own handling of an empty movie file (PCGamingWiki's
  "Silent Hill 3 intro skip" blanks the files). With the row On, before Play the launcher keeps the player's
  `data/movie/op.000` in its settings folder (`movie-<id>.000.keep`) and empties the game's file; after Play the
  original is copied back. A launcher killed, or a power cut, leaves the empty file and the kept copy: the next
  Play starts from the empty file and the original goes back after that run (or before it, with the row Off). Only
  `data/movie/op.000` is touched; the other movies are as they were. The log lines say `launcher: skip intro:
  data/movie/op.000 is empty for this run; the original is kept and put back after Play` and `launcher: skip
  intro: put the original data/movie/op.000 back`. `skip_intro=0` in `sh3.ini` turns it off and the movie plays as
  the game wrote it. **Whether the empty movie gets the 2003 game past its warning screen under Wine has not been
  tested here**: there is no Linux machine and no copy of the game in front of this project.
- **A hung Play can be stopped, and a stop keeps the game's settings**: the quickest way is the stop key above.
  The game also runs in a process group of its own; the launcher logs `launcher: game process id <n>` and keeps
  that group in `game.pid` in its settings folder while the game runs. From another terminal (the Super key opens
  the desktop's launcher) run `./sh3-pc-1.20.0-Linux-x64.AppImage --stop`, or `wineserver -k`, or end `sh3.exe`
  in the system monitor; closing the terminal the launcher was started from, or `kill <launcher>`, ends the game
  too. The 2003 `sh3.exe` empties `savedata/disp.ini` when it starts and writes it again only on a clean exit, and
  shows "A crash occurred the last time the game was played. Using safe graphics options." when it finds it empty
  after a crash, a forced stop or a power cut. The launcher keeps the last non-empty `disp.ini` in its settings
  folder (`disp-<id>.ini.keep`) and puts it back before and after Play, so a stopped game no longer resets what
  was chosen in the game's own Options screen. An empty `disp.ini` with no kept copy - the first Play after a stop
  with an older launcher - is removed before Play, so the game starts with its defaults instead of the crash
  message. Deleting `savedata/disp.ini` resets the game's display settings; the kept copy is dropped then. If the
  desktop itself stops answering under the frozen game, Ctrl+Alt+F3 opens a text console (Ctrl+Alt+F1 or F2 goes
  back): log in and run `pkill -9 sh3.exe` or `wineserver -k` there.
- **What Play does not do on Linux**: the warning screen ("Some parts of this game may be considered violent or
  cruel") and the safe-graphics message are the 2003 `sh3.exe`'s own screens. **Options > Resolution** and
  **Options > Window** change the port's own build, not that executable, whose settings live in its own Options
  screen. The 2003 game under Wine and Proton is known to crash, hang or show colour bars at its intro movie
  ([ValveSoftware/Proton#6810](https://github.com/ValveSoftware/Proton/issues/6810)), and the launcher cannot
  change what Wine's video playback does: with **Options > Skip intro** on the opening movie is not played, and
  the other movies (`data/movie/*.000`) still go through that player. Fixes other players reported for the movie
  under Wine: `winetricks amstream quartz lavfilters dsound directmusic` in the game's prefix (r/linux_gaming),
  GE-Proton 9-7, or Wine 7.x (lutris-fshack-7.2); Proton Experimental skipped the movie and Proton 8.0 showed
  colour bars on it. The launcher does not change the Wine prefix. The log now also says how long the game ran and
  how it ended: `launcher: the copy's own sh3.exe ran 42.0 s, then the stop key ended it`. To try Proton while
  Wine is installed, set **Options > Runner** to **Proton first** (or start the launcher with `SH3_RUNNER=proton`,
  `SH3_RUNNER=proton ./sh3-pc-1.20.0-Linux-x64.AppImage`): Proton is then tried first (Proton Experimental when
  several are there, and CachyOS's `proton-cachyos-native` from `/usr/share/steam/compatibilitytools.d`), with Wine
  as the fallback when there is none, and the log says `with Proton (...)`. For play on Linux that does not depend
  on Wine, build the port from your own copy (`bash tools/regen.sh`, `tools/build-linux.sh`).
- SDL2 from the build machine, with the helper libraries SDL2 links that a desktop can lack (libdecor, the X11
  extension libraries, libwayland-egl/cursor, libxkbcommon), is bundled into the AppImage;
  `LINUXDEPLOY=/path/to/linuxdeploy` lets linuxdeploy bundle the rest. `appimagetool` makes the file, and
  `--appdir-only` stops after `build/AppDir` for another packer. `recomplauncher.json` is packed at the root of
  the AppImage, and the same folder is packed as the `.tar.gz`.

**A Flatpak bundle** carries the same launcher-only Linux build:

```sh
flatpak install --user flathub org.freedesktop.Platform//23.08 org.freedesktop.Sdk//23.08
bash tools/make-flatpak.sh                 # -> dist/sh3-pc-1.20.0-Linux-x64.flatpak
```

The manifest is `flatpak/org.phoenixd123.sh3pc.yml` (runtime `org.freedesktop.Platform//23.08`, SDL2 2.30.9 built
from its release tarball, the launcher from this tree), with `flatpak/org.phoenixd123.sh3pc.desktop`, the
AppStream metainfo `flatpak/org.phoenixd123.sh3pc.metainfo.xml`, `assets/icon.png` and `recomplauncher.json`.
Building it needs `flatpak`, `flatpak-builder`, `eu-strip` from `elfutils` (Debian/Ubuntu: `sudo apt install
elfutils`) and that runtime and SDK. On CI's Ubuntu runner the AppImage job does this too: `tools/make-appimage.sh`
installs them, runs `tools/make-flatpak.sh` after packing the AppImage and puts the bundle into the tarball, so
the `linux-appimage` artifact's `sh3-pc-1.20.0-Linux-x64.tar.gz` carries it to the 1.20.0 release
(`sh3-pc-1.20.0-Linux-x64.flatpak`); a Flatpak failure there stops the job. The Flatpak also has its own GitHub
Actions workflow, `.github/workflows/flatpak.yml` (the same file as `flatpak/flatpak.yml`): it runs on every `v*`
tag and by hand (`workflow_dispatch`), installs the bundle, starts the launcher from the bundle under Xvfb as a
smoke test, and uploads the bundle as the `linux-flatpak` artifact. On a `v*` tag it also attaches the bundle to the
GitHub release for that tag (`sh3-pc-<version>-Linux-x64.flatpak`), replacing an older asset of the same name; if
the tag has no release yet, it creates a draft release with generated notes and the bundle, ready to edit and
publish. A manual run only uploads the artifact.

Install the bundle with `flatpak install --user sh3-pc-1.20.0-Linux-x64.flatpak` and start **Silent Hill 3** from
the menu, or pass the game folder the first time: `flatpak run org.phoenixd123.sh3pc --game "/path/to/Silent Hill
3"`. Inside the sandbox the launcher keeps its files in `~/.local/share/sh3-pc` (`sh3-pc.ini`, `sh3.ini`,
`sh3-pc.log`: `/app/bin` is read only), reads your home folder and mounted drives (`/media`, `/mnt`, `/run/media`)
and has the network, sound, Wayland or X11 and the gamepads. The desktop's folder dialog (zenity, kdialog) is not
in the sandbox, so give the folder as above (with none saved, the launcher still looks in `~/Downloads`,
`~/Desktop`, `~/Documents` and `~/Games`). Wine and Proton are on the host and not in the sandbox: **Play inside
the Flatpak says so and starts nothing; use the AppImage or the tarball for Play through Wine on Linux**, or
build the port from your own copy. The bundle is built on CI's runner; it was not installed or run here.

**The releases have a launcher AppImage**: `sh3-pc-1.20.0-Linux-x64.AppImage` (and the same folder as
`sh3-pc-1.20.0-Linux-x64.tar.gz`) on the
[releases page](https://github.com/phoenixd123/sh3-pc/releases), built from this tree on Ubuntu 22.04 by
[.github/workflows/appimage.yml](.github/workflows/appimage.yml), with SDL2 inside it so nothing has to be installed
first. It is the launcher only: the game's code is recompiled from your own `sh3.exe`, so Play starts the copy's
own `sh3.exe` through Wine or Proton, or says there is none. CI builds it, unpacks it and runs a smoke test on a
virtual display (`tests/linux_smoke.sh`: finding the game folder, remembering it, the same from inside the
AppImage, and Play through a stand-in Wine - `--stop` ending a stand-in game that hangs on the warning screen,
`savedata/disp.ini` restored after the stop, the stop key (Ctrl+Alt+End is grabbed; Ctrl+Alt+Home from `sh3.ini`
is sent the way a keyboard sends it and ends the game) and Options > Skip intro's empty `data/movie/op.000` put
back after the stop) with a stub `sh3.exe`; it has not been played with the real game or a real Wine, because
there is no Linux machine in front of this project and no game copy. Say how it went on the Discord.

## macOS

The release page has `sh3-pc-1.20.0-macOS-arm64.zip`: unzip it, and `sh3-pc.app` is the launcher, the same one
Windows and Linux get - Resolution, Window, Game threads, Widescreen, Filter and Camera, **Game folder**, Mods and
Credits, with the game's own menu sounds. It is the launcher only, like the other release files: the game's code is
recompiled from your own `sh3.exe`, and that renderer needs OpenGL 4.3 (`glClipControl`, GLSL 4.30) where macOS
offers 4.1 core, so a build from your own copy is not supported on macOS. **Play** starts the copy's own `sh3.exe`
through Wine instead.

1. Install Wine for macOS (`brew install --cask wine-stable`, or Wine Devel / Wine Staging); a `wine`, `wine64` or
   `wine-stable` on `PATH` is used too.
2. Unzip `sh3-pc-1.20.0-macOS-arm64.zip` and put `sh3-pc.app` where you like. The build is signed ad-hoc, not
   notarized: the first time, right-click the app and choose **Open**, or clear the quarantine flag with
   `xattr -dr com.apple.quarantine sh3-pc.app`.
3. Start it: a game folder beside `sh3-pc.app` is found without asking; otherwise the first run asks for the game
   folder with the system's own folder dialog (`osascript`), checks it (a wrapper folder around the install, and
   `SH3.EXE` or `DATA` in upper case, are accepted) and remembers it in
   `~/Library/Application Support/sh3-pc/sh3-pc.ini` (`SH3_HOME` moves the settings folder). A folder argument,
   `SH3_DIR` or `--game <folder>` answers up front; with no dialog to open, `~/Downloads`, `~/Desktop`,
   `~/Documents`, `~/Games` and Wine's folder are searched once. **Options > Game folder** asks again; a refused
   folder says whether `sh3.exe`, `data/` or both are missing.
4. **Play** writes the game's install entries into Wine (`reg add`) and starts `sh3.exe` from the game folder. With
   no Wine installed the launcher says so on screen and starts nothing. The launcher logs the game's process id;
   `sh3-pc.app/Contents/MacOS/sh3-pc --stop` ends a game that hangs, and the game's `savedata/disp.ini` is kept
   across a forced stop as on Linux.

To build it on a Mac: `brew install sdl2 cmake`, then

```sh
bash tools/build-macos.sh          # -> build/macos/sh3 (the launcher; -DLAUNCHER_ONLY=ON, no game code)
bash tools/make-macos-app.sh       # -> build/macos-app/sh3-pc.app and dist/sh3-pc-1.20.0-macOS-arm64.zip
```

`tools/make-macos-app.sh` copies SDL2's dylib into `Contents/Frameworks`, points the executable at it with
`install_name_tool`, signs the bundle ad-hoc and packs it with `ditto`. Homebrew's SDL2 is the sdl2-compat shim,
which loads SDL3 at run time, so `libSDL3.dylib` is put in `Contents/Frameworks` beside SDL2 too (without it the
app stops at a "Failed loading SDL3 library." dialog).
[.github/workflows/macos.yml](.github/workflows/macos.yml) builds, packs and smoke-tests it on a macOS runner
(`tests/macos_smoke.sh`: a stand-in `osascript` folder dialog, a saved folder, the search in `~/Downloads`, a
refused folder, a wrapper folder, the app bundle beside a game folder, and **Play** through a stand-in Wine). It has
not been tried with the real game or a real Wine on a Mac.

## Android

The release holds `sh3-pc-1.20.0-Android-arm64-v8a.apk` for arm64-v8a Android devices, built from the same tree
with `bash tools/build-android.sh --release` ([docs/BUILD-ANDROID.md](docs/BUILD-ANDROID.md)). The release build is
optimized: `-O3`, ThinLTO and `--gc-sections` for the native code, R8 for the Java side, zipaligned and signed with
the Android debug key (as the debug build is), so it installs directly; a release built with another key cannot
install as an update over it. The APK is for sideloading, not for a store.

The renderer is ported to **OpenGL ES 3.0**: the D3D8 shaders are generated as GLSL ES 3.00, the finished frame is
shown by a small ES shader instead of a desktop blit, and formats or features a driver lacks (16-bit packed
textures, S3TC, BGRA, border/mirror clamp, anisotropy) have CPU fallbacks. The launcher and the game share the one
GLES 3.0 context. The build is no longer forced to the launcher only: with your own recompiled game code in
`src/recomp/gen` (`tools/regen.sh`) the APK is the full game and Play starts the recompiled game (that build was
only link-checked here, not run on a device). **The release APK is the launcher only**, because this repository
has no recompiled game code: Play says so on the menu and in `sh3-pc.log`.

- **Game folder** (full build): `Android/data/org.phoenixd123.sh3pc/files/game`, holding `sh3.exe` and `data/`
  (a wrapper folder up to four folders below `game` is also found). The port checks it at start and opens the
  launcher when it is missing; **Options > Game folder** shows the folder in use and rescans it.
- **The port's own files** (`sh3.ini`, `sh3-pc.ini`, `sh3-pc.log`, credits marker):
  `Android/data/org.phoenixd123.sh3pc/files/recompdata`, which is also the working folder until a game folder is
  chosen. Once the game folder is set, the port works from it, so `screenshots/`, `savedata/` and `mods/` go there
  (as on PC); `sh3.ini` stays in `recompdata`.
- **Launcher controls**: touch (swipe up/down or left/right on an option row, tap to pick) and the Android back
  button; a gamepad also works. The game itself has its usual keyboard and gamepad support and **no on-screen game
  controls**.

**The APK has not been installed or run on a device or emulator.** Touch input, the GLES presentation, the ES 3.0
renderer and the game folder under external storage are untested on a phone. What was checked: the APK builds
(the launcher-only library and, with a stub gen, the full-build library both link against the NDK's GLES 3.0
headers), its package (`org.phoenixd123.sh3pc`), version name, SDK levels, contents, signatures and alignment, and
that its native libraries are AArch64 ELF files with every symbol resolved at link time.

**If the game runs at the original 640x480 with none of the port's options**, look at **Options > Resolution**
first: 4:3 640x480 is the row's last value and 720p its first, and a left swipe on the default used to wrap straight
to 640x480 - the original 4:3 look, with widescreen, the 16:9 layout and the camera changes all off. A swipe now
stops at the ends of a row (a tap still moves on and wraps); set the row back to 720p, 1080p or another 16:9 size.
A mode picked in the game's own display Options is taken too and written to `sh3.ini`; the game's own mode at
start (`savedata/disp.ini`'s `size=`, or its default) is not, so a reset to 640x480 at startup does not put
640x480 into `sh3.ini` (a first pick of exactly that mode is taken for the game's own mode too: pick another
mode first, or use the Resolution row). `sh3-pc.log` in
`Android/data/org.phoenixd123.sh3pc/files/recompdata` says what the game got: `game setup: sh3.ini <path>:
resolution=WxH widescreen=... filter=... camera=...` (the settings read back), `CreateDevice WxH` (the device the
recompiled game created, which must equal that resolution), `force_mode: ...` when the wrapper in `src/game/sh3.c`
replaces the mode the game asked for, and `launcher: sh3.ini: <key>=<value>` for a row changed in Options. A
launcher-only APK never starts the game; its log says `Play: this Android build is the launcher only`.

## RecompLauncher

Every release carries a `recomplauncher.json` (at the top of the Windows zip and inside the AppImage), so
[RecompLauncher](https://recomplauncher.com) can install the launcher, ask for your Silent Hill 3 folder once, and
show the port's settings on its game page. The port is listed in the RecompLauncher catalog at
[recomplauncher.com/game/sh3-pc](https://recomplauncher.com/game/sh3-pc).

- **Easy Setup** asks for the folder that holds `sh3.exe` and `data/`, and passes it to the launcher with
  `--game <folder>`.
- **Settings** on the game page: Resolution (720p to 4K and ultrawide 21:9), Window mode, V-Sync and frame rate,
  Game threads, Widescreen, Filter, Camera and Discord Rich Presence. They are written to `{data}/sh3.ini` in
  RecompLauncher's data folder (`RECOMPLAUNCHER_DATA`), the same file the launcher's Options screen edits when
  RecompLauncher runs it.
  Outside RecompLauncher the file is `sh3.ini` in the game folder. In the launcher-only release the copy's own
  `sh3.exe` ignores `sh3.ini`; they apply to a build made from your copy.
- **Saves** are `{data}/savedata` in RecompLauncher's data folder (`RECOMPLAUNCHER_DATA`). The copy's own
  `sh3.exe` keeps its saves in `savedata/` in the game folder, so the launcher copies the newer files there when
  the game ends, and copies files RecompLauncher restored or synced in back to the game folder before Play.
- **Recomp Achievements**: the port carries the events SDK (`third_party/recomp_achievements`, licence 1.0), tells
  RecompLauncher who it is, reports every presented frame, and fires its events from its own code. The current
  event is `first_save` (the first save file written to `savedata/` after the game starts). The full list is
  hosted by RecompLauncher and is not written yet; [docs/achievements.md](docs/achievements.md) explains the
  events the port fires and the starter list in [docs/achievements-list.json](docs/achievements-list.json).
  Outside RecompLauncher the SDK does nothing.
- **Logs** are `{data}/logs/sh3-pc.log` (`folders.logs` in `recomplauncher.json`), a new file each run: what Play
  started, whether Windows has the game's registry entry, the 2003 game's display mode from `savedata/disp.ini`
  and how the game ended (its exit code, or that the watcher ended it). RecompLauncher shows the newest `.log`
  there and sends it with a crash report.
- **The registry question** ("Write the entry for ... now?") is asked under RecompLauncher too: the copy's own
  `sh3.exe` stops on "The game is not installed properly" when Windows has no `Silent Hill 3` entry naming its
  folder, and RecompLauncher's data folder is not where the game was installed. A Windows permission prompt
  follows a Yes, as it does outside RecompLauncher; the log says whether the entry is there, was written or stays
  missing.
- **Under RecompLauncher** (`RECOMPLAUNCHER=1`) the launcher does not update itself: RecompLauncher installs each
  release. Everything the launcher writes goes in `RECOMPLAUNCHER_DATA`: `sh3-pc.ini` (the game folder), `sh3.ini`
  (the settings), `savedata/` (the saves) and `logs/sh3-pc.log` (the log), plus the first-launch credits marker.

### Features

| Feature | State |
| --- | --- |
| Widescreen | yes: the 16:9 framing (`widescreen=1`, default); `widescreen=0` is the original 4:3 framing |
| Ultrawide (21:9) | yes: `resolution=2560x1080` or `3440x1440`; the 2D layout and the widescreen framing follow the screen's aspect |
| 4K | yes: `resolution=3840x2160`; `resolution=` accepts up to 7680x4320 |
| 60 / 120 FPS and up | the frame rate follows the display's refresh rate with V-Sync on (`vsync=1`, default): 60, 120, 144 FPS on a matching screen |
| Unlocked frame rate | `vsync=0` in `sh3.ini`, or **Off (unlocked frame rate)** in RecompLauncher |
| Mod support | yes: `mods/` folder, the launcher's Mods screen and Nexus Mods downloads |
| Texture packs | yes: HD packs in `mods/`, `texdump=1` and `tools/make_hd_pack.py`; Options > Graphics mod stages Steam006's PC Fix and a pack |
| Controller support | yes: SDL2 gamepad (Xbox, PlayStation and generic pads) in the launcher's menus and in the port's own build; radial stick dead zone and rescale, analog LT/RT, A/B, D-pad, sticks, Start, rumble, hot-plug (the launch-ed retail `sh3.exe` reads the pad through Windows itself) |
| Discord Rich Presence | yes, Windows: Options > Discord Rich Presence stages tenus69's SH3RichPresence ASI (your own download) beside the retail `sh3.exe`; not loaded by the port's own recompiled build |
| Flatpak | yes: `sh3-pc-1.20.0-Linux-x64.flatpak`, built on CI's Ubuntu runner with `tools/make-flatpak.sh` (launcher only; Wine/Proton from the host are not in the sandbox) |
| Keyboard and mouse | yes: the game's own controls and the launcher's keys |
| Recomp Achievements | events SDK linked and reporting; one event so far (`first_save`), list hosted by RecompLauncher |
| HDR | **no**: the renderer is 8-bit OpenGL, and HDR output needs a 10-bit swapchain and tone mapping |
| DLSS or FSR | **no**: neither upscaler is in this renderer |
| Gyro aiming | **no**: controller motion sensors are not read |
| Cheats | **no**: no built-in cheats or cheat menu |
| Online play, local multiplayer, co-op, split-screen | not added: Silent Hill 3 is a single-player game |

The last rows are not hidden: they are not in the port, and the CHANGELOG's 1.18.0 entry says why.

## Building

You need the game (step 1 of [Getting it running on Windows](#getting-it-running-on-windows)): the code generator
reads `sh3.exe`, applies the
widescreen patches to it and recompiles it. Windows has its own page: [docs/BUILD-WINDOWS.md](docs/BUILD-WINDOWS.md).

Requirements: Python 3, CMake, Ninja, and for the Switch build podman (or a local devkitPro install with devkitA64,
libnx, switch-sdl2 and switch-mesa). For the Linux build, the SDL2 development files; for the macOS launcher,
Homebrew's SDL2 and CMake ([macOS](#macos)). For the Android launcher, JDK 17, the Android SDK and NDK, and the
SDL2 source tree ([docs/BUILD-ANDROID.md](docs/BUILD-ANDROID.md)).

```sh
git clone https://github.com/phoenixd123/sh3-pc && cd sh3-pc   # or your fork
python3 -m venv .venv && .venv/bin/pip install -r requirements.txt
ln -s "/path/to/Silent Hill 3" game     # the folder holding sh3.exe and data/
tools/regen.sh                          # recompiles game/sh3.exe into src/recomp/gen (~5 min)

tools/build-switch.sh                   # -> build/switch/sh3-pc.nro (devkitPro's container under podman)
tools/build-switch-local.sh             # the same with a local devkitPro install

cmake -S . -B build/linux -G Ninja && cmake --build build/linux    # Linux build
build/linux/sh3 game

bash tools/build-macos.sh               # macOS launcher only -> build/macos/sh3 (see macOS)
bash tools/build-android.sh             # Android launcher only -> dist/sh3-pc-<version>-Android-arm64-v8a.apk (see Android)
```

On Windows the same CMake build works with MSYS2's mingw-w64 toolchain and SDL2; the details, and what the
Windows layer does differently, are in [docs/BUILD-WINDOWS.md](docs/BUILD-WINDOWS.md).

### Tests

`tests/` holds the checks that need no game files, and one command runs all of them:

```sh
bash tests/run.sh    # builds the launcher with build/wcheck.sh, then: modes, ini, stop_key, mods, watchdog, menu and play
```

- `modes_test.c`: the display-mode list the game is offered.
- `ini_test.c`: `rt_ini_set` and `rt_ini_get` on a real `sh3.ini` (the file the port rewrites on the player's
  disk).
- `stopkey_test.c`: `stop_key=` in `sh3.ini`: the combinations taken (modifiers, keys, `off`, what is refused),
  the names the log and Options use, and the X11 keysym names the Linux launcher hands the X server.
- `watchdog_test.c`: the Ctrl+Alt+End watcher, using its own binary as the stub game.
- `play_e2e.sh`: the launcher's **Play** row end to end. `tests/stub_game.c` stands in for the copy's `sh3.exe` and
  empties `savedata/disp.ini` at start like the 2003 game, scripted keys walk the real menu, and the run passes
  only if Play starts the stub, the watcher registers, the kill lands, the launcher puts the display settings back
  in `disp.ini` and the launcher exits 0. Three more runs cover an empty `disp.ini` with a kept copy (put back
  before Play), an empty one with none (removed, so the game starts with its defaults) and a deleted one (the kept
  copy is dropped). Four more Windows runs cover RecompLauncher starting the launcher (`RECOMPLAUNCHER=1`,
  `RECOMPLAUNCHER_DATA`, `--game <folder>`) with the game's real `disp.ini` layout: the registry question is
  asked, the log is in `{data}/logs/sh3-pc.log` (`sh3-pc.log` beside the executable in the first run), and a
  fullscreen `size=` the display does not list (`SH3_DISPLAY_MODES` stands in for the display, `SH3_REGISTRY_STUB`
  for regedit) is changed to the desktop's mode; a listed fullscreen size and a window-mode size stay as they
  were; and a change to a size of the same length as the old one (3840x2160 to 1920x1080) is the one still there
  after a kill.
- `pad_test.c`: the gamepad stick shaping of `src/win32/pad_math.h`: drift around the center reads as 0, the
  first push past the dead zone does not jump, full travel reaches the ends of DirectInput's range, the result is
  symmetric and monotonic, and the dead zone is a circle (a diagonal push is dead at the same distance and no
  longer than a straight one).
- `rpc_mod_test.c`: **Discord Rich Presence** staging on a fake game folder - the `.asi`, loader and RPC dll
  beside `sh3.exe`, the backups (a `dinput8.dll` from another ASI mod comes back byte for byte), what the row
  reports for a folder with only the `.asi` or only the loader, and the refusal of a folder without
  `SH3RichPresence.asi`.
- `discord_rpc_e2e.sh`: the mod's `.zip` dropped on the real launcher window (unpacked into `mods/discord-rpc/`
  with its wrapper stripped), then the **Discord Rich Presence** row end to end through the real menu: eight
  Downs reach it, Right stages the mod, `discord_rpc=1` is saved, and a start with `discord_rpc=0` turns it back
  off and puts the game's own files back.
- `flatpak_check.sh`: the Flatpak manifest, desktop entry, AppStream metainfo, the AppImage job's Flatpak hook
  and the release scripts' version agree, without flatpak-builder.
- `gfx_mod_test.c`: **Graphics mod** staging on a fake game folder - the fix beside `sh3.exe`, the pack's `.arc`
  over the game's own in `data/`, the backups, and Off restoring them byte for byte. It also checks what the row
  reports it found, that a staged pack does not count its own copied `.arc` as the game's, that a fix without its
  `d3d8.dll` is flagged, and that a `.7z` is refused with the 7-Zip sentence.
- `graphics_mod_e2e.sh`: the **Graphics mod** row end to end through the real menu: seven Downs reach it, Right
  stages both downloads, and the run checks the files, `graphics-mod.staged` and `gfx_mod=1`.
- `gfx_import_e2e.sh`: the two downloads dropped on the real launcher window: the PC Fix inside a wrapper folder
  is unpacked into `mods/pc-fix/` with the wrapper stripped and the Mac junk skipped, the pack into
  `mods/texture-pack/`, and a `.7z` is refused in one sentence. The run then stages what was imported and checks
  the row's line, including the `.arc` the game has no copy of.
- `modernized_e2e.sh`: the **Silent Hill 3 Modernized** row end to end, with the same stub standing in for a
  Modernized build in `mods/sh3-modernized/`: fifteen Downs reach the row, Return starts that build from its own
  folder, and the run passes only if the launcher logs the start, the watcher ends it and the launcher exits 0.
- `xmas_e2e.sh`: Christmas mode on the real launcher: with `SH3_XMAS=1` the log names it, the menu frame has the
  green, red and gold MERRY CHRISTMAS line centred over the logo and snow in the empty left margin, and the frame
  differs from the plain menu; with `SH3_XMAS=0` the same run has no log line, no greeting and no snow.

- `linux_smoke.sh`: the Linux launcher on CI's Linux runner (Xvfb), the AppImage included, with stub game folders:
  the folder found, picked by the stand-in dialogs and remembered, a refused folder, `--stop` through the AppImage,
  and **Play** through a stand-in Wine whose game empties `disp.ini` and waits like the 2003 one at its warning
  screen - `--stop` ends it, a second run with `SH3_RUNNER=proton` uses a stand-in Steam Proton and ends with
  SIGTERM to the launcher, the launcher exits 0 each time, and the settings are back in `disp.ini`, restored
  before Play too when the run starts from an empty one. The stop key is checked too: Ctrl+Alt+End is grabbed on
  the X display, Ctrl+Alt+Home from `sh3.ini` is sent the way a keyboard sends it (`tests/x11_key.py`, the X test
  extension; skipped where that library is not installed) and ends the game, `stop_key=off` grabs nothing and an
  unknown value falls back to Ctrl+Alt+End. **Options > Skip intro** is checked against a stub
  `data/movie/op.000`: the game sees an empty file while Play runs and the original is back after the stop,
  `skip_intro=0` leaves the movie alone, and a launcher killed with `kill -9` leaves the original in the keep
  file for the next Play to put back. `runner = proton` in `sh3.ini` starts the stand-in Proton first, as
  `SH3_RUNNER=proton` does, `SH3_RUNNER=wine` keeps Wine first for that run, and the Wine run is given
  `WINEDEBUG=-all`, `mesa_glthread=true` and `__GL_THREADED_OPTIMIZATIONS=1` while the Proton run keeps
  `WINEDEBUG` unset.
- `macos_smoke.sh`: the macOS launcher on a Mac (CI's macOS runner), with a stand-in `osascript` folder dialog, a
  stand-in Wine and stub game folders: found, picked and remembered game folders, a refused folder, a wrapper
  folder, the app bundle beside a game folder, and **Play**.

Three environment variables exist for those runs: `SH3_CONFIRM=yes|no` answers every yes/no box without a dialog,
`SH3_REGISTRY_READY=1` stands in for the machine registry entry (writing it needs an administrator prompt), and
`SH3_WATCH_KILL_MS=ms` ends the started game after that many milliseconds.

### Steam Deck

The Deck plays Windows games through Proton, and this launcher is a Windows program, so **the release zip is the
Deck build**: no separate download. The AppImage is for native Linux, and the game it starts is a Windows
executable anyway, so Proton stays the way the game runs on a Deck.

1. In Desktop Mode, copy `sh3-pc-launcher-1.8.0-win64.zip` and your Full-Rip zip to the Deck, e.g.
   `~/Games/Silent Hill 3/`. Unzip the launcher there.
2. Steam -> **Games -> Add a Non-Steam Game** -> browse to `sh3-pc-launcher.exe`.
3. Right-click it -> **Properties -> Compatibility** -> force **Proton Experimental** (or Proton GE).
4. Launch it from Game Mode. **Options -> Import the download**, pick the Full-Rip zip, then **Play**.

Two things used to break under Proton and no longer do:

- **Importing the zip** needed Windows' `tar.exe`, which a Proton prefix does not have. The archive is now read by
  the launcher itself, so Import works on the Deck exactly as it does on Windows.
- **"The game is not installed properly"**: the install entry is written straight into the Proton prefix (its
  HKLM is the prefix's own registry), so there is no permission prompt and no manual `.reg` on the Deck.

Controls in the launcher: **A** picks, **B** goes back, the D-pad or left stick moves, **Start** also picks. The
window is 1280x720, so a 1280x800 Deck screen shows thin bars top and bottom. Widescreen and the CRT/VHS filters
are in Options; the fog settings behind the burning hallway belong to the game's own executable, not to a
launcher.

The release zip is still the **Windows launcher only** - it contains no game code, and neither does the AppImage.
The recompiled port in `src/` also builds natively on Linux (`cmake -S . -B build/linux -G Ninja`), but nothing here
has been run on a Deck or under Proton.

To make a mod, see [MODDING.md](MODDING.md).

## How it works

- **The game's code is translated, not emulated.** `tools/regen.sh` wraps the PE as an XBE for
  [xboxrecomp](https://github.com/sp00nznet/xboxrecomp) (patched for these ports), which turns every function into C.
  `tools/seeds.py` finds the functions only data refers to, `tools/fix_functions.py` repairs the ones the
  disassembler cut short, and `tools/observed_seeds.txt` lists those found at run time.
- **Widescreen.** ThirteenAG's fix patches the running game; here its code changes are byte patches applied to the
  exe before recompiling (`tools/patch_exe.py`, each site checked against the original bytes) and hand-written
  functions in `src/game/sh3.c`.
- **The Windows layer.** Direct3D 8 runs on OpenGL with the shaders translated to GLSL (`src/d3d8`), DirectSound is
  a software mixer on SDL audio, DirectInput goes through SDL, and kernel32, user32 and winmm are in `src/win32`.
  `src/runtime` holds the guest memory, threads and the Linux/Horizon/Windows layer.
- **Mods.** `src/mods` scans `mods/`, answers file opens with a mod's copy when one exists (the Win32 file bridge
  asks it before touching `data/`), and replaces an uploaded texture when a pack has its key. PNGs are read with
  stb_image; the key is an FNV-1a over the level-0 pixels, format and size (and the palette, for P8).

## Debugging aids (Linux)

| Variable | Effect |
| --- | --- |
| `SH3_KEYS="22:Return,30:Down+2"` | scripted key presses (seconds, key, optional hold); the window is hidden and the real keyboard ignored |
| `SH3_SHOW=1` | keep the window visible during a scripted run |
| `SH3_SHOT=dir`, `SH3_SHOT_EVERY=n` | dump frames as PPM (`tools/ppm2png.py`); in the launcher it keeps the latest screen in `menu.ppm` instead |
| `SH3_XMAS=1`, `SH3_XMAS=0` | Christmas mode in the launcher (snow and the MERRY CHRISTMAS line) on any day, or off on December 24 and 25; `on`, `yes`, `true` and `off`, `no`, `false` work too |
| `SH3_STATS=1` | frame rate and guest heap |
| `SH3_TRACE=1` | log every bridged Windows call |
| `SH3_PEEK=va,...` / `SH3_POKE=frame:va=value` | log guest dwords every 60 frames / write one |
| `SH3_COVER=frame` / `-frame` | with a tracing build (`TRACE=$PWD/build/disasm/functions.json tools/regen.sh --recomp-only`), log the functions that run after that frame |
| `SH3_ORACLE=va,n` | differential test of one function against Unicorn (`tools/oracle.py`) |

A build with `-DRECOMP_ABI_CHECK` logs every call that returns with `esp`, `ebx`, `esi` or `edi` changed, on the
Switch too (`log=1`). `tools/fuzz.py` checks the lifter's instruction semantics against Unicorn.

## Credits

The full list is [CREDITS.md](CREDITS.md). This port is by **phoenixd123**; it started from **sh3-nx by cutarev**,
and the rest of what it stands on — xboxrecomp, sh2-nx, ThirteenAG's widescreen fix, stb, devkitPro, SDL2, Mesa —
is credited there.

- **Konami and Team Silent**: creators of Silent Hill 3. This is an unofficial, fan-made port with no affiliation.
- **[WidescreenFixesPack](https://github.com/ThirteenAG/WidescreenFixesPack)** by ThirteenAG (MIT): the widescreen
  fix.
- **[sh2-nx](https://github.com/cutarev/sh2-nx)**: the runtime this port starts from.
- **[xboxrecomp](https://github.com/sp00nznet/xboxrecomp)** by sp00nznet: the x86 to C lifter.
- **nfsmw-nx**, the Need for Speed: Most Wanted Switch port, for the Horizon guest-memory technique.
- **[devkitPro](https://devkitpro.org) and [switchbrew](https://github.com/switchbrew/libnx)**, SDL2, Mesa.
- **[stb](https://github.com/nothings/stb)** (public domain): `stb_image` and `stb_image_write`, for the mod
  system's PNGs.

The port's Discord is **[discord.gg/Wae7g6Tffn](https://discord.gg/Wae7g6Tffn)**: news, the other ports and help
with a setup. The launcher's menu links it.

## Legal

Silent Hill is a trademark of Konami. This project is not affiliated with Konami. This repository contains no assets
or program code from the original game; users must provide their own copy. Running homebrew requires custom firmware.

The port's own code is MIT ([LICENSE](LICENSE)). `third_party/xboxrecomp` is LGPL-2.1 and keeps its own licence
there, and the widescreen patches come from ThirteenAG's MIT-licensed WidescreenFixesPack; nothing here grants any
right to the game itself.
