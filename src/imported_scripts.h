// The scripts the imported characters need (local_docs/87, 88): four of the game's own, changed at the start from the
// game's bytecode as it is in memory (our lines put in at lines of its text we look for), and our own, compiled from
// their text in the executable. Nothing of the game's scripts is in the executable: only our lines and where they go.
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "qb_script.h"

namespace imported_scripts {

// Our characters' profiles (src/imported_characters.cpp; local_docs/112): the arrays imported_profiles_1 ..
// kProfileArrays, kProfilesPerArray each (one CharacterProfileRegister copies 64 at most: the 65th crashes in
// sub_821CF258), which our register_initial_character_profiles counts and registers. kMaxLooks looks switched on at
// once (the launcher's Mods > Characters says so past it); the arrays' other 128 places are the songs' variants.
inline constexpr int kProfileArrays = 18;
inline constexpr size_t kProfilesPerArray = 64;
inline constexpr size_t kMaxLooks = 1024;
static_assert(kMaxLooks < kProfileArrays * kProfilesPerArray);

// The imported songs' motion capture (local_docs/108; ghwor_imported_song_mocap): Band_PlayClip turns old-format clips
// (GH Metallica's, GH Van Halen's) into WoR's when their animations are loaded. On unless set off before the scripts
// are patched.
void SetSongMocap(bool on);

// The 3D scene not drawn behind the menus that cover it (ghwor_menu_scene_off, local_docs/184): ui_event's part, set
// before the patches, and those menus by their state's base_name. The first 15 share the main menu's art. Looked at with
// the scene hidden, nothing of it shows; the pause's curtain leaves a tenth of the frozen picture.
void SetMenuSceneOff(bool on);
inline constexpr std::string_view kMenusOverScene[] = {
    // The main menu's art, by their scripts (its descriptor); not all of them were opened.
    "mainmenu", "mainmenu_play", "mainmenu_create", "options", "options_data", "options_game_setup",
    "options_gameplay", "options_progression", "options_universal_help", "hall_of_records", "select_training",
    "universal_help_index", "bonus_videos", "art_gallery_menu", "leaderboard_instrument",
    "songlist", "songlist_options", "band_lobby", "unlock_tracker",
    "song_breakdown", "qp_earned_stars", "rewards_unlocked_qp", "pausemenu",
};

// The songs that do not load told to the host, named in the game's message and left out of the random picks
// (src/broken_songs.cpp). On unless set off before the scripts are patched.
void SetBrokenSongs(bool on);

// The names of the game's scripts we change: all of them with something imported (`with_imports`), else only online
// play's (a remote rocker or venue this machine lacks), which need none of our data.
std::vector<std::string_view> PatchedScripts(bool with_imports = true);

// The game's script `name` (its body as qb.pab holds it) with our lines in `out`; false with `error` when its text is
// not the one we know (a line we look for missing) or it does not compile.
bool Patch(std::string_view name, std::span<const uint8_t> body, qb::Script& out, std::string* error = nullptr);

// Our own scripts ("Elige un rockero" by game and its helpers), appended to `out`: online play's always, the others
// with something imported.
bool CompileOwn(std::vector<qb::Script>& out, std::string* error = nullptr, bool with_imports = true);

}  // namespace imported_scripts
