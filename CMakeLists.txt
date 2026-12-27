# GHWoRRecomp - static recompilation of Guitar Hero: Warriors of Rock (Xbox 360), built on the ReXGlue SDK, drawn by the SDK's Xenos
# emulation or by NativeXRenderer (native_x_renderer/, a submodule).
#
# The SDK is the thirdparty/rexglue-sdk git submodule: ElGuslml/rexglue-sdk, branch main: upstream's ReXGlue SDK 0.13 with
# the changes these projects need, one commit each (RECOMP.md there).

cmake_minimum_required(VERSION 3.25)
project(ghwor LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Same CPU baseline as the official SDK builds (its win-amd64 preset): x86-64-v2, i.e. SSE4.2 and
# POPCNT on top of the SSSE3/SSE4.1 the SDK code requires. Not -march=native, so the binaries run on
# any x86-64-v2 CPU.
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$")
    if(NOT PS5)  # cmake/GhworPs5.cmake sets the console's
        add_compile_options(-march=x86-64-v2)
    endif()
endif()

# Build the SDK from the submodule.
set(REXSDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/rexglue-sdk" CACHE PATH
    "Path to the rexglue-sdk source tree")
if(NOT EXISTS "${REXSDK_DIR}/CMakeLists.txt")
    message(FATAL_ERROR
        "The ReXGlue SDK submodule (${REXSDK_DIR}) is missing. Run: "
        "git submodule sync && git submodule update --init --recursive --force")
endif()
if(PS5)
    include(cmake/GhworPs5.cmake)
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
    src/chart_guard.cpp
    src/deferred_deletions.cpp
    src/save_backups.cpp
    src/own_menus.cpp
    src/own_menus_texts.cpp
    src/qr_code.cpp
    src/keyboard.cpp
    src/lighting_job.cpp
    src/lyrics.cpp
    src/ingame_menu.cpp
    src/matchmaking.cpp
    src/missing_textures.cpp
    src/crowd_picture.cpp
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
    src/song_lists.cpp
    src/phone_page.cpp
    src/song_manager.cpp
    src/timing_report.cpp
    src/web_settings.cpp
    src/phone_server.cpp
    src/song_search.cpp
    src/custom_settings.cpp
    src/venues.cpp
    src/streamer.cpp
    src/song_sort.cpp
    src/song_sources.cpp
    src/song_duplicates.cpp
    src/song_start_trace.cpp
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
target_include_directories(ghwor_common PRIVATE "${REXSDK_DIR}/thirdparty")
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
if(PS5)
    # NativeXRenderer (DiligentCore) has no console window yet: a stand-in with its interface, and the SDK's Xenos
    # renderer draws the game.
    add_library(native_x_renderer STATIC src/ps5/native_x_renderer_stub.cpp)
    target_include_directories(native_x_renderer PUBLIC native_x_renderer/include)
    rexglue_setup_host_library(native_x_renderer)
    target_sources(ghwor PRIVATE src/ps5/ps5_title.cpp src/ps5/ps5_libc.cpp
        src/ps5/ps5_audio_log.cpp src/ps5/ps5_keyboard.cpp
        src/ps5/ps5_profile_log.cpp src/ps5/ps5_submit.cpp src/ps5/ps5_video_out.cpp)
    target_include_directories(ghwor PRIVATE "${REXSDK_DIR}/thirdparty/sdl3/include")
    # The player's own songs: the launcher's audio reader, with a few C runtime names mapped. The launcher itself is
    # Windows only.
    include("${CMAKE_CURRENT_SOURCE_DIR}/recomp_launcher/RecompLauncher.cmake")
    recomp_launcher_audio()
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/recomp_launcher/modules/guitar_hero/audio_file.cpp" PROPERTIES
        COMPILE_OPTIONS "-include;${CMAKE_CURRENT_SOURCE_DIR}/src/ps5/msvc_stdio.h")
    target_link_libraries(ghwor_common PRIVATE recomp_launcher_audio)
    # The launcher's importer of Clone Hero songs, for songs added while the game runs (src/song_import.h). Its files need
    # the import tool's replacements for the Windows functions, so they are a library of their own.
    set(import_dir "${CMAKE_CURRENT_SOURCE_DIR}/recomp_launcher")
    file(GLOB import_sources "${import_dir}/modules/guitar_hero/*.cpp")
    list(FILTER import_sources EXCLUDE REGEX
        "/page_|character_preview|drum_ai|gh_options|guitar_hero/guitar_hero\\.cpp|guitar_hero/highway\\.cpp|highway_render|highway_scene|gem_profiles|audio_file\\.cpp")
    add_library(ghwor_song_import STATIC ${import_sources} "${import_dir}/src/services/iso.cpp" "${import_dir}/src/services/dlc.cpp"
        "${import_dir}/thirdparty/meshoptimizer/simplifier.cpp" "${import_dir}/thirdparty/meshoptimizer/allocator.cpp"
        ps5/import/compat/windows.cpp src/ps5/song_import.cpp)
    target_include_directories(ghwor_song_import PRIVATE ps5/import/compat "${import_dir}" "${import_dir}/include" "${import_dir}/src"
        "${import_dir}/src/core" "${import_dir}/src/services" "${import_dir}/modules/guitar_hero"
        launcher src res "${import_dir}/thirdparty/stb" "${REXSDK_DIR}/thirdparty/stb"
        "${import_dir}/thirdparty/meshoptimizer" "${import_dir}/thirdparty/dr_libs" "${import_dir}/thirdparty/opus/include")
    target_compile_features(ghwor_song_import PRIVATE cxx_std_23)
    target_compile_options(ghwor_song_import PRIVATE -w "SHELL:-include optional" "SHELL:-include cstring" "SHELL:-include windows.h"
        "SHELL:-include ${CMAKE_CURRENT_SOURCE_DIR}/src/ps5/import_shim.h")
    target_compile_definitions(ghwor_song_import PRIVATE qb=import_qb)  # the game has a namespace qb of its own
    target_link_libraries(ghwor_song_import PRIVATE recomp_launcher_audio)
    target_link_libraries(ghwor_common PRIVATE ghwor_song_import)
    # The launcher's settings inside the game (src/settings_menu.cpp): its tables of options and its texts.
    add_library(ghwor_launcher_texts STATIC launcher/game.cpp "${import_dir}/src/core/texts.cpp")
    target_include_directories(ghwor_launcher_texts PRIVATE ps5/import/compat launcher "${import_dir}/include"
        "${import_dir}/src/core" src res)
    target_compile_features(ghwor_launcher_texts PRIVATE cxx_std_23)
    target_compile_options(ghwor_launcher_texts PRIVATE -w)
    set_source_files_properties(launcher/game.cpp src/settings_menu.cpp PROPERTIES
        COMPILE_OPTIONS "-include;${CMAKE_CURRENT_SOURCE_DIR}/src/ps5/launcher_env.h")
    set_source_files_properties(src/settings_menu.cpp PROPERTIES INCLUDE_DIRECTORIES
        "${CMAKE_CURRENT_SOURCE_DIR}/launcher;${import_dir}/include;${import_dir}/src/core;${CMAKE_CURRENT_SOURCE_DIR}/res")
    target_link_libraries(ghwor_common PRIVATE ghwor_launcher_texts)
else()
    add_subdirectory(native_x_renderer)
endif()
target_link_libraries(ghwor_common PRIVATE native_x_renderer)
# The hash NativeXRenderer knows a texture by (src/highway_images.cpp).
target_link_libraries(ghwor_common PRIVATE xxHash::xxhash)
target_link_libraries(ghwor PRIVATE native_x_renderer)
# NVIDIA's DLSS runtime next to the executable.
if(NOT PS5)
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
