#!/usr/bin/env bash
# The Android build's static checks, without the SDK or a device: the APK optimization knobs (release R8, native
# -O3/ThinLTO/--gc-sections, zipalign and apksigner in the release script), the manifest's OpenGL ES 3.0 feature,
# the OpenGL ES 3.0 renderer path (GLSL ES 3.00 headers, no desktop-only GL calls left in the renderer's common
# code, the ES-specific code present), and the game folder handling for Android.
set -u
cd "$(dirname "$0")/.." || exit 1
fail=0
ok() { printf 'ok: %s\n' "$1"; }
bad() { printf 'FAILED: %s\n' "$1"; fail=1; }
has() { grep -qF -- "$2" "$1" 2>/dev/null; }
hasnt() { ! grep -qF -- "$2" "$1" 2>/dev/null; }
check() { if has "$1" "$2"; then ok "$3"; else bad "$3 ($1 lacks: $2)"; fi; }
checknt() { if hasnt "$1" "$2"; then ok "$3"; else bad "$3 ($1 has: $2)"; fi; }

# Release APK: optimized and signed + aligned by the script.
check android/app/build.gradle "minifyEnabled true" "gradle release enables R8"
check android/app/build.gradle "shrinkResources false" "gradle release keeps resources"
check android/app/proguard-rules.pro "-keep class org.libsdl.app.**" "proguard keeps SDL's Java classes"
check android/app/proguard-rules.pro "-keep class org.phoenixd123.sh3pc.**" "proguard keeps the port's Java classes"
check android/app/src/main/AndroidManifest.xml 'android:glEsVersion="0x00030000"' "manifest requires OpenGL ES 3.0"
check CMakeLists.txt "-O3 -flto=thin -ffunction-sections -fdata-sections" "Android release builds with -O3 and ThinLTO"
check CMakeLists.txt "-flto=thin -Wl,--gc-sections -Wl,--exclude-libs,ALL" "Android release links with --gc-sections"
checknt CMakeLists.txt "set(LAUNCHER_ONLY ON)" "Android is not forced to the launcher-only build"
check tools/build-android.sh "zipalign" "release script aligns the APK"
check tools/build-android.sh "apksigner" "release script signs the APK"

# OpenGL ES 3.0 renderer: GLSL ES 3.00, ES screen blit, no desktop-only calls on Android.
check src/d3d8/d3d8_shader.c '"#version 300 es' "shaders build as GLSL ES 3.00 on Android"
check src/d3d8/d3d8_shader.c "clamp(p.z, 0.0, p.w)" "RHW depth clamped in the ES vertex shader"
check src/d3d8/d3d8_shader.c "p->nlights" "FFP vertex shader packs only enabled lights"
check src/d3d8/filter.c '"#version 300 es' "filter shaders build as GLSL ES 3.00 on Android"
check src/d3d8/present.c "void present_draw" "ES screen blit present"
check src/d3d8/d3d8.c "gl_context_open" "GLES 3.0 context open"
check src/d3d8/d3d8.c "SDL_GL_CONTEXT_PROFILE_ES" "context requests the ES profile"
check src/d3d8/d3d8.c "es_detect_caps()" "ES capabilities detected at device creation"
check src/d3d8/d3d8.c "present_draw(bb->tex" "game Present uses the ES blit on Android"
check src/d3d8/d3d8_res.c "dxt_decode" "DXT decoded on the CPU when S3TC is missing"
check src/d3d8/d3d8_shader.c "if (!p->key.light[i]) continue;" "FFP light upload packed like the shader's light list"
check src/runtime/rt_ini.c "rt_config_dir(dir, sizeof dir)" "Android sh3.ini stays in the port's folder"
if has src/d3d8/launcher.c "SDL_CreateRenderer"; then bad "launcher no longer uses SDL's renderer"; else ok "launcher uses the GL context"; fi
if has src/d3d8/launcher.c "SDL_GL_SwapWindow"; then ok "launcher swaps the GL window"; else bad "launcher swaps the GL window"; fi
check src/d3d8/launcher.c "o->cur > 0 ? o->cur - 1 : 0" "a swipe stops at the ends of an option row"

# What the game got, in the log: a report of the game running at 640x480 is traced with these lines.
check src/runtime/rt_core.c "game setup: sh3.ini %s: resolution=%ux%u" "game setup logs the settings the game gets"
check src/game/sh3.c "force_mode: the game asked for %ux%u at frame %d" "force_mode logs the mode it replaces"
check src/game/sh3.c "the game's own mode %ux%u at frame %d is not saved" "force_mode keeps the game's own start mode out of sh3.ini"
check src/runtime/rt_core.c "savedata/disp.ini names %ux%u, the game's own mode" "game setup reads the mode savedata/disp.ini names"
check src/d3d8/d3d8.c 'rt_log("Reset %ux%u"' "device reset logs its size"
check src/d3d8/launcher.c "launcher: sh3.ini: %s=%s" "Options logs each row it saves"
check src/d3d8/launcher.c "launcher: Play: starting the recompiled game from %s" "full-build Play logs the game folder"

# Android game folder and full-build Play path.
check src/runtime/rt_core.c "android_game_dir" "Android game folder under files/game"
check src/runtime/rt_core.c "rt_android_scan" "Android Game folder row rescans files/game"
check src/runtime/rt_core.c '#elif defined(__ANDROID__)' "full Android build opens the launcher with no folder"
check src/d3d8/launcher.c "rt_android_scan" "launcher Options > Game folder rescans on Android"
check src/d3d8/launcher.c "Put the game in Android/data/org.phoenixd123.sh3pc/files/game" "menu says where the game goes"

printf '\n'
if [ "$fail" = 0 ]; then echo "android_check: all passed"; else echo "android_check: FAILURES"; fi
exit "$fail"
