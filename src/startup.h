// ghwor - startup: the settings this game needs, the game files, the profile and the mod packs.

#pragma once

#include <rex/result.h>
#include <rex/settings_registry.h>

#include <filesystem>
#include <string>

namespace ghwor {

// Game files folder when title.game_root (--game_data_root) is not given: assets/ next to GHWoRRecomp.exe (release
// layout) if it holds the game, otherwise the repository's assets/ (GHWOR_DEFAULT_GAME_ROOT, set in CMake); if neither
// does, assets/ next to the executable, so the "files not found" message names that folder.
std::filesystem::path DefaultGameRoot();

// RecompLauncher's data folder for the game when it started the game with its recomplauncher.json (gxnova_mode.h,
// RECOMPLAUNCHER_DATA); empty standalone, where the game keeps everything next to its program as it always did.
std::filesystem::path DataFolder();
// The launcher's options file (GAME_OPTIONS): next to the program, or in DataFolder.
std::filesystem::path OptionsPath();
// Who started the game, for the log: "standalone", "RecompLauncher, its data in ...".
std::string ModeText();

// The settings this game needs, on the SDK's title layer (GhworApp::OnConfigure): built in, so they do not depend on a
// file that can go missing; ghwor.toml, the launcher's ghwor_options.toml and the command line override each of them.
// Also the game files (title.game_root, DefaultGameRoot) and the user data in userdata\ (app.user_root), as before SDK
// 0.13: saves, profile, achievements, mod packs and the shader cache stay where earlier versions kept them.
rex::Result<void> SetDefaults(rex::SettingsRegistry& registry);

// Checks that game_root holds the executable (GAME_XEX) the code was recompiled from. Missing file: error
// message, returns false (quit). Different version: warning, the user decides whether to go on.
bool CheckGameFiles(const std::filesystem::path& game_root);

// The launchers' profile the game runs with (RecompLauncher's profile_store.h, ForGame): its folder is the SDK's
// kernel.profile_root (the saves, the settings of each title, the achievement unlocks) and its name kernel.profile_name,
// unless ghwor.toml or the command line chose them. Without a profile, or before the launcher copied this installation's
// saves into it, the saves stay in the user data folder. From GhworApp::OnInit, before the title loads.
void ConfigureProfile(const std::filesystem::path& user_root);

// macOS (no launcher there yet): the launcher's "Compiling shaders" done by the game itself. When NativeXRenderer draws
// and its preparation stamp (<cache_root>/native_x_renderer/41560883.prepared) does not name this executable, the
// pipeline list and this macOS version, the executable runs itself in its tool mode
// (--native_x_renderer_prepare_pipelines) and waits, with a notice: at the first start and after an update. From
// GhworApp::GetRequirements, every setting read, before any driver starts. Elsewhere nothing.
void PreparePipelinesIfNeeded(const std::filesystem::path& cache_root);

// The mod packs the launcher switched on (its Mods tab's Packs section, docs/technical/mods.md): the files\ folder of each pack
// <user_root>\Mods\enabled.txt names, in its order, as the SDK's title.game_overlays (a later one's file wins), locked by
// the game's code; the list, even empty, wins over a game_overlays of ghwor.toml or of a REX_ environment variable.
// Unless title.game_overlays was given on the command line; without enabled.txt it stays as it was. A line that is not
// one folder's name is left out. Before them, always, the imported songs' own files: the loops folder of each
// imported-songs-<game> (the archive of its body loops, src/imported_characters.cpp). From GhworApp::GetRequirements
// (every source read, the title not mounted yet); not in the tool modes.
void ConfigureModPacks(rex::SettingsRegistry& registry, const std::filesystem::path& user_root);

}  // namespace ghwor
