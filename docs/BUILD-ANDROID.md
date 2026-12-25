# Building for Android

The Android build wraps the same C sources in SDL2's `android-project` template. The port is compiled as
`libmain.so` (the SDLActivity entry point) with the port's Android scaffold in `android/` (activity, manifest,
Gradle build file). On Android the launcher draws its canvas through SDL's renderer and a streaming texture, so it
makes no OpenGL context and no GL call. The other C sources (the game's renderer and the Windows layer) compile
too: `src/d3d8/gl.h` has an `__ANDROID__` branch with the OpenGL ES 3.0 headers (libGLESv3) and no-op stand-ins
for the few desktop-only calls the renderer's code names. The game's renderer itself (OpenGL 4.3 core, GLSL 4.30)
is not ported to OpenGL ES.

What you need:

| Step | Tools |
| --- | --- |
| Android SDK and NDK | Android Studio, or the command line tools with `platforms;android-34`, `build-tools;34.0.0`, `cmake;3.22.1` and `ndk;25.2.9519653` (the script pins this NDK version; set `SH3_NDK_VERSION` to build with another installed NDK) |
| JDK | 17 (Android Studio bundles one) |
| SDL2 source | SDL2 **2.30.9** source tree, from <https://github.com/libsdl-org/SDL/releases/tag/release-2.30.9> (set `SH3_SDL_SRC` to it, or put `SDL2-2.30.9` beside the repository or in `/tmp`) |

The Android build is always the launcher-only build: CMake forces `LAUNCHER_ONLY` on for Android and ignores
`src/recomp/gen`, so a game copy does not change the APK.

Set `ANDROID_HOME` (or `ANDROID_SDK_ROOT`) to the SDK folder. Then:

```sh
bash tools/build-android.sh              # debug APK (signed with the debug key, installable)
bash tools/build-android.sh --release    # unsigned release APK at app/build/outputs/apk/release/
SH3_ABI="arm64-v8a,armeabi-v7a" bash tools/build-android.sh
```

The script copies SDL2's `android-project` to `build/android-project`, overlays `android/`, copies SDL2's source
into `app/jni/SDL`, writes the `jni/CMakeLists.txt` that adds SDL2 and this repository, and runs Gradle. The APK is
written to `dist/sh3-pc-<version>-Android-<abi>.apk`. A release APK from the script is unsigned; sign it with your
own keystore (`apksigner`) before installing it. `SH3_ANDROID_PROJECT` puts the Gradle project somewhere else
(a short path helps on Windows, where CMake warns about object paths over 250 characters when the repository path
is long).

On Windows, run the script from Git Bash or MSYS2. It writes the repository path in the form Windows CMake reads,
and uses the JDK, SDK, CMake, Ninja and NDK that `JAVA_HOME` and `ANDROID_HOME` name. The release APK attached to
the v1.19.5 release, `sh3-pc-1.19.5-Android-arm64-v8a.apk`, is the launcher-only build signed with the Android debug
key (as the debug build is), so it installs directly. That debug key was generated on the build machine and is not
a private release key: a debug build made on another machine has a different key, so it cannot install as an
update over this APK (uninstall it first). The APK is for sideloading, not for a store. It was made from
`bash tools/build-android.sh --release` with `zipalign -p 4` and `apksigner sign --ks ~/.android/debug.keystore
--ks-key-alias androiddebugkey` (the SDK's debug keystore).

## Where the files go on the device

- **The port's own files** (`sh3.ini`, `sh3-pc.ini`, `sh3-pc.log`, `port-credits`, `screenshots/`) go to the app's
  external storage folder: `Android/data/org.phoenixd123.sh3pc/files/recompdata` (shown as
  `/sdcard/Android/data/org.phoenixd123.sh3pc/files/recompdata` in file managers that can see it, or through USB
  with `adb`). That folder is also the working folder of the process: the port writes its files by relative name
  there. `RECOMPLAUNCHER_DATA` still overrides the log place.
- **The game folder**: this build is the launcher only. **Options > Game folder** says so on Android. The
  manifest declares the old storage permissions only for older Android versions, where Android needs them for the
  app's own external folder (`WRITE_EXTERNAL_STORAGE` up to API 22, `READ_EXTERNAL_STORAGE` up to API 32); it asks
  for no other permission.

## Controls

- **Launcher**: swipes and taps on the touchscreen. Swipe up/down moves the selection; swipe left/right on an
  option row changes its value; a tap picks (**A**). The Android back button goes back (**B**). A gamepad also works.
- **Game**: the game's own keyboard and gamepad support is unchanged. **There are no on-screen game controls** —
  the game needs a gamepad (Bluetooth or USB) or a keyboard attached to the device. On Android this build is the
  launcher only: it has no recompiled game code, and Android cannot run the copy's own `sh3.exe` (no Wine). **Play
  says so on the menu and in `sh3-pc.log`**.

## What is verified and what is not

The launcher-only Android build compiles on Windows (Git Bash, JDK 17, Android SDK with the tools above, NDK
25.2.9519653, SDL2 2.30.9, Gradle 8.1.1, AGP 8.1.1) and produces an arm64-v8a APK: package
`org.phoenixd123.sh3pc`, version name `1.19.5`, minSdk 19, targetSdk 34, holding `classes.dex`,
`lib/arm64-v8a/libmain.so` (exports `SDL_main`) and `lib/arm64-v8a/libSDL2.so`. `aapt2 dump badging` shows its
package, SDK levels, label and landscape orientation; `apksigner verify` accepts its v1, v2 and v3 signatures
(signer `CN=Android Debug`); `zipalign -c -p 4` passes; and the native libraries are AArch64 ELF shared
objects whose symbols the NDK linker resolved at link time (it fails on an unresolved symbol).

**It has not been installed or run on a device or emulator.** In particular:

- Touch input in the launcher, the SDL renderer presentation, the external storage folder and the window setup
  have not been tried on a device.
- The full port cannot be built for Android: the build forces the launcher-only build, because the game's
  renderer (OpenGL 4.3 core) is not available on Android. The release APK is the launcher-only build, so its Play
  button cannot start the game on Android.
- Only the `--release` path was run on the build machine; the default debug build was not tried.

See [BUGS.md](../BUGS.md) for the state of the port in general.
