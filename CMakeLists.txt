# GHWoRRecomp - static recompilation of Guitar Hero: Warriors of Rock (Xbox 360), built on the ReXGlue SDK, drawn by the SDK's Xenos
# emulation or by NativeXRenderer (native_x_renderer/, a submodule).
#
# The SDK is the thirdparty/rexglue-sdk git submodule: ElGuslml/rexglue-sdk, branch main: upstream's ReXGlue SDK 0.13 with
# the changes these projects need, one commit each (RECOMP.md there).

cmake_minimum_required(VERSION 3.25)
project(ghwor LANGUAGES C CXX)
# The SDK's and DiligentCore's macOS code is Objective-C(++): enabled here, or their targets cannot be generated.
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

# Build the SDK from the submodule.
set(REXSDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/rexglue-sdk" CACHE PATH
    "Path to the rexglue-sdk source tree" FORCE)
if(NOT EXISTS "${REXSDK_DIR}/CMakeLists.txt")
    message(FATAL_ERROR
        "The ReXGlue SDK submodule (${REXSDK_DIR}) is missing. Run: "
        "git submodule sync && git submodule update --init --recursive --force")
endif()
add_subdirectory("${REXSDK_DIR}" rexglue-sdk)
rexglue_project(ghwor OUTPUT_DIR generated/default)

# The game's own code (src/): its patches and hooks, in an OBJECT library (never STATIC: an archive drops the
# REX_HOOK_RAW symbols). src/main.cpp stays on the executable.
set(GHWOR_HOST_SOURCES
    src/camera_cuts.cpp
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
    src/script_globals.cpp
    src/script_pools.cpp
    src/settings.cpp
    src/song_clock.cpp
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
# The settings menu inside the game shows the launcher's options and texts, which are Windows only so far.
if(WIN32)
    list(APPEND GHWOR_HOST_SOURCES src/settings_menu.cpp)
else()
    list(APPEND GHWOR_HOST_SOURCES src/settings_menu_stub.cpp)
endif()
add_library(ghwor_common OBJECT ${GHWOR_HOST_SOURCES})
rexglue_setup_host_library(ghwor_common)
# toml++ (the SDK's copy): src/options.cpp reads the launcher's options file key by key.
target_link_libraries(ghwor_common PRIVATE tomlplusplus)
# Game files: assets/ next to GHWoRRecomp.exe (release layout) or, if absent, the repository's assets/.
target_compile_definitions(ghwor_common PRIVATE
    GHWOR_DEFAULT_GAME_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/assets")

if(WIN32)
    add_executable(ghwor WIN32 src/main.cpp)
else()
    add_executable(ghwor src/main.cpp)
endif()
# The SDK's Steam helper (rexsteam.exe, kernel.online_steam) stays: this game's online play goes through Steam.
rexglue_setup_target(ghwor)
target_link_libraries(ghwor PRIVATE ghwor_common)

# NativeXRenderer: the native renderer, a Xenos graphics driver of its own on SDK 0.13 (native_x_renderer/README.md, its
# D195), served by a module of this executable and chosen with native_x_renderer.enabled (gpu.driver = native). The
# game's side: src/native_x_renderer_ghwor.cpp (hooks and profile).
# macOS: it needs Windows APIs, so only its headers are used, with src/native_x_renderer_stub.cpp, and the SDK's
# Vulkan driver draws.
# GHWOR_MAC_NXR builds it anyway (the port in progress).
option(GHWOR_MAC_NXR "macOS: build NativeXRenderer (experimental, incomplete)" OFF)
if(APPLE AND NOT GHWOR_MAC_NXR)
    target_sources(ghwor_common PRIVATE src/native_x_renderer_stub.cpp)
    target_include_directories(ghwor_common PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/native_x_renderer/include")
else()
    add_subdirectory(native_x_renderer)
    target_link_libraries(ghwor_common PRIVATE native_x_renderer)
endif()
# The hash NativeXRenderer knows a texture by (src/highway_images.cpp).
target_link_libraries(ghwor_common PRIVATE xxHash::xxhash)
# The renderer's glslang and SPIR-V libraries, linked into the executable, and the SDK's own copies in its Vulkan
# driver: macOS binds the two together at run time (weak C++ symbols) and one allocates from the other's pool, so
# the executable keeps its copies to itself.
if(APPLE AND GHWOR_MAC_NXR)
    target_link_options(ghwor PRIVATE "LINKER:-unexported_symbol,*glslang*" "LINKER:-unexported_symbol,*spv*"
        "LINKER:-unexported_symbol,*spirv_cross*")
endif()

if(NOT APPLE OR GHWOR_MAC_NXR)
    target_link_libraries(ghwor PRIVATE native_x_renderer)
    # NVIDIA's DLSS runtime next to the executable.
    native_x_renderer_copy_runtime(ghwor)
endif()
# The controller mappings the game and its launcher read (res/gamecontrollerdb.txt, GHWoRRecomp issue #19), next to the
# executable when there is none there yet: a player's or a developer's own edits stay.
add_custom_command(TARGET ghwor POST_BUILD
    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/res/gamecontrollerdb.txt"
            "-DTARGET=$<TARGET_FILE_DIR:ghwor>/gamecontrollerdb.txt" -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/copy_if_missing.cmake"
    VERBATIM)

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
if(WIN32)
    include("${RECOMP_LAUNCHER_DIR}/RecompLauncher.cmake")
    set(GHWOR_IN_GAME "")
    if(GHWOR_LAUNCHER_IN_GAME)
        set(GHWOR_IN_GAME IN_GAME ghwor)
    endif()
    recomp_launcher_add(ghwor_launcher
        OUTPUT_NAME "GH Warriors of Rock Launcher"
        GAME_DIR "${CMAKE_CURRENT_SOURCE_DIR}/launcher"
        RC "${CMAKE_CURRENT_SOURCE_DIR}/res/launcher.rc"
        SDK_DIR "${REXSDK_DIR}"
        INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}/res"
        DEFAULT_GAME_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/assets"
        MODULES guitar_hero
        ${GHWOR_IN_GAME})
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
else()
    # Without the launcher, the game still needs its audio files' reader (src/clonehero_audio.cpp).
    include("${RECOMP_LAUNCHER_DIR}/RecompLauncher.cmake")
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
