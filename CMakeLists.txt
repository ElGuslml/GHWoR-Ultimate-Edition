# GHWoRRecomp - static recompilation of Guitar Hero: Warriors of Rock (Xbox 360), built on the ReXGlue SDK, drawn by the SDK's Xenos
# emulation or by NativeXRenderer (native_x_renderer/, a submodule).
#
# The SDK is the thirdparty/rexglue-sdk git submodule: ElGuslml/rexglue-sdk, branch main: upstream's ReXGlue SDK 0.13 with
# the changes these projects need, one commit each (RECOMP.md there).

cmake_minimum_required(VERSION 3.25)
project(ghwor LANGUAGES C CXX)
# macOS: DiligentCore (NativeXRenderer) compiles Objective-C++ sources, a language CMake wants enabled in the top
# directory of every target that links them.
if(APPLE)
    enable_language(OBJC OBJCXX)
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Same CPU baseline as the official SDK builds (its win-amd64 preset): x86-64-v2, i.e. SSE4.2 and
# POPCNT on top of the SSSE3/SSE4.1 the SDK code requires. Not -march=native, so the binaries run on
# any x86-64-v2 CPU.
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$")
    add_compile_options(-march=x86-64-v2)
endif()

# macOS: the sources' paths (__FILE__ in DiligentCore's and FFmpeg's messages and asserts) relative to the repository
# in every target, the SDK's included: a player's copy names no folder of the machine that built it (its home folder,
# the user's name).
if(APPLE)
    add_compile_options("-ffile-prefix-map=${CMAKE_CURRENT_SOURCE_DIR}/=")
endif()

# Build the SDK from the submodule.
set(REXSDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/rexglue-sdk" CACHE PATH
    "Path to the rexglue-sdk source tree" FORCE)
if(NOT EXISTS "${REXSDK_DIR}/CMakeLists.txt")
    message(FATAL_ERROR
        "The ReXGlue SDK submodule (${REXSDK_DIR}) is missing. Run: "
        "git submodule sync && git submodule update --init --recursive --force")
endif()
# macOS (16 KiB pages): no 0xE0000000 view, whose accesses would each add 4 KiB in code. The game takes about 45
# allocations of 4 KiB pages, all small, and uses the addresses it is given: they come from the 0xA0000000 view.
if(APPLE)
    set(REX_PHYSICAL_OFFSET_IN_CODE OFF CACHE BOOL "The SDK's option (cmake/rexglue_physical_offset.cmake)" FORCE)
    # Vector code keeps numbers too small to be normal, which the console takes as zero: the processor's floating point mode
    # is then never switched between scalar and vector code (7 % less of the game's CPU time; Gustavo, 2026-12-22).
    set(REX_PPC_KEEP_DENORMALS ON CACHE BOOL "The SDK's option" FORCE)
endif()
add_subdirectory("${REXSDK_DIR}" rexglue-sdk)
rexglue_project(ghwor OUTPUT_DIR generated/default)

# macOS: profile-guided optimization of the executable's own code (the generated code, src/, NativeXRenderer,
# DiligentCore; not the SDK, included above): docs/technical/generated-code.md. A Release build takes the profile when
# it is there (out of git, as the pipeline list); "generate" is an instrumented build that writes one, never shipped.
if(APPLE)
    set(_ghwor_profile "${CMAKE_CURRENT_SOURCE_DIR}/tools/pgo/ghwor-macos.profdata")
    if(NOT CMAKE_BUILD_TYPE STREQUAL "Release" OR NOT EXISTS "${_ghwor_profile}")
        set(_ghwor_profile "")
    endif()
    set(GHWOR_PGO "${_ghwor_profile}" CACHE STRING "Empty, generate, or the path of a .profdata")
    if(GHWOR_PGO STREQUAL "generate")
        add_compile_options(-fprofile-instr-generate)
        add_link_options(-fprofile-instr-generate)
    elseif(GHWOR_PGO)
        # -pgso=false: code the profile never ran (drums, the microphone, the rocker creator) is optimized as without one,
        # not for size.
        add_compile_options(-fprofile-instr-use=${GHWOR_PGO} -Wno-profile-instr-unprofiled
            -Wno-profile-instr-out-of-date -Wno-profile-instr-missing "SHELL:-mllvm -pgso=false")
        # The table of every function (27,000 calls in one function) with a profile was not compiled in six minutes.
        set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/generated/default/ghwor_register.cpp"
            PROPERTIES COMPILE_FLAGS -fno-profile-instr-use)
    endif()
    message(STATUS "GHWoR: profile: ${GHWOR_PGO}")
endif()

# The game's own code (src/): its patches and hooks, in an OBJECT library (never STATIC: an archive drops the
# REX_HOOK_RAW symbols). src/main.cpp stays on the executable.
set(GHWOR_HOST_SOURCES
    src/camera_cuts.cpp
    src/character_size.cpp
    src/clonehero_audio.cpp
    src/clonehero_notes.cpp
    src/clonehero_online.cpp
    src/boot_timing.cpp
    src/clonehero_scores.cpp
    src/clonehero_songs.cpp
    src/cloth_step.cpp
    src/controller_layout.cpp
    src/debug_menu.cpp
    src/drums.cpp
    src/fence_stamps.cpp
    src/framerate.cpp
    src/game_memory.cpp
    src/gameplay.cpp
    src/gem_colors.cpp
    src/guest_qb.cpp
    src/highway_effects.cpp
    src/hit_engine.cpp
    src/hit_window_band.cpp
    src/highway_images.cpp
    src/imported_characters.cpp
    src/imported_edits.cpp
    src/imported_scripts.cpp
    src/imported_venues.cpp
    src/intro.cpp
    src/keyboard.cpp
    src/lighting_job.cpp
    src/lyrics.cpp
    src/ingame_menu.cpp
    src/matchmaking.cpp
    src/missing_textures.cpp
    src/mods.cpp
    src/native_x_renderer_ghwor.cpp
    src/note_effects.cpp
    src/online_text.cpp
    src/options.cpp
    src/player_choices.cpp
    src/player_gem_colors.cpp
    src/player_slots.cpp
    src/players.cpp
    src/qb_script.cpp
    src/quit_prompt.cpp
    src/screen_fx.cpp
    src/settings_menu.cpp
    src/script_globals.cpp
    src/script_pools.cpp
    src/settings.cpp
    src/song_clock.cpp
    src/song_texts.cpp
    src/broken_songs.cpp
    src/song_lists.cpp
    src/song_search.cpp
    src/custom_settings.cpp
    src/venues.cpp
    src/streamer.cpp
    src/song_sort.cpp
    src/song_sources.cpp
    src/song_sync.cpp
    src/split_render.cpp
    src/star_power_reverb.cpp
    src/startup.cpp
    src/achievements_mirror.cpp
    src/thread_waits.cpp
    src/timer.cpp
    src/widescreen.cpp
)
add_library(ghwor_common OBJECT ${GHWOR_HOST_SOURCES})
rexglue_setup_host_library(ghwor_common)
# toml++ (the SDK's copy): src/options.cpp reads the launcher's options file key by key.
target_link_libraries(ghwor_common PRIVATE tomlplusplus)
# Game files: assets/ next to GHWoRRecomp.exe (release layout) or, if absent, the repository's assets/. The repository's
# is for a development build run from the repository; a macOS release build (the .app, which finds them beside itself)
# names none.
set(GHWOR_REPOSITORY_ASSETS "${CMAKE_CURRENT_SOURCE_DIR}/assets")
if(APPLE AND CMAKE_BUILD_TYPE STREQUAL "Release")
    set(GHWOR_REPOSITORY_ASSETS "")
endif()
target_compile_definitions(ghwor_common PRIVATE
    GHWOR_DEFAULT_GAME_ROOT="${GHWOR_REPOSITORY_ASSETS}")

if(WIN32)
    add_executable(ghwor WIN32 src/main.cpp)
else()
    add_executable(ghwor src/main.cpp)
endif()
# The SDK's Steam helper (rexsteam.exe, kernel.online_steam) stays: this game's online play goes through Steam.
rexglue_setup_target(ghwor)
target_link_libraries(ghwor PRIVATE ghwor_common)
# macOS: a call between generated functions goes straight to the function. They are weak symbols (a hook replaces them),
# and ld calls an exported weak symbol through a stub that dyld fills, in case a library brings another one.
if(APPLE)
    target_link_options(ghwor PRIVATE "LINKER:-unexported_symbol,_sub_*" "LINKER:-unexported_symbol,___imp__sub_*")
endif()

# NativeXRenderer: the native renderer, a Xenos graphics driver of its own on SDK 0.13 (native_x_renderer/README.md, its
# D195), served by a module of this executable and chosen with native_x_renderer.enabled (gpu.driver = native). The
# game's side: src/native_x_renderer_ghwor.cpp (hooks and profile).
add_subdirectory(native_x_renderer)
target_link_libraries(ghwor_common PRIVATE native_x_renderer)
# The hash NativeXRenderer knows a texture by (src/highway_images.cpp).
target_link_libraries(ghwor_common PRIVATE xxHash::xxhash)
target_link_libraries(ghwor PRIVATE native_x_renderer)
# NVIDIA's DLSS runtime next to the executable.
native_x_renderer_copy_runtime(ghwor)
# The controller mappings the game and its launcher read (res/gamecontrollerdb.txt, GHWoRRecomp issue #19), next to the
# executable when there is none there yet: a player's or a developer's own edits stay.
add_custom_command(TARGET ghwor POST_BUILD
    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/res/gamecontrollerdb.txt"
            "-DTARGET=$<TARGET_FILE_DIR:ghwor>/gamecontrollerdb.txt" -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/copy_if_missing.cmake"
    VERBATIM)
# macOS: libusb beside the executable. SDL reads wired Xbox 360 controllers and guitars through it there (macOS has no
# driver for them), loading "libusb-1.0.dylib" by its name only, which dyld finds through the executable's rpath
# (@executable_path) and nowhere Homebrew puts it on Apple silicon. Without it those controllers are not seen.
# installer/macos/make_app.sh copies it into the .app with the other libraries. LGPL 2.1: a file apart, replaceable.
if(APPLE)
    find_library(GHWOR_LIBUSB NAMES usb-1.0 HINTS /opt/homebrew/lib /usr/local/lib)
    if(GHWOR_LIBUSB)
        add_custom_command(TARGET ghwor POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${GHWOR_LIBUSB}" "$<TARGET_FILE_DIR:ghwor>/libusb-1.0.dylib"
            VERBATIM)
    else()
        message(WARNING "libusb not found (brew install libusb): wired Xbox 360 controllers and guitars will not be seen")
    endif()
endif()

# The target and the app keep the short name "ghwor" (ghwor.toml, logs\ghwor_NNN.log); only the
# executable gets a descriptive name.
set_target_properties(ghwor PROPERTIES OUTPUT_NAME "GHWoRRecomp")

# GH Warriors of Rock Launcher: the options, the first run from the player's ISO, the achievements and the updates. It is
# gxnova.dll, which GHWoRRecomp.exe opens (GHWOR_LAUNCHER_IN_GAME) and "GH Warriors of Rock Launcher.exe" too, for the
# shortcuts and the updates of who had it apart; "Play" starts the game, and the launcher comes back when it closes. It writes ghwor_options.toml next to GHWoRRecomp.exe. The launcher's code is the
# RecompLauncher submodule (recomp_launcher/, the same in every game); the game's own names, files and options are
# launcher/game.h and launcher/game.cpp, its colors launcher/palette.h, its art launcher/art/, its resources
# res/launcher.rc. RECOMP_LAUNCHER_DIR points elsewhere to try a working copy of it.
set(RECOMP_LAUNCHER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/recomp_launcher" CACHE PATH "The RecompLauncher tree")
if(NOT EXISTS "${RECOMP_LAUNCHER_DIR}/RecompLauncher.cmake")
    message(FATAL_ERROR "The RecompLauncher submodule (${RECOMP_LAUNCHER_DIR}) is missing: git submodule update --init")
endif()
# The launcher inside GHWoRRecomp.exe too: the program opens it, and Play starts the game (--gxnova_play starts the game
# at once; src/main.cpp, the launcher's gxnova.h). OFF: GHWoRRecomp.exe is the game alone.
option(GHWOR_LAUNCHER_IN_GAME "GHWoRRecomp.exe opens the launcher" ON)
# The notes' colour profiles are the launcher's too (src/gem_colors.cpp; gem_color_profile.h).
target_include_directories(ghwor_common PRIVATE "${RECOMP_LAUNCHER_DIR}/include")
if(WIN32 OR APPLE)
    # On macOS libgxnova.dylib, in the game's own program only (the SDK's window and the launcher's are one program's).
    include("${RECOMP_LAUNCHER_DIR}/RecompLauncher.cmake")
    set(GHWOR_IN_GAME "")
    if(GHWOR_LAUNCHER_IN_GAME)
        set(GHWOR_IN_GAME IN_GAME ghwor)
    endif()
    if(WIN32 OR GHWOR_LAUNCHER_IN_GAME)
    # The repository's game files for a development build, as the game (none in a macOS release build: its .app would
    # carry this machine's path).
    set(GHWOR_LAUNCHER_GAME_ROOT)
    if(GHWOR_REPOSITORY_ASSETS)
        set(GHWOR_LAUNCHER_GAME_ROOT DEFAULT_GAME_ROOT "${GHWOR_REPOSITORY_ASSETS}")
    endif()
    recomp_launcher_add(ghwor_launcher
        OUTPUT_NAME "GH Warriors of Rock Launcher"
        GAME_DIR "${CMAKE_CURRENT_SOURCE_DIR}/launcher"
        RC "${CMAKE_CURRENT_SOURCE_DIR}/res/launcher.rc"
        SDK_DIR "${REXSDK_DIR}"
        INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}/res"
        ${GHWOR_LAUNCHER_GAME_ROOT}
        MODULES guitar_hero
        ${GHWOR_IN_GAME})
    endif()
    # The game reads which of the launchers' profiles it runs with (src/startup.cpp, ConfigureProfile).
    recomp_launcher_add_profiles(ghwor_common SDK_DIR "${REXSDK_DIR}")
    target_compile_definitions(ghwor_common PRIVATE GHWOR_WITH_PROFILES=1)
    # The launcher's settings inside the game (src/settings_menu.cpp): its tables of options (launcher/game.h) and its
    # texts, the same files compiled into the game too.
    add_library(ghwor_launcher_texts STATIC launcher/game.cpp "${RECOMP_LAUNCHER_DIR}/src/core/texts.cpp")
    target_include_directories(ghwor_launcher_texts PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/launcher"
        ${RECOMP_LAUNCHER_INCLUDE_DIRS} "${CMAKE_CURRENT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}/res")
    target_compile_features(ghwor_launcher_texts PRIVATE cxx_std_23)
    set_source_files_properties(src/settings_menu.cpp PROPERTIES INCLUDE_DIRECTORIES
        "${CMAKE_CURRENT_SOURCE_DIR}/launcher;${RECOMP_LAUNCHER_INCLUDE_DIRS};${CMAKE_CURRENT_SOURCE_DIR}/res")
    target_link_libraries(ghwor_common PRIVATE ghwor_launcher_texts)
    # The audio files of the player's own songs (src/clonehero_audio.cpp; the launcher's audio_file.h).
    recomp_launcher_audio()
    target_link_libraries(ghwor_common PRIVATE recomp_launcher_audio)
endif()

# Windows resources: file properties (res/version.h) and the icon, res/icon.ico, when it exists. The
# executable's first icon is also the one SDL and the launcher use for their windows.
if(WIN32)
    # res/game.manifest (the UTF-8 code page) goes to the linker, which merges it into the manifest it embeds.
    target_sources(ghwor PRIVATE res/game.rc res/game.manifest)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/res/icon.ico")
        target_compile_definitions(ghwor PRIVATE RECOMP_HAS_ICON)
        target_compile_definitions(ghwor_launcher PRIVATE RECOMP_HAS_ICON)
        target_compile_definitions(ghwor_launcher_dll PRIVATE RECOMP_HAS_ICON)
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
            "${CMAKE_CURRENT_SOURCE_DIR}/res/icon.ico")
    endif()
endif()
