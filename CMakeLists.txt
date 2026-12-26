cmake_minimum_required(VERSION 3.20)
project(sh3pc C)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

# Who the port is by: the launcher's credits screen, the menu title and the NACP.
set(PORT_AUTHOR "phoenixd123" CACHE STRING "Name shown in the launcher's credits")
set(PORT_NAME "SH3-PC" CACHE STRING "Title shown in the launcher")
# The version the updater compares GitHub's newest release with.
set(PORT_VERSION "1.20.0" CACHE STRING "Version the launcher reports and updates from")

# Building the launcher without the recompiled game code: the release's launcher-only build, and the only build
# macOS can run (the game's renderer would need OpenGL 4.3; macOS offers 4.1). tools/regen.sh fills
# src/recomp/gen; this option ignores it.
option(LAUNCHER_ONLY "Build the launcher only, without the recompiled game code" OFF)

# Built and run on the same PC (tools/build-linux.sh --native, the default on CachyOS): the lifted game code runs
# on the CPU, so it is compiled for this machine (-O3 and the CPU's own instruction set). A build moved to
# another PC can stop with an illegal instruction: NATIVE=0 makes a portable build.
option(SH3_NATIVE "Build for this machine's CPU (-O3 -march=native -mtune=native)" OFF)
file(GLOB GEN CONFIGURE_DEPENDS src/recomp/gen/*.c)
if(LAUNCHER_ONLY)
  set(GEN "")
endif()
file(GLOB RT CONFIGURE_DEPENDS src/runtime/*.c src/win32/*.c src/d3d8/*.c src/game/*.c src/mods/*.c)
# miniz: the built-in zip reader (imports on the Deck, and the updater's unpacking).
file(GLOB MINIZ CONFIGURE_DEPENDS third_party/miniz/*.c)
if(NOT WIN32)
  # The Windows side of win_posix.h: SRW locks, condition variables and a dirent over the CRT.
  list(REMOVE_ITEM RT ${CMAKE_CURRENT_SOURCE_DIR}/src/runtime/win_posix.c)
endif()
set(LAUNCHER_STUBS "")
if(NOT GEN)
  # No recompiled game code: the launcher-only build, which is what the release is and what CI can build without a
  # copy of the game. Play then starts nothing and says so.
  if(LAUNCHER_ONLY)
    message(STATUS "LAUNCHER_ONLY is on: building the launcher only, without the game's recompiled code")
  else()
    message(STATUS "src/recomp/gen is empty: building the launcher only (run tools/regen.sh for the port itself)")
  endif()
  # src/game/sh3.c replaces game functions by address and calls their lifted originals: both are in gen.
  list(REMOVE_ITEM RT ${CMAKE_CURRENT_SOURCE_DIR}/src/game/sh3.c)
  set(LAUNCHER_STUBS src/launcher_stubs.c)
endif()

if(ANDROID)
  # Android: SDL2's android-project template loads this shared library as libmain.so and calls its SDL_main
  # entry point. SDL2 and OpenGL ES 3.0 (libGLESv3) come from the NDK and the SDL2 source tree in the same
  # CMake build (tools/build-android.sh).
  add_library(main SHARED ${GEN} ${RT} ${MINIZ} ${LAUNCHER_STUBS})
  set(SH3_TARGET main)
else()
  add_executable(sh3 ${GEN} ${RT} ${MINIZ} ${LAUNCHER_STUBS})
  set(SH3_TARGET sh3)
endif()

if(NOT GEN)
  target_compile_definitions(${SH3_TARGET} PRIVATE PORT_LAUNCHER_ONLY)
  # The register model header that rt.h includes; regen.sh normally writes it into src/recomp/gen.
  target_include_directories(${SH3_TARGET} PRIVATE third_party/xboxrecomp/templates/runtime)
endif()
target_include_directories(${SH3_TARGET} PRIVATE third_party/miniz)
target_include_directories(${SH3_TARGET} PRIVATE src/recomp/gen)
# Lifted code relies on wrapping arithmetic and type punning through guest memory.
target_compile_options(${SH3_TARGET} PRIVATE -fwrapv -fno-strict-aliasing)
if(SH3_NATIVE AND NOT WIN32 AND NOT APPLE AND NOT NINTENDO_SWITCH AND NOT ANDROID)
  # After the build type's -O2: the last -O on the command line wins. -fno-plt: SDL and libc calls without
  # the PLT. The generated code is compiled with these too: it is where the game's time goes.
  target_compile_options(${SH3_TARGET} PRIVATE -O3 -march=native -mtune=native -fno-plt)
endif()
if(ANDROID AND NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
  # Android release: -O3 and ThinLTO over the port and the recompiled game, and --gc-sections drops what the
  # linker finds unused. AGP's CMake toolchain passes -O2 for release, and the last -O on the command line wins.
  target_compile_options(${SH3_TARGET} PRIVATE -O3 -flto=thin -ffunction-sections -fdata-sections)
  target_link_options(${SH3_TARGET} PRIVATE -flto=thin -Wl,--gc-sections -Wl,--exclude-libs,ALL)
endif()
set_source_files_properties(${GEN} PROPERTIES COMPILE_OPTIONS "-w")
# The launcher's images are built into the binary (src/d3d8/launcher.c).
file(SHA1 ${CMAKE_CURRENT_SOURCE_DIR}/assets/splash.bmp SPLASH_SHA1)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS assets/splash.bmp)
set_source_files_properties(src/d3d8/launcher.c PROPERTIES COMPILE_DEFINITIONS
                            "SRC_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}\";SPLASH_SHA1=\"${SPLASH_SHA1}\";PORT_AUTHOR=\"${PORT_AUTHOR}\";PORT_NAME=\"${PORT_NAME}\";PORT_VERSION=\"${PORT_VERSION}\""
                            OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/splash.bmp;${CMAKE_CURRENT_SOURCE_DIR}/assets/logo.bmp;${CMAKE_CURRENT_SOURCE_DIR}/assets/font.bmp")

if(ANDROID)
  # Android: SDL2 is a target of the same CMake build and GL is OpenGL ES 3.0. The renderer's GLSL is built as
  # GLSL ES 3.00 (d3d8_shader.c, filter.c, present.c); the launcher and the game share the ES context.
  target_link_libraries(${SH3_TARGET} PRIVATE SDL2 GLESv3 m)
elseif(NINTENDO_SWITCH)
  # Built with the devkitPro toolchain (tools/build-switch.sh); OpenGL comes through EGL and mesa.
  target_include_directories(${SH3_TARGET} PRIVATE ${DEVKITPRO}/portlibs/switch/include)
  target_link_libraries(${SH3_TARGET} PRIVATE SDL2 EGL glapi drm_nouveau stdc++ pthread m)
  nx_generate_nacp(sh3.nacp NAME "Silent Hill 3" AUTHOR "${PORT_AUTHOR}" VERSION "${PORT_VERSION}")
  nx_create_nro(sh3 OUTPUT sh3-pc.nro NACP sh3.nacp NOICON)
elseif(WIN32)
  # Windows: mingw-w64 (MSYS2) or clang, with SDL2's mingw development package. The executable keeps main() and
  # its console for sh3.log, so SDL's WinMain wrapper (SDL2main) is not linked and SDL_MAIN_HANDLED is defined
  # (see rt_window_open). The import libraries are the ones SDL2 itself needs.
  find_package(SDL2 REQUIRED)
  target_compile_definitions(${SH3_TARGET} PRIVATE SDL_MAIN_HANDLED _CRT_SECURE_NO_WARNINGS)
  # rt.h defines WINAPI as its bridge macro, and windows.h defines it as __stdcall: the last one wins, on purpose.
  target_compile_options(${SH3_TARGET} PRIVATE -Wno-macro-redefined)
  target_link_libraries(${SH3_TARGET} PRIVATE SDL2::SDL2 m user32 gdi32 winmm imm32 ole32 oleaut32 version uuid advapi32
                        setupapi shell32 comdlg32 dinput8 winhttp)
elseif(APPLE)
  # macOS: Homebrew's SDL2 (brew install sdl2), with the system's OpenGL loaded at run time through SDL
  # (src/d3d8/gl.c). tools/make-macos-app.sh puts the SDL2 dylib in sh3-pc.app/Contents/Frameworks, so the rpath
  # looks there first. macOS has OpenGL 4.1 core at most: the launcher runs on it, the game's recompiled renderer
  # (4.3+) does not.
  list(APPEND CMAKE_PREFIX_PATH /opt/homebrew /opt/homebrew/opt/sdl2 /usr/local /usr/local/opt/sdl2)
  find_package(SDL2 CONFIG REQUIRED)
  target_link_libraries(${SH3_TARGET} PRIVATE SDL2::SDL2 m pthread)
  target_link_options(${SH3_TARGET} PRIVATE "-Wl,-rpath,@executable_path/../Frameworks")
  # SDL2::SDL2 adds include/SDL2 to the search path (so sources can say <SDL.h>); this tree says <SDL2/SDL.h>.
  get_target_property(SDL2_INCLUDES SDL2::SDL2 INTERFACE_INCLUDE_DIRECTORIES)
  foreach(d IN LISTS SDL2_INCLUDES)
    if(IS_DIRECTORY "${d}")
      get_filename_component(sdl2_parent "${d}" DIRECTORY)
      target_include_directories(${SH3_TARGET} PRIVATE "${sdl2_parent}")
    endif()
  endforeach()
else()
  # GL is loaded at run time through SDL (src/d3d8/gl.c), so nothing links libGL. libX11 is opened at run time
  # too (dlopen); ${CMAKE_DL_LIBS} is -ldl where glibc still needs it.
  find_package(SDL2 REQUIRED)
  target_link_libraries(${SH3_TARGET} PRIVATE SDL2::SDL2 m pthread ${CMAKE_DL_LIBS})
endif()

# Android leaves the SDK out too: the launcher-only APK has no RecompLauncher to report to, the empty calls are
# in rt_core.c, and its deep object paths pass CMake's 250-character limit when the repository path is long.
if(NOT NINTENDO_SWITCH AND NOT ANDROID)
  # Recomp Achievements: the SDK the game reports its events to (third_party/recomp_achievements).
  add_subdirectory(third_party/recomp_achievements/sdk EXCLUDE_FROM_ALL)
  target_link_libraries(${SH3_TARGET} PRIVATE rl_achievements)
endif()
