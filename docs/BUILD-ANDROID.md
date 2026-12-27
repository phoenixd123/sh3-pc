# Building for Android

The Android build wraps the same C sources in SDL2's `android-project` template. The port is compiled as
`libmain.so` (the SDLActivity entry point) with the port's Android scaffold in `android/` (activity, manifest,
Gradle build file, R8 rules). The launcher and the game's D3D8 renderer run on **OpenGL ES 3.0**: one GLES 3.0
context is made when the window opens (`gl_context_open` in `src/d3d8/d3d8.c`) and the launcher and the game share
it. The renderer's shaders (D3D8 shader cache, filter, the ES screen blit) are generated as GLSL ES 3.00; the
desktop-only GL calls are replaced on Android (no clip control: the vertex shaders flip y and map depth; no
`glDrawElementsBaseVertex`: base vertex moves the attribute offsets; no `glBlitFramebuffer` to the window: a
fullscreen triangle draws the frame; no `GL_UNSIGNED_SHORT_*_REV`, S3TC, BGRA, border clamp, mirror clamp or
anisotropy unless the driver's extensions have them: CPU fallbacks or the nearest core behaviour).

## Full build and launcher-only build

The Android build is not forced to the launcher only. `src/recomp/gen` decides, the same way as on PC:

- **With the recompiled game** (`tools/regen.sh` has filled `src/recomp/gen` from your own `sh3.exe`): the APK
  carries the full game. Play starts the recompiled game (this path compiles and links for Android but was not run
  on a device here).
- **With `src/recomp/gen` empty** (as in this repository and the release): `CMakeLists.txt` removes
  `src/game/sh3.c` and compiles `src/launcher_stubs.c` instead, so the APK is the launcher only. Play says so on the
  menu and in `sh3-pc.log`. Use `-DLAUNCHER_ONLY=ON` to force the launcher-only build even when gen has code.

## Release optimization

- **Native code** (`CMakeLists.txt`): non-Debug Android builds compile with `-O3 -flto=thin -ffunction-sections
  -fdata-sections` and link with `-flto=thin -Wl,--gc-sections -Wl,--exclude-libs,ALL` (after AGP's `-O2`, so the
  last `-O`, `-O3`, wins). AGP strips the release `.so`.
- **Java and resources** (`android/app/build.gradle`): the release build type sets `minifyEnabled true` (R8 with
  `proguard-android-optimize.txt` and `android/app/proguard-rules.pro`, which keeps SDL's Java classes and the
  port's) and `shrinkResources false`.
- **Packaging** (`tools/build-android.sh --release`): `zipalign -p 4` then `apksigner sign` with the Android debug
  keystore (`SH3_KEYSTORE`, default `~/.android/debug.keystore`; alias `SH3_KEY_ALIAS`, default `androiddebugkey`;
  passwords `SH3_KEYSTORE_PASS` / `SH3_KEY_PASS`, default `android`). Without the keystore or `apksigner` the APK
  stays unsigned and the script says so.

## What you need

| Step | Tools |
| --- | --- |
| Android SDK and NDK | Android Studio, or the command line tools with `platforms;android-34`, `build-tools;34.0.0`, `cmake;3.22.1` and `ndk;25.2.9519653` (the script pins this NDK version; set `SH3_NDK_VERSION` to build with another installed NDK) |
| JDK | 17 (Android Studio bundles one) |
| SDL2 source | SDL2 **2.30.9** source tree, from <https://github.com/libsdl-org/SDL/releases/tag/release-2.30.9> (set `SH3_SDL_SRC` to it, or put `SDL2-2.30.9` beside the repository or in `/tmp`) |

Set `ANDROID_HOME` (or `ANDROID_SDK_ROOT`) to the SDK folder. Then:

```sh
bash tools/build-android.sh              # debug APK (signed with the debug key, installable)
bash tools/build-android.sh --release    # optimized release APK, aligned and signed
SH3_ABI="arm64-v8a,armeabi-v7a" bash tools/build-android.sh
```

The script copies SDL2's `android-project` to `build/android-project`, overlays `android/`, copies SDL2's source
into `app/jni/SDL`, writes the `jni/CMakeLists.txt` that adds SDL2 and this repository, and runs Gradle. The APK is
written to `dist/sh3-pc-<version>-Android-<abi>.apk`. `SH3_ANDROID_PROJECT` puts the Gradle project somewhere else
(a short path helps on Windows, where CMake warns about object paths over 250 characters when the repository path
is long).

On Windows, run the script from Git Bash or MSYS2. It writes the repository path in the form Windows CMake reads,
and uses the JDK, SDK, CMake, Ninja and NDK that `JAVA_HOME` and `ANDROID_HOME` name. The release APK attached to
the v1.20.0 release is the launcher-only build (this repository has no gen code) signed with the Android debug key,
so it installs directly. That debug key was generated on the build machine and is not a private release key: a
release build made on another machine (or with another debug keystore) has a different key, so it cannot install as
an update over this APK (uninstall it first). The APK is for sideloading, not for a store.

## Where the files go on the device

- **The port's own files** (`sh3.ini`, `sh3-pc.ini`, `sh3-pc.log`, `port-credits`) go to the app's external
  storage folder: `Android/data/org.phoenixd123.sh3pc/files/recompdata` (shown as
  `/sdcard/Android/data/org.phoenixd123.sh3pc/files/recompdata` in file managers that can see it, or through USB
  with `adb`). `sh3.ini` is named by its full path there (`rt_ini_path`), so options picked before choosing a game
  folder are kept. `RECOMPLAUNCHER_DATA` still overrides the log place.
- **The game folder** (full build): `Android/data/org.phoenixd123.sh3pc/files/game`. Copy your copy of the game
  there so that `sh3.exe` and `data/` sit in it (a wrapper folder up to four folders below `game` is also found).
  The port checks that folder at start; when the folder is missing, the launcher opens and says where the game
  goes. **Options > Game folder** shows the folder in use and rescans `files/game` when tapped/swiped. The folder
  is made at first start when missing. Once the game folder is chosen the process works from it, so `screenshots/`,
  `savedata/` and `mods/` are created there (as on PC), while `sh3.ini` stays in `recompdata`. The manifest declares
  the old storage permissions only for older Android
  versions, where Android needs them for the app's own external folder (`WRITE_EXTERNAL_STORAGE` up to API 22,
  `READ_EXTERNAL_STORAGE` up to API 32); it asks for no other permission.

## Controls

- **Launcher**: swipes and taps on the touchscreen. Swipe up/down moves the selection; swipe left/right on an
  option row changes its value; a tap picks (**A**). The Android back button goes back (**B**). A gamepad also works.
- **Game**: the game's own keyboard and gamepad support is unchanged. **There are no on-screen game controls** —
  the game needs a gamepad (Bluetooth or USB) or a keyboard attached to the device. The launcher-only APK has no
  recompiled game code, and Android cannot run the copy's own `sh3.exe` (no Wine): **Play says so on the menu and
  in `sh3-pc.log`**.

## If the game runs at the original 640x480

The port's options (resolution, widescreen, filter, camera) come from `sh3.ini` in `.../files/recompdata` and the
wrappers in `src/game/sh3.c` force them on the game (the device create/reset `force_mode` pins the mode).

- **Options > Resolution on the launcher**: 4:3 640x480 is the row's last value and 720p its first. A left swipe
  on the default (720p) used to wrap straight to 640x480 - the original 4:3 look, with widescreen, the 16:9
  layout and the camera changes all off. Left and Right now stop at the ends of a row (a tap / Enter still moves on
  and wraps). Set the row back to 720p, 1080p or another 16:9 size.
- **The game's own display Options**: only a mode picked there changes `resolution=`, and it is written to
  `sh3.ini` (`force_mode: the game picked WxH at frame N`, then `resolution: WxH, saved to sh3.ini`). Picking
  640x480 there gives the original 4:3 look too. The game's own mode at start - the mode it creates the device
  with, and the `size=` of `savedata/disp.ini` (a copied disp.ini, the mode after a crash) - comes back through
  a device reset after the first frames and is **not** saved: the log says `force_mode: the game's own mode WxH
  at frame N is not saved: the port's WxH is used`, and `resolution=` stays as the launcher's Options set it.
  While no pick was taken in the run, a pick of exactly that mode is taken for the game's own mode and is not
  saved either: pick another mode first, or set that mode on the launcher's Resolution row.
- **The log** (`sh3-pc.log` in the same folder):
  - `game setup: sh3.ini <path>: resolution=WxH widescreen=N filter=N camera=N ...` (`rt_game_setup`, once before
    the game code starts) is what the game was given. `resolution=640x480` (or `widescreen=0`) there means the
    options are the original 4:3.
  - `CreateDevice WxH` is the device the recompiled game created; it must equal the `resolution=` in the `game
    setup` line. `force_mode: the game asked for WxH ... the port's WxH is used` right before it is the wrapper
    replacing the game's own mode. A `CreateDevice` at another size with no such line, or no `game setup:` line
    at all, means the APK's game code is not built from this tree: run `tools/regen.sh` and rebuild the APK.
  - `game setup: savedata/disp.ini names WxH, the game's own mode` is the `size=` in the game's own
    `savedata/disp.ini`, read before the game starts; a device reset to that size is not saved to `sh3.ini`.
  - `launcher: sh3.ini: <key>=<value>` is written whenever Options saves a changed row; no such line means nothing
    was changed in Options. `Reset WxH` is a device reset.
  - A launcher-only APK never starts the game: its menu note and log say `Android: launcher only, the game cannot
    start here`.

## What is verified and what is not

The Android build compiles on Windows (Git Bash, JDK 17, Android SDK with the tools above, NDK 25.2.9519653, SDL2
2.30.9, Gradle 8.1.1, AGP 8.1.1) and produces an arm64-v8a APK: package `org.phoenixd123.sh3pc`, version name
`1.20.0`, minSdk 19, targetSdk 34, holding `classes.dex`, `lib/arm64-v8a/libmain.so` (exports `SDL_main`) and
`lib/arm64-v8a/libSDL2.so`. `aapt2 dump badging` shows its package, SDK levels, label, landscape orientation and
the OpenGL ES 3.0 feature; `apksigner verify` accepts its signatures; `zipalign -c -p 4` passes; and the native
libraries are AArch64 ELF shared objects whose symbols the NDK linker resolved at link time (it fails on an
unresolved symbol).

**It has not been installed or run on a device or emulator.** In particular:

- Touch input in the launcher, the GLES presentation, the game folder under external storage and the window setup
  have not been tried on a device.
- **The game's OpenGL ES 3.0 renderer has not drawn a frame on a device.** It compiles and links for Android
  against the NDK's GLES 3.0 headers, both as the launcher-only library and with `src/recomp/gen` filled (link
  checked with a stub gen), but the shaders, the format conversions, the screen blit and the coordinate/depth
  mapping have not run on a phone's GPU.
- The full game APK (with real recompiled gen code) was not built or run here: there is no `sh3.exe` or `data/`
  in this tree. The release APK is the launcher-only build.

See [BUGS.md](../BUGS.md) for the state of the port in general.
