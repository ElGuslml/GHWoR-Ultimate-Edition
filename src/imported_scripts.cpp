// The imported characters' scripts (imported_scripts.h). The game's are changed on their text from qb::Source:
// a line we look for is written here with names, as a person reads the script, and found through qb::CanonicalLine
// (names become keys); our lines go before or after it and the whole is compiled again. The same edits as
// local_docs/evidence/88_qb_compiler/make_imported_scripts.py, whose output qb_script_test compares with these.

#include "imported_scripts.h"

#include "hit_window_band.h"
#include "lyrics.h"
#include "player_gem_colors.h"

#include <algorithm>
#include <optional>

namespace imported_scripts {
namespace {

// A script's text as lines, a line looked for by its words (names or keys alike).
class Text {
 public:
  explicit Text(std::string_view source) {
    for (size_t a = 0; a <= source.size();) {
      size_t b = source.find('\n', a);
      if (b == std::string_view::npos) b = source.size();
      lines_.emplace_back(source.substr(a, b - a));
      a = b + 1;
    }
  }

  // Line i is `line`, or starts with `line`'s words (`prefix`).
  bool Is(size_t i, std::string_view line, bool prefix = false) const {
    if (i >= lines_.size()) return false;
    const std::string want = qb::CanonicalLine(line), have = qb::CanonicalLine(lines_[i]);
    return have == want || (prefix && have.size() > want.size() && have.compare(0, want.size(), want) == 0 &&
                            have[want.size()] == ' ');
  }

  // The first line at `from` or after it that Is `line`.
  std::optional<size_t> Find(std::string_view line, size_t from = 0, bool prefix = false) const {
    for (size_t i = from; i < lines_.size(); ++i) {
      if (Is(i, line, prefix)) return i;
    }
    return std::nullopt;
  }

  void Insert(size_t at, std::string_view block) {
    std::vector<std::string> add;
    for (size_t a = 0; a <= block.size();) {
      size_t b = block.find('\n', a);
      if (b == std::string_view::npos) b = block.size();
      add.emplace_back(block.substr(a, b - a));
      a = b + 1;
    }
    lines_.insert(lines_.begin() + std::min(at, lines_.size()), add.begin(), add.end());
  }

  // Lines from up to (not with) to go.
  void Erase(size_t from, size_t to) {
    lines_.erase(lines_.begin() + std::min(from, lines_.size()), lines_.begin() + std::min(to, lines_.size()));
  }

  std::string& operator[](size_t i) { return lines_[i]; }
  size_t size() const { return lines_.size(); }

  std::string Joined() const {
    std::string s;
    for (size_t i = 0; i < lines_.size(); ++i) s += (i ? "\n" : "") + lines_[i];
    return s;
  }

 private:
  std::vector<std::string> lines_;
};

struct Missing {
  std::string line;
};

size_t Need(std::optional<size_t> at, std::string_view line) {
  if (!at) throw Missing{std::string(line)};
  return *at;
}

// --- cas_drum_stick_bake_transforms (scripts/create_a_rocker/car_drum_stick_transforms.qb) ----------------------------
// The sticks' bake offsets are chosen by the skeleton's name: an imported character's own (the converter computes them
// from its skeleton by the game's rule, local_docs/87), else its like body's through the alias.
constexpr std::string_view kSticks = R"qb(// Imported characters (src/imported_characters.cpp): their own drum stick offsets, computed by the converter
// from their skeleton by the game's rule (local_docs/87), or their like body's sticks through the alias.
if StructureContains structure = $imported_stick_offsets <skeletonname>
    stick_offsets = ( ( $imported_stick_offsets ) . <skeletonname> )
    if ( <material_index> = 0 )
        Obj_BakeTransform material = <material> geom = <part> pos = ( <stick_offsets> . left ) orientation = (0.0,0.0,0.0)
    else
        Obj_BakeTransform material = <material> geom = <part> pos = ( <stick_offsets> . right ) orientation = (0.0,0.0,0.0)
    endif
    return
endif
if StructureContains structure = $imported_skeleton_like <skeletonname>
    skeletonname = ( ( $imported_skeleton_like ) . <skeletonname> )
endif)qb";

void PatchSticks(Text& t) {
  const size_t i = Need(t.Find("Skeleton_GetSkeletonName"), "Skeleton_GetSkeletonName");
  t.Insert(i + 1, kSticks);
}

// --- create_band_member ---------------------------------------------------------------------------------------------
// The drummer difference animations (GH_Rocker_Lars / FrankenRocker / Axel_Drummer_D) are chosen by the skeleton's
// name: an imported character's like body chooses for it; the skeleton keeps its own name.
constexpr std::string_view kDiffSkeleton = R"qb(    // Imported characters (src/imported_characters.cpp): their like body's drummer difference animation.
    diff_skeleton = <skeleton_id>
    if StructureContains structure = $imported_skeleton_like <skeleton_id>
        diff_skeleton = ( ( $imported_skeleton_like ) . <skeleton_id> )
    endif)qb";

void PatchBandMember(Text& t) {
  constexpr std::string_view kLars = "if ( ( <skeleton_id> = gh_rocker_lars_1 )";
  constexpr std::string_view kEnd = "printf struct{\"Backing up bones\"}";
  const size_t lars = Need(t.Find(kLars, 0, true), kLars);
  const size_t end = Need(t.Find(kEnd, lars, true), kEnd);
  // In the three choices (each "if ( ( <skeleton_id> = ... ) OR ( <skeleton_id> = ... ) ... )"), <skeleton_id> as
  // the compared value becomes <diff_skeleton>.
  const std::string skeleton = qb::CanonicalLine("<skeleton_id>"), diff = qb::CanonicalLine("<diff_skeleton>");
  int changed = 0;
  for (size_t i = lars; i < end; ++i) {
    if (!t.Is(i, "if ( ( <skeleton_id> =", true)) continue;
    std::string line = qb::CanonicalLine(t[i]);
    const std::string from = skeleton + " = ", to = diff + " = ";
    for (size_t at = line.find(from); at != std::string::npos; at = line.find(from, at + to.size())) {
      line.replace(at, from.size(), to);
    }
    t[i] = line;
    ++changed;
  }
  if (changed != 3) throw Missing{"the three drummer difference choices (" + std::to_string(changed) + " found)"};
  t.Insert(lars, kDiffSkeleton);
}

// --- register_initial_character_profiles ---------------------------------------------------------------------------
// Our kProfileArrays arrays (imported_scripts.h, 64 profiles each: one CharacterProfileRegister copies 64 at most)
// counted in max_profiles and registered as the game's empty Preset_Musician_Profiles_Locked is. The C++ always makes
// all of them (empty ones too).
constexpr int kArrays = kProfileArrays;

void PatchRegister(Text& t) {
  constexpr std::string_view kDebug = "GetArraySize struct{$Preset_Musician_Profiles_Debug}";
  constexpr std::string_view kSum = "num_profiles = ( <array_size> + <num_profiles> )";
  constexpr std::string_view kLocked =
      "CharacterProfileRegister struct{type=constant,category=locked,profiles=$Preset_Musician_Profiles_Locked,"
      "character_id_callback=agora_character_id_callback}";
  size_t i = Need(t.Find(kDebug), kDebug);
  if (!t.Is(i + 1, kSum)) throw Missing{std::string(kSum)};
  std::string count = "// Imported characters (src/imported_characters.cpp): our profiles' arrays.";
  for (int n = 1; n <= kArrays; ++n) {
    count += "\nGetArraySize struct{$imported_profiles_" + std::to_string(n) + "}\n" + std::string(kSum);
  }
  t.Insert(i + 2, count);
  i = Need(t.Find(kLocked), kLocked);
  // Without the game's character_id_callback: agora_character_id_callback appends each profile's id to
  // g_agora_character_id_array by AddArrayElement and Change, a copy of the whole array per profile, and the main
  // region kept the copies' room (about 8.5 bytes x N squared: 8.9 MB with 1,024 looks, which left a song with motion
  // capture 0.2 MB, local_docs/112). Only agora_output_checksums reads that array, a stats dump no script calls.
  std::string reg = "// Imported characters: registered as the game's own Preset_Musician_Profiles_Locked, no id callback.";
  for (int n = 1; n <= kArrays; ++n) {
    reg += "\nCharacterProfileRegister struct{type=constant,category=locked,profiles=$imported_profiles_" +
           std::to_string(n) + "}";
  }
  t.Insert(i + 1, reg);
}

// --- band_lobby_build_select_rocker_submenu ("Elige un rockero") ----------------------------------------------------
// With imported characters it opens our games level (kOwnScripts); with wor_list (its "GH WoR" element) the game's
// own list without the imported characters, whose back goes to the games level.
constexpr std::string_view kGamesFirst = R"qb(// Imported characters (imported_menu.q): the games level first.
if NOT GotParam struct{wor_list}
    if imported_rocker_menu_has_games
        imported_build_rocker_games player = <player> submenu_index = <submenu_index>
        return
    endif
endif)qb";

constexpr std::string_view kWorList = R"qb(if GotParam struct{wor_list}
    imported_remove_from_list profile_list = <profile_list>
endif)qb";

constexpr std::string_view kWorBack = R"qb(if GotParam struct{wor_list}
    // The player's character imported: not in this list, so no focus on it (the game's search would end on
    // the last element); the state made again without focus_param (not merged with the one before).
    if StructureContains structure = $imported_character_ids <current_character_id>
        select_rocker_options = {
            options = <array>
            add_shortcuts = <add_shortcuts>
            title = qs'D1D16496'
        }
    endif
    FormatText checksumname = games_menu "imported_rocker_games%i" i = <submenu_index>
    AddParam structure_name = select_rocker_options name = back_script value = imported_rocker_back
    AddParam structure_name = select_rocker_options name = back_params value = { menu = <games_menu> player = <player> submenu_index = <submenu_index> }
endif)qb";

void PatchRockerMenu(Text& t) {
  constexpr std::string_view kRequire = "RequireParams struct{[n:player,submenu_index],all}";
  constexpr std::string_view kList = "CharacterProfileGetList savegame = <savegame>";
  constexpr std::string_view kAdd = "band_lobby_add_characters_to_menu {";
  constexpr std::string_view kState =
      "AddParam structure_name = submenu_states name = <select_rocker> value = <select_rocker_options>";
  size_t i = Need(t.Find(kRequire), kRequire);
  t.Insert(i + 1, kGamesFirst);
  i = Need(t.Find(kList), kList);
  if (!t.Is(i + 1, kAdd)) throw Missing{std::string(kAdd)};
  t.Insert(i + 1, kWorList);
  i = Need(t.Find(kState), kState);
  t.Insert(i, kWorBack);
}

// --- the songs' bands (local_docs/94 section 5; our scripts in kBandScripts) -----------------------------------------
// change_band_for_song: its end outside career (the game's band never changes there) gives the song's band.
void PatchChangeBand(Text& t) {
  constexpr std::string_view kFalse = "return struct{false}";
  std::optional<size_t> last;
  for (size_t i = 0; i < t.size(); ++i) {
    if (t.Is(i, kFalse)) last = i;
  }
  t.Insert(Need(last, kFalse),
           "// Imported characters (src/imported_characters.cpp): a song of an imported band gets its band, and a\n"
           "// drummer with a kit of its own that kit in a song of a drummer's capture.\n"
           "imported_band_apply\n"
           "imported_kit_apply");
}

// The players' own characters back once the song is over: won, failed, or left (and at the next apply).
// Whether the imports' scripts are loaded too (PatchedScripts' with_imports).
bool g_with_imports = true;

void PatchRestore(Text& t) {
  t.Insert(1, "// Imported characters (imported_band_apply): the players' own characters back.\nimported_band_restore");
}

// ui_destroy_gameplay, the song left: the characters back (with imports), and Custom Settings' song speed back to 1
// for the menus behind it (ghwor_cs_speed_reset, local_docs/174 step 4).
void PatchDestroyGameplay(Text& t) {
  t.Insert(1, "ghwor_cs_speed_reset");
  if (g_with_imports) PatchRestore(t);
}

// persistent_band_get_correct_vocals_character: for a singer the game plays (a part no one plays, and the song says
// the singer's sex) it takes the player's own character again (character_id, not the chosen one), so a song's band
// kept the player's vocalist (local_docs/94 section 9). A member the band gave is left in place.
void PatchVocals(Text& t) {
  constexpr std::string_view kRequire = "RequireParams struct{[n:player],all}";
  const size_t i = Need(t.Find(kRequire), kRequire);
  t.Insert(i + 1,
           "// Imported characters (imported_band_apply): a song's band member stays.\n"
           "if imported_band_holds player = <player>\n"
           "    return struct{false}\n"
           "endif");
}

// --- the Rocker Creator by game, and the game's editor for our characters (local_docs/101) --------------------------
// Our characters are constant profiles (PatchRegister; nothing of them in the save). The game's editor runs for them
// as for its Guitar Heroes, and what it saves goes to src/imported_edits.cpp (GHWoRImportedProfileSetHook), which keeps
// their instruments outside the save. imported_is_editable (kOwnScripts) is true for them: every character of
// imported_original_appearances, the songs' hidden variants left out.

// The line of the `endif` that closes the `if` at line `i` (nested ones counted).
size_t BlockEnd(Text& t, size_t i) {
  int depth = 0;
  for (size_t k = i; k < t.size(); ++k) {
    if (t.Is(k, "if", true)) {
      ++depth;
    } else if (t.Is(k, "endif") && --depth == 0) {
      return k;
    }
  }
  throw Missing{"the endif of line " + std::to_string(i)};
}

// profile_can_be_modified ("saved" or "Avatar" profiles): ours too. It decides the creator's choose script
// (choose_character_to_edit), its Restablecer and modify_custom_profile_appearance's call of CharacterProfileSetStruct.
void PatchCanBeModified(Text& t) {
  constexpr std::string_view kRequire = "RequireParams struct{[n:id],all}";
  t.Insert(Need(t.Find(kRequire), kRequire) + 1,
           "// Imported characters (src/imported_edits.cpp): editable as the game's Guitar Heroes, kept out of the save.\n"
           "if imported_is_editable id = <id>\n"
           "    return struct{true}\n"
           "endif");
}

// has_custom_rocker_been_modified compares the profile's struct without a savegame (the shipped one) with the
// savegame's; a constant profile has one struct for every savegame, so for ours the built appearance is the shipped
// one (imported_original_appearances).
void PatchRockerModified(Text& t) {
  constexpr std::string_view kRequire = "RequireParams struct{[n:savegame,id],all}";
  t.Insert(Need(t.Find(kRequire), kRequire) + 1,
           "// Imported characters (src/imported_edits.cpp): their built appearance against the one in use.\n"
           "if imported_is_editable id = <id>\n"
           "    imported_built = ( ( $imported_original_appearances ) . <id> )\n"
           "    GenerateChecksumFromStruct #456D28D1 = <imported_built>\n"
           "    original_checksum = ( <structure_checksum> )\n"
           "    CharacterProfileGetStruct name = <id> savegame = <savegame>\n"
           "    GenerateChecksumFromStruct #456D28D1 = ( <profile_struct> . appearance )\n"
           "    if ( <original_checksum> != <structure_checksum> )\n"
           "        return struct{true}\n"
           "    endif\n"
           "    return struct{false}\n"
           "endif");
}

// restore_custom_musician_parts (Restablecer, reset_preset_character) sets the shipped struct again; for ours that is
// the built appearance, and GHWoRImportedProfileSetHook then takes the kept instruments away.
void PatchRestoreParts(Text& t) {
  constexpr std::string_view kRequire = "RequireParams struct{[n:savegame,id],all}";
  t.Insert(Need(t.Find(kRequire), kRequire) + 1,
           "// Imported characters (src/imported_edits.cpp): their built appearance back.\n"
           "if imported_is_editable id = <id>\n"
           "    imported_built = ( ( $imported_original_appearances ) . <id> )\n"
           "    CharacterProfileGetStruct name = <id>\n"
           "    CharacterProfileSetStruct name = <id> savegame = <savegame> profile_struct = { <profile_struct> appearance = <imported_built> }\n"
           "    return\n"
           "endif");
}

// ui_create_customize_character: a profile neither created nor a Guitar Hero would get Outfit; ours are full bodies,
// so their hub is a Guitar Hero's (the name, not focusable; Instrument; Save and exit).
void PatchCustomizeHub(Text& t) {
  constexpr std::string_view kFlags = "focusable_flags = { not_focusable }";
  t.Insert(Need(t.Find(kFlags), kFlags),
           "// Imported characters (src/imported_edits.cpp): a Guitar Hero's hub, without outfits.\n"
           "if imported_is_editable id = ( $cas_current_profile )\n"
           "    ghrocker = 1\n"
           "endif");
}

// ui_init_character_selection (entering the creator): its first level.
void PatchCreatorInit(Text& t) {
  constexpr std::string_view kRequire = "RequireParams struct{[n:device_num],all}";
  t.Insert(Need(t.Find(kRequire), kRequire) + 1,
           "// Imported characters (imported_creator_*): the Rocker Creator opens at its first level.\n"
           "Change struct{imported_creator_level=top}\n"
           "Change struct{imported_creator_focus=none}");
}

// ui_create_character_selection from the main menu, by game (imported_creator_*): the first level keeps CREAR ROCKERO,
// CREAR AVATAR and the created rockers, then GH WoR and the games with imported characters; GH WoR the game's other
// profiles (its Guitar Heroes) without ours; a game its characters; a character its variants, each the game's own
// element (choose_character_to_edit, change_character_focus). Each level is this script again (menu_refresh), the
// level in imported_creator_level; Back below the first level goes up one (imported_creator_back). Without
// from_main_menu (Quickplay+'s first entry) the game's flat list, without the imported profiles (kCreatorList).
constexpr std::string_view kCreatorBack = R"qb(// Imported characters (imported_creator_*): below the first level Back goes up a level.
imported_back_script = character_select_back_out
if GotParam struct{from_main_menu}
    if NOT imported_creator_at_top
        imported_back_script = imported_creator_back
    endif
endif)qb";

constexpr std::string_view kCreatorCreateItems = R"qb(// Imported characters (imported_creator_*): CREAR ROCKERO and CREAR AVATAR at the first level only.
imported_create_items = 1
if GotParam struct{from_main_menu}
    if NOT imported_creator_at_top
        imported_create_items = 0
    endif
endif
if ( <imported_create_items> = 1 ))qb";

// From Quickplay+'s first entry (main_menu_select_quickplay while quickplay_did_first_time_in is 0; no from_main_menu)
// the game's own list without ours, as the lobby's GH WoR list: each row is a character_selection_item, one of the
// game's 96 WindowElements, and every imported profile (songs' and kits' variants too) passed display_character_logic,
// so a library of ~90 profiles ran the pool out and crashed (docs/technical/quickplay-first-entry.md, local_docs/156).
constexpr std::string_view kCreatorList = R"qb(// Imported characters (imported_creator_*): the level's own profiles.
if GotParam struct{from_main_menu}
    imported_creator_list profile_list = <profile_list>
else
    // Quickplay+'s first entry: the game's own characters only (each row is one of its 96 WindowElements).
    if imported_rocker_menu_has_games
        imported_remove_from_list profile_list = <profile_list>
    endif
endif)qb";

constexpr std::string_view kCreatorItems = R"qb(// Imported characters (imported_creator_*): the first level's GH WoR and games, or a game's characters.
if GotParam struct{from_main_menu}
    imported_creator_add_items savegame = <savegame> menu_index = <menu_index> focus_index = <focus_index>
endif)qb";

void PatchCreatorList(Text& t) {
  constexpr std::string_view kMenu = "make_character_selection_menu {";
  constexpr std::string_view kBack = "pad_back_script = character_select_back_out";
  constexpr std::string_view kCanCreate = "<can_create_new_character> = 0";
  constexpr std::string_view kRoom = "if ( <array_size> < $max_num_create_a_rockers )";
  constexpr std::string_view kList = "CharacterProfileGetList savegame = <savegame>";
  constexpr std::string_view kSize = "GetArraySize <profile_list>";
  constexpr std::string_view kRepeat = "repeat <array_size>";
  constexpr std::string_view kName =
      "get_fullname_of_character savegame = <savegame> id = ( <profile_struct> . name ) profanity_allowed";
  // Back: the menu's pad_back_script from our choice.
  size_t i = Need(t.Find(kMenu), kMenu);
  if (!t.Is(i + 1, kBack)) throw Missing{std::string(kBack)};
  t[i + 1] = "pad_back_script = <imported_back_script>";
  t.Insert(i, kCreatorBack);
  // CREAR ROCKERO / CREAR AVATAR (the block from its `<can_create_new_character> = 0` to its if's endif) only at the
  // first level; below it the list's items start at 0.
  i = Need(t.Find(kCanCreate), kCanCreate);
  if (!t.Is(i + 1, kRoom)) throw Missing{std::string(kRoom)};
  const size_t room_end = BlockEnd(t, i + 1);
  t.Insert(room_end + 1, "else\n<menu_index> = 0\nendif");
  t.Insert(i, kCreatorCreateItems);
  // A profile of ours: its name as its text (get_localized_bio gives its like body's, another character's bio).
  i = Need(t.Find(kName), kName);
  t.Insert(i + 1,
           "// Imported characters (src/imported_edits.cpp): their name, not their like body's bio.\n"
           "if imported_is_editable id = <this_id>\n"
           "    bio = <fullname>\n"
           "endif");
  // The level's profiles, the loop over them skipped when there are none (a game's level), then our elements.
  i = Need(t.Find(kList), kList);
  t.Insert(i + 1, kCreatorList);
  i = Need(t.Find(kSize, i), kSize);
  const size_t end = Need(t.Find(kRepeat, i), kRepeat);
  t.Insert(end + 1, "endif\n" + std::string(kCreatorItems));
  t.Insert(i + 1, "if ( <array_size> > 0 )");
}

// band_lobby_select_rocker: a Guitar Hero of the game's goes to accept_gh_rocker ("Aceptar", "Editar rockero"), whose
// back is the game's list (select_rocker<i>, never built when the player came by our games level: an empty menu with
// no back). Ours go to imported_accept_rocker<i>, the same options with the back to their variants
// (imported_build_rocker_variants makes it).
void PatchLobbyAccept(Text& t) {
  constexpr std::string_view kGhRocker = "if is_ghrocker id = <character_id>";
  const size_t i = Need(t.Find(kGhRocker), kGhRocker);
  t.Insert(BlockEnd(t, i) + 1,
           "// Imported characters (src/imported_edits.cpp): accept or edit, back to the character's variants.\n"
           "if imported_is_editable id = <character_id>\n"
           "    FormatText checksumname = imported_accept \"imported_accept_rocker%i\" i = <submenu_index>\n"
           "    if StructureContains structure = ( $band_lobby_submenu_states ) <imported_accept>\n"
           "        <menu> = <imported_accept>\n"
           "        <choose_action> = Forward\n"
           "        <choose_script> = band_lobby_change_menu\n"
           "    endif\n"
           "endif");
}

// --- is_venue_unlocked (the imported venues, src/imported_venues.cpp) ------------------------------------------------
// An imported venue is unlocked, with no tag of its own in the save (setup_generalvenuetags never names it).
// Online with someone else they are locked: every player would need the venue (the lists, Party Play's and the random
// choices leave it out, band_lobby_pick_default_venue takes a venue of the game's). Alone in a lobby with online play
// on (an internet session too) they stay (imported_online_with_others).
//
// A venue of the game switched off in the launcher (ghwor_venues_off, src/venues.cpp) is locked: gone from the lobby's
// list, Party Play's pause menu and every venue the game picks itself. Always, with or without anything imported.
void PatchVenueUnlocked(Text& t) {
  constexpr std::string_view kDebug = "if NOT StructureContains structure = ( $LevelZones . <venue> ) debug_only";
  t.Insert(Need(t.Find(kDebug), kDebug),
           "// The game's venues switched off in the launcher (src/venues.cpp).\n"
           "if StructureContains structure = $ghwor_venues_off <venue>\n"
           "    return struct{false}\n"
           "endif");
  if (g_with_imports) t.Insert(Need(t.Find(kDebug), kDebug),
           "// Imported venues (src/imported_venues.cpp): unlocked, with no tag in the save; never online with others.\n"
           "if StructureContains structure = $imported_venue_ids <venue>\n"
           "    if imported_online_with_others\n"
           "        return struct{false}\n"
           "    endif\n"
           "    return struct{true}\n"
           "endif");
  // Last: the text holds kDebug's own line. A save that has opened two stages gave only those two in Quickplay.
  t.Insert(Need(t.Find(kDebug), kDebug),
           "// Every stage of the game open in Quickplay and Party Play (ghwor.all_stages); the save is not changed.\n"
           "if ( $ghwor_all_stages = 1 )\n"
           "    if NOT StructureContains structure = ( $LevelZones . <venue> ) debug_only\n"
           "        return struct{true}\n"
           "    endif\n"
           "endif");
}

// --- is_moment_flag_enabled (a clip's VenueFlags in an imported venue) ----------------------------------------------
// Band_PlayClip drops a clip one of whose VenueFlags the venue does not enable; WoR's zones enable them through a global
// of their own QB, venue_moment_flags (OutsideNode in seven of them, VenueInteraction, the Final Battle's Ampzilla,
// in eight), which no other game's zone has. Without it 423 clips of 67 of WoR's songs never played in an
// imported venue (Bohemian Rhapsody's operatic section and its four faces among them; local_docs/130). An imported
// venue enables OutsideNode (the band gathered at one member's start node), as WoR's own stages do.
constexpr std::string_view kMomentFlags = R"qb(// Imported venues (local_docs/130): OutsideNode, as WoR's own stages enable it.
if GetPakManCurrentName struct{map=zones}
    FormatText checksumname = imported_zone "%s" s = <pakname>
    if StructureContains structure = $imported_venue_zones <imported_zone>
        if ( <flag> = OutsideNode )
            return struct{true}
        endif
        return struct{false}
    endif
endif)qb";

void PatchMomentFlag(Text& t) {
  constexpr std::string_view kExists = "if GlobalExists struct{name=venue_moment_flags,type=array}";
  t.Insert(Need(t.Find(kExists), kExists), kMomentFlags);
}

// --- band_lobby_build_select_venue_submenu (the venue menu by game) --------------------------------------------------
// With imported venues it opens our games level (kVenueScripts); with wor_list (its "GH WoR" element) the game's own
// list, whose back goes to the games level.
constexpr std::string_view kVenueGamesFirst = R"qb(// Imported venues (src/imported_venues.cpp): the games level first (online with others only the game's list).
if NOT GotParam struct{wor_list}
    if NOT imported_online_with_others
        if imported_venue_menu_has_games
            imported_build_venue_games player = <player> submenu_index = <submenu_index>
            return
        endif
    endif
endif)qb";

constexpr std::string_view kVenueWorBack = R"qb(if GotParam struct{wor_list}
    // An imported venue is not in this list: no focus on it (the game's search would end past the last element).
    current_venue = ( $g_band_lobby_current_level )
    if StructureContains structure = $imported_venue_ids <current_venue>
        venue_options = {
            options = <array>
            add_shortcuts = 1
            title = qs'2734D9A3'
        }
    endif
    FormatText checksumname = games_menu "imported_venue_games%i" i = <submenu_index>
    AddParam structure_name = venue_options name = back_script value = band_lobby_change_menu
    AddParam structure_name = venue_options name = back_params value = { menu = <games_menu> action = back player = <player> submenu_index = <submenu_index> }
endif)qb";

void PatchVenueMenu(Text& t) {
  constexpr std::string_view kCheck = "check_venue_unlocks";
  constexpr std::string_view kState = "<submenu_states> = { <submenu_states> select_venue = <venue_options> }";
  t.Insert(Need(t.Find(kCheck), kCheck), kVenueGamesFirst);
  t.Insert(Need(t.Find(kState), kState), kVenueWorBack);
}

// --- quickplay_choose_random_venue (the random venue: the game's start, Party Play's start and changes) ---------------
// The game draws among LevelZoneArray's venues unlocked and switched on, at random each time. Our draw
// (kVenueDrawScripts, always): the imported venues switched on join them (not online with someone else), a venue with
// an encore entry once (then its encore stage half the time), and no venue comes twice until every one has had its turn
// (ghwor_venue_bag; Gustavo, 2026-12-21: "Sí, con la bolsa justa"; local_docs/179 decision 9, local_docs/191).
void PatchRandomVenue(Text& t);  // the port's: more numbers drawn first
void PatchVenueDraw(Text& t) {
  constexpr std::string_view kCount = "GetArraySize <unlocked_levels>";
  constexpr std::string_view kChange = "Change current_level = ( <unlocked_levels> [ <random_int> ] )";
  t.Insert(Need(t.Find(kChange), kChange) + 1,
           "// The venue drawn into this round's bag; an imported venue's encore stage half the time (local_docs/191).\n"
           "ghwor_venue_draw_chosen");
  t.Insert(Need(t.Find(kCount), kCount),
           "// The imported venues too, and the venues not drawn yet this round (local_docs/191).\n"
           "ghwor_venue_draw_candidates levels = <unlocked_levels> allow_current_venue = <allow_current_venue>\n"
           "<unlocked_levels> = <levels>");
  PatchRandomVenue(t);  // one entry a script: both changes in this one
}

// --- debug_menu_build_change_venue_menu, its name builder (the debug menu's In Game > Change Venue) ------------------
// Issue #31: the list was LevelZoneArray's, which has no imported venue. Every imported entry (the encore ones too)
// after the game's; choosing one is the game's debug_select_venue, which loads it and plays the song again in it.
constexpr std::string_view kDebugVenues = R"qb(// The imported venues (local_docs/191, issue #31), each entry, after the game's.
games = ( ( $imported_venue_menu ) . games )
GetArraySize <games>
if ( <array_size> > 0 )
    num_games = <array_size>
    g = 0
    begin
        venues = ( ( <games> [ <g> ] ) . venues )
        GetArraySize <venues>
        if ( <array_size> > 0 )
            num_venues = <array_size>
            i = 0
            begin
                level_checksum = ( ( <venues> [ <i> ] ) . id )
                AddArrayElement array = <array> element = { level_checksum = <level_checksum> }
                i = ( <i> + 1 )
            repeat <num_venues>
        endif
        g = ( <g> + 1 )
    repeat <num_games>
endif)qb";

void PatchDebugVenues(Text& t) {
  constexpr std::string_view kReturn = "return item_params = <array>";
  t.Insert(Need(t.Find(kReturn), kReturn), kDebugVenues);
}

void PatchDebugVenueName(Text& t) {
  constexpr std::string_view kReturn = "return name = <level_name>";
  t.Insert(Need(t.Find(kReturn), kReturn),
           "// An imported venue's encore entry (local_docs/191): its title and zone are the normal one's.\n"
           "if StructureContains structure = $imported_venue_encore_zones <level_checksum>\n"
           "    FormatText textname = level_name qs\"%a %b\" a = <level_name> b = \"(Encore)\"\n"
           "endif");
}

// --- freeplay_pause_generate_entries_venue, create_freeplay_menu (Party Play's venue menu by game) -------------------
// Party Play's pause menu (Options > Venue) listed LevelZoneArray only, which has no imported venue: Gustavo saw two
// venues there, the two his profile's Quest had unlocked, while the lobby had every imported one (local_docs/191).
// With imported venues it opens our games level (kVenueScripts' ghwor_freeplay_venue_*); wor_list is the game's list.
constexpr std::string_view kFreeplayVenueGames = R"qb(// Imported venues (local_docs/191): the games level first, as the lobby's.
if NOT GotParam struct{wor_list}
    if NOT imported_online_with_others
        if imported_venue_menu_has_games
            ghwor_freeplay_venue_games player = <player>
            return menu_focus_idx = <menu_focus_idx> menu_entries = <menu_entries>
        endif
    endif
endif)qb";

void PatchFreeplayVenueMenu(Text& t) { t.Insert(1, kFreeplayVenueGames); }

// The game scrolls the menu (seven entries or more) and places it for that only in its venue state: our levels too.
constexpr std::string_view kFreeplayVenueStates = R"qb(// Our venue levels (local_docs/191) scroll as the game's venue list.
<venue_menu> = 0
if ( <menu_state> = venue )
    <venue_menu> = 1
elseif ( <menu_state> = ghwor_venue_wor )
    <venue_menu> = 1
elseif ( <menu_state> = ghwor_venue_list )
    <venue_menu> = 1
endif)qb";

void PatchFreeplayMenu(Text& t) {
  constexpr std::string_view kScroll =
      "if ( <menu_state> = venue AND <num_menu_entries> >= <min_entries_for_scrolling> )";
  constexpr std::string_view kPlace = "if ( <menu_state> = venue )";
  t[Need(t.Find(kScroll), kScroll)] = "if ( <venue_menu> = 1 AND <num_menu_entries> >= <min_entries_for_scrolling> )";
  t[Need(t.Find(kPlace), kPlace)] = "if ( <venue_menu> = 1 )";
  t.Insert(1, kFreeplayVenueStates);
}

// --- create_crowd_models (the imported venues' 2D crowd) -------------------------------------------------------------
// The impostor crowd's layout is a global config (WoR: 4 peds rendered side by side into a 1024x512 base); a venue of
// another game has billboards whose texture coordinates address its own game's layout (GH5's 8 peds of a 1536 base),
// and create_crowd_models asserts and stops on 8 models against 4 viewports. Our venues name their game's config
// (imported_venue_crowd_configs, the C++'s), which WoR still holds.
constexpr std::string_view kCrowdConfig = R"qb(// Imported venues (src/imported_venues.cpp): the crowd layout of the venue's own game.
FormatText checksumname = imported_zone "%s" s = <pakname>
if StructureContains structure = $imported_venue_crowd_configs <imported_zone>
    crowd_config = ( $imported_venue_crowd_configs . <imported_zone> )
endif)qb";

void PatchCrowdModels(Text& t) {
  constexpr std::string_view kStyle = "base_style = ( $ <crowd_config> . base_viewport_params . style )";
  constexpr std::string_view kDisabled = "if ( $disable_crowd = 1 )";
  t.Insert(Need(t.Find(kStyle), kStyle), kCrowdConfig);
  // crowd_control animates the members of g_crowd_members (WoR's: crowd1..crowd4 and its 3D crowd's); first, before
  // the script's early returns, the list for this zone's config (imported_crowd_members_update, kVenueScripts):
  // GH5's 8 peds for its venues, WoR's own list again for WoR's.
  t.Insert(Need(t.Find(kDisabled), kDisabled),
           "// Imported venues (src/imported_venues.cpp): the crowd members for this zone's config.\n"
           "imported_crowd_members_update");
}

// --- The encore stage (the imported venues in imported_venue_encore_zones) -------------------------------------------
// GH5 and Band Hero build a venue's encore stage in the career's encore transition: the song starts with the flags
// LS_ENCORE_POST on / LS_ENCORE_PRE off (Progression_SetProgressionNodeFlags, is_encore_song), which make and kill
// the nodes created on them, then <zone>_Encore_Transition plays (its cameras and its script table: the zone's
// <zone>_CreateEncore when it has one, The Golden Gate's battleship sailing in, Neon Oasis' riser rising, the
// table's closing script) and Transition_Play marks it played (encore_transitioned_played); a song after it starts
// with the transition restartencore (<zone>_RestartEncore_TransitionSetup: the stage as after the encore). WoR has
// the same pieces and never plays an imported zone's encore. An entry in imported_venue_encore_zones plays it at its
// first song (Transition_SelectTransition, where WoR's own debug_encore does), with the encore's flags at every song
// (Progression_SetProgressionNodeFlags, run by guitar_support_init_players before Transition_Play); the songs after
// it, a retry included, start with restartencore as in GH5. (Running each zone's CreateEncore by itself was wrong:
// The Golden Gate's is called by nothing in GH5 and makes a transition ship at the stage's centre.)
// The entries are LevelZones keys ($current_level), not zones (local_docs/110 "Normal and encore"): a venue whose
// encore changes its stage is listed twice, its normal entry (the stage of its own game's Quickplay: Tushino's flags)
// and its "(Encore)" entry, <id>_encore, both loading the same zone.
void PatchTransitionSelect(Text& t) {
  constexpr std::string_view kPlayed = "if ( $encore_transitioned_played = true )";
  t.Insert(Need(t.Find(kPlayed), kPlayed),
           "// Imported venues (src/imported_venues.cpp): one with its encore stage plays its encore transition first.\n"
           "// Never online with others (WoR's own Transition_SelectEncoreTransition: never online): each machine plays\n"
           "// its transition after start_gem_scroller's net sync, so another transition on one would start its song\n"
           "// later. Alone in an internet session (a lobby with online play on) it plays.\n"
           "// The venue's normal entry (local_docs/110): the same zone may still say its encore was played (the\n"
           "// (Encore) entry before it; Load_Venue keeps a zone already loaded): the normal stage's intro.\n"
           "if StructureContains structure = $imported_venue_ids ( $current_level )\n"
           "    if NOT StructureContains structure = $imported_venue_encore_zones ( $current_level )\n"
           "        Change struct{encore_transitioned_played=false}\n"
           "    endif\n"
           "endif\n"
           "if NOT imported_online_with_others\n"
           "    if StructureContains structure = $imported_venue_encore_zones ( $current_level )\n"
           "        if NOT ( $encore_transitioned_played = true )\n"
           "            // ghwor_imported_encore_intro = false: the stage as after the encore from the first song.\n"
           "            if ( $imported_venue_encore_intro = 1 )\n"
           "                Change struct{current_transition=encore}\n"
           "            else\n"
           "                Change struct{current_transition=restartencore}\n"
           "            endif\n"
           "            return\n"
           "        endif\n"
           "    endif\n"
           "endif");
}

// GH Metallica's Tushino has a second encore stage (local_docs/110 "The orchestra"): its own
// Progression_SetProgressionNodeFlags turns LS_ENCORE_POST2 on in place of LS_ENCORE_POST for No Leaf Clover at
// Tushino (its career encore song): the S&M orchestra and the second flags; LS_ENCORE_POST's three screens were never
// seen there. WoR has no such flag (our Load_Venue makes it). An encore entry in imported_venue_encore_post2 (the
// definitions' encore_flag = LS_ENCORE_POST2) has POST2 in place of POST. POST2 is turned off only where it is not
// wanted: the next song of the same entry keeps the orchestra it has (0 then 1 would kill and make it again).
// GH Metallica's stage gear (local_docs/110 "The stage gear"): the same script of GH Metallica's sets, at every song,
// flags its venues make nodes from (createdfromvariable) and WoR never makes (our Load_Venue makes them):
// ls_perf_openingact (the opening act's amps, OPEN_RavenAmps, in 8 venues) off for a Metallica song,
// LS_PERF_METALLICA on then (no node of ours), ls_perf_standard (Meadowlands' and The Forum's stage monitors) on and
// ls_perf_round / _m1.._m8 / _v (their cables and 8 mic stands in the round) on for a song with in_the_round. The band
// stands in the round with GH Metallica's own capture of those 6 songs (Battery, Master of Puppets ...): the round
// stage for such a song (its props' in_the_round, WoR keeps it) in a venue whose LevelZones entry has in_the_round (the
// definitions' in_the_round=1: Meadowlands and The Forum, as in GH Metallica), imported_round_now = 1 meanwhile for
// the song's own changes of it (imported_round_node_flag; local_docs/115). A Metallica song by its artist,
// qs"Metallica" (WoR's props of GH Metallica's songs have no band field). The song from Playlist_GetCurrentSong, as
// the game's scripts take it (a bare $current_song crashed the venue's load).
constexpr std::string_view kStageGear = R"qb(// Imported venues (src/imported_venues.cpp): GH Metallica's stage gear, the standard or the round stage and the
// opening act's amps.
Playlist_GetCurrentSong
imported_song = <current_song>
imported_metallica = 0
imported_round = 0
if NOT ( <imported_song> = null OR <imported_song> = none )
    if FastStructureContains structure = $gh_songlist_props name = <imported_song>
        if StructureContains structure = ( $gh_songlist_props . <imported_song> ) artist
            if ( ( $gh_songlist_props . <imported_song> . artist ) = qs"Metallica" )
                imported_metallica = 1
            endif
        endif
        if StructureContains structure = ( $gh_songlist_props . <imported_song> ) in_the_round
            if ( ( $gh_songlist_props . <imported_song> . in_the_round ) = 1 )
                if StructureContains structure = ( $LevelZones . $current_level ) in_the_round
                    imported_round = 1
                endif
            endif
        endif
    endif
endif
Change imported_round_now = <imported_round>
if ( <imported_round> = 1 )
    ChangeNodeFlag struct{ls_perf_standard,0}
    ChangeNodeFlag struct{ls_perf_round,1}
    ChangeNodeFlag struct{ls_perf_round_m1,1}
    ChangeNodeFlag struct{ls_perf_round_m2,1}
    ChangeNodeFlag struct{ls_perf_round_m3,1}
    ChangeNodeFlag struct{ls_perf_round_m4,1}
    ChangeNodeFlag struct{ls_perf_round_m5,1}
    ChangeNodeFlag struct{ls_perf_round_m6,1}
    ChangeNodeFlag struct{ls_perf_round_m7,1}
    ChangeNodeFlag struct{ls_perf_round_m8,1}
else
    ChangeNodeFlag struct{ls_perf_standard,1}
    ChangeNodeFlag struct{ls_perf_round,0}
    ChangeNodeFlag struct{ls_perf_round_m1,0}
    ChangeNodeFlag struct{ls_perf_round_m2,0}
    ChangeNodeFlag struct{ls_perf_round_m3,0}
    ChangeNodeFlag struct{ls_perf_round_m4,0}
    ChangeNodeFlag struct{ls_perf_round_m5,0}
    ChangeNodeFlag struct{ls_perf_round_m6,0}
    ChangeNodeFlag struct{ls_perf_round_m7,0}
    ChangeNodeFlag struct{ls_perf_round_m8,0}
endif
ChangeNodeFlag struct{ls_perf_round_v,0}
if ( <imported_metallica> = 1 )
    ChangeNodeFlag struct{ls_perf_openingact,0}
    ChangeNodeFlag struct{LS_PERF_METALLICA,1}
else
    ChangeNodeFlag struct{ls_perf_openingact,1}
    ChangeNodeFlag struct{LS_PERF_METALLICA,0}
endif)qb";

void PatchProgressionFlags(Text& t) {
  constexpr std::string_view kBranch = "if ( <ls_encore> = 1 )";
  constexpr std::string_view kPost = "ChangeNodeFlag struct{LS_ENCORE_POST,1}";
  const size_t branch = Need(t.Find(kBranch), kBranch);
  const size_t post = Need(t.Find(kPost, branch), kPost);
  t[post] =
      "if ( <imported_post2> = 1 )\n"
      "    ChangeNodeFlag struct{LS_ENCORE_POST,0}\n"
      "    ChangeNodeFlag struct{LS_ENCORE_POST2,1}\n"
      "else\n"
      "    ChangeNodeFlag struct{LS_ENCORE_POST,1}\n"
      "endif";
  constexpr std::string_view kZoneSetup = "GetPakManCurrentName struct{map=zones}";
  t.Insert(Need(t.Find(kZoneSetup), kZoneSetup), kStageGear);
  t.Insert(branch,
           "// Imported venues (src/imported_venues.cpp): one with its encore stage has the encore's flags (online with\n"
           "// others the normal stage: no encore transition there, see Transition_SelectTransition's insertion).\n"
           "imported_post2 = 0\n"
           "if NOT imported_online_with_others\n"
           "    if StructureContains structure = $imported_venue_encore_zones ( $current_level )\n"
           "        ls_encore = 1\n"
           "        if StructureContains structure = $imported_venue_encore_post2 ( $current_level )\n"
           "            imported_post2 = 1\n"
           "        endif\n"
           "    endif\n"
           "endif\n"
           "if ( <imported_post2> = 0 )\n"
           "    ChangeNodeFlag struct{LS_ENCORE_POST2,0}\n"
           "endif");
}

// A zone's own <zone>_<type>_TransitionSetup comes with its zone; an imported zone may need more at a transition's
// start (Tushino's hangar doors open for its orchestra in the songs after its encore, local_docs/110 "The orchestra"):
// the converter writes <zone>_imported_<type>_TransitionSetup into the zone's own QB file, run after the zone's.
void PatchTransitionPlay(Text& t) {
  constexpr std::string_view kOffset = "Transition_FindTimeOffset <...>";
  t.Insert(Need(t.Find(kOffset), kOffset),
           "// Imported venues (src/imported_venues.cpp): a converted zone's own additions to the transition's setup.\n"
           "FormatText checksumname = event \"%s_imported_%p_TransitionSetup\" p = <type_textnl> s = <pakname>\n"
           "if ScriptExists <event>\n"
           "    SpawnScriptNow <event>\n"
           "endif");
}

// Load_Venue keeps a zone already loaded (Transitions_ResetZone only). Between a venue's normal and "(Encore)" entries
// (the same zone) that kept what the encore's animation moved or broke: Tushino's doors open for an orchestra that is
// not there, Meadowlands' stage wrecked (Gustavo, local_docs/110 "Normal and encore"). Going to another imported entry
// with the zone loaded, it is unloaded first with Load_Venue's own steps for another zone, and then loaded again;
// imported_loaded_level is the entry Load_Venue last loaded. A song again in the same entry loads nothing.
constexpr std::string_view kLoadVenue = R"qb(// Imported venues (src/imported_venues.cpp): GH Metallica's node flags WoR never makes (Tushino's orchestra, the
// stage gear; our Progression_SetProgressionNodeFlags), all at once: before the zone's nodes are loaded, since a node
// is listed under its flag as it loads. (CreateNodeFlag on a flag already there would set it to 0.)
if NOT NodeFlagExists struct{LS_ENCORE_POST2}
    CreateNodeFlag struct{LS_ENCORE_POST2}
    CreateNodeFlag struct{ls_perf_standard}
    CreateNodeFlag struct{ls_perf_round}
    CreateNodeFlag struct{ls_perf_round_m1}
    CreateNodeFlag struct{ls_perf_round_m2}
    CreateNodeFlag struct{ls_perf_round_m3}
    CreateNodeFlag struct{ls_perf_round_m4}
    CreateNodeFlag struct{ls_perf_round_m5}
    CreateNodeFlag struct{ls_perf_round_m6}
    CreateNodeFlag struct{ls_perf_round_m7}
    CreateNodeFlag struct{ls_perf_round_m8}
    CreateNodeFlag struct{ls_perf_round_v}
    CreateNodeFlag struct{ls_perf_openingact}
    CreateNodeFlag struct{LS_PERF_METALLICA}
endif
// Imported venues (src/imported_venues.cpp): another entry of the same zone (normal / encore) loads it again.
if GotParam struct{pak}
    if ( <pak> = ( ( $LevelZones . $current_level ) . zone ) )
        if NOT ( $current_level = $imported_loaded_level )
            if StructureContains structure = $imported_venue_ids ( $current_level )
                Change struct{encore_transitioned_played=false}
                LightShow_SetMapping struct{Clear}
                Destroy_Crowd_Models
                destroy_movie_viewport
                EngineCleanupLevel
                SetPakManCurrentBlock map = zones pak = none block_scripts = <block_scripts>
                RemoveParameter struct{pak}
            endif
        endif
    endif
endif
Change imported_loaded_level = ( $current_level ))qb";

void PatchLoadVenue(Text& t) {
  constexpr std::string_view kGotPak = "if GotParam struct{pak}";
  t.Insert(Need(t.Find(kGotPak), kGotPak), kLoadVenue);
}

// A song's start calls Load_Venue (venue_system_init) only when the zone loaded is not the entry's: start_gem_scroller
// and ensure_current_venue_is_loaded compare the zones, so going from a venue's "(Encore)" entry to its normal one
// loaded nothing (a temporary trace: Load_Venue not run; local_docs/110). For another imported entry of the zone loaded
// their <pak> is made another name, and our Load_Venue (above) unloads the zone and loads it again.
constexpr std::string_view kSameZoneEntry = R"qb(// Imported venues (src/imported_venues.cpp): another entry of the same zone (normal / encore) loads it again.
if ( <pak> = ( ( $LevelZones . $current_level ) . zone ) )
    if NOT ( $current_level = $imported_loaded_level )
        if StructureContains structure = $imported_venue_ids ( $current_level )
            pak = imported_other_entry
        endif
    endif
endif)qb";

void PatchZoneCompare(Text& t) {
  constexpr std::string_view kCompare = "if NOT ( <pak> = ( ( $LevelZones . $current_level ) . zone ) )";
  t.Insert(Need(t.Find(kCompare), kCompare), kSameZoneEntry);
}

// start_gem_scroller: the music not started yet (the lyrics' display waits for it, below), and the zone's compare.
// How far a song's start comes (src/phone_page.cpp writes each step to the log): a song added while the game runs
// stopped between its chart and its music (24 December 2026), with nothing in the log.
std::string StartStep(int step) {
  return "if ( $ghwor_start_" + std::to_string(step) + " = 1 )\nendif";
}

void PatchLoadSong(Text& t) {
  int step = 1;
  for (const std::string_view line : {"load_songqpak song_name = <song>", "LoadDrumKitAll percussion = 0", "SongAudioInit",
                                      "cache_song_end_time"}) {
    t.Insert(Need(t.Find(line, 0, true), line) + 1, StartStep(step++));
  }
}

void PatchGemScrollerStart(Text& t) {
  constexpr std::string_view kLoad = "guitar_support_load_song", kStream = "Change struct{g_start_streamload=1}";
  t.Insert(Need(t.Find(kLoad, 0, true), kLoad), StartStep(5));
  t.Insert(Need(t.Find(kStream, 0, true), kStream) + 1, StartStep(6));
  t.Insert(1, "// The music not started yet: the lyrics' display stays hidden until it does (local_docs/191).\n"
              "Change ghwor_music_started = 0");
  if (g_with_imports) PatchZoneCompare(t);
}

// The band lobby's venue line shows LevelZones' title: an encore entry's gets " (Encore)" as the venue menu's does.
void PatchVenueText(Text& t) {
  constexpr std::string_view kReturn = "return text_params = { a = <venue> }";
  t.Insert(Need(t.Find(kReturn), kReturn),
           "// Imported venues (src/imported_venues.cpp): an encore entry, \"<title> (Encore)\" (local_docs/110).\n"
           "if StructureContains structure = $imported_venue_encore_zones ( $g_band_lobby_current_level )\n"
           "    FormatText textname = venue qs\"%a %b\" a = <venue> b = \"(Encore)\"\n"
           "endif");
}

// WoR plays the encore transition for its career's transformations: its Common_Encore_Transition (a moments camera,
// no play_intro, EndWithScript = end_song_after_transformation) ended the song as the encore ended (0 notes, "You
// rock!") and the highway never came in. In an imported venue with its encore stage Transition_GetProps gives GH5's
// (imported_common_encore_transition, src/imported_venues.cpp): the encore cameras, play_intro, no end.
void PatchTransitionProps(Text& t) {
  constexpr std::string_view kReturn = "return type_textnl = <type_textnl> common_type_textnl = <common_type_textnl> "
                                       "Transition_Props = <Transition_Props> Common_Transition_Props = "
                                       "<Common_Transition_Props>";
  t.Insert(Need(t.Find(kReturn), kReturn),
           "// Imported venues (src/imported_venues.cpp): GH5's common encore steps.\n"
           "if ( <Common_Transition_Props> = Common_Encore_Transition )\n"
           "    if StructureContains structure = $imported_venue_encore_zones ( $current_level )\n"
           "        Common_Transition_Props = imported_common_encore_transition\n"
           "    endif\n"
           "endif");
}

// scriptevents_iterator takes the encore for a transformation too: the rocker transformation's script events in place
// of the intro's, and the song's own never run (the song played without its highway). In an imported venue with its
// encore stage the encore is a song's intro: both checks leave it.
void PatchScriptEvents(Text& t) {
  constexpr std::string_view kEncore = "if ( $current_transition = encore )";
  const size_t first = Need(t.Find(kEncore), kEncore);
  const size_t second = Need(t.Find(kEncore, first + 1), kEncore);
  t[first] = "if ( $current_transition = encore AND <imported_encore> = 0 )";
  t[second] = "if ( $current_transition = encore AND <imported_encore> = 0 )";
  t.Insert(first,
           "// Imported venues (src/imported_venues.cpp): GH5's encore is the song's intro, not a transformation.\n"
           "imported_encore = 0\n"
           "if StructureContains structure = $imported_venue_encore_zones ( $current_level )\n"
           "    imported_encore = 1\n"
           "endif");
}

// --- Band_PlayClip (an imported venue's band clips) -------------------------------------------------------------------
// GH Metallica's encores move the band with a clip of its own (Song_Loading_Metallica: each member's encore animation,
// the hands following it instead of the instrument); WoR's Band_PlayClip reads only the new clip format and, without
// intro_event, only a song's globals: it returned, and the band stood without its encore animation, the arms' IK
// stretching the hands to the instruments (Gustavo, local_docs/104 "The band's encore"). The converter writes the clip
// in WoR's format as a global of the zone's QB file and calls it with the flag imported_clip, which takes it from
// there (intro_event's path would also change the cameras to the moments' array).
constexpr std::string_view kImportedClip = R"qb(// Imported venues (src/imported_venues.cpp): a band clip of the venue's own game, a global of its zone.
if GotParam struct{imported_clip}
    if NOT GlobalExists name = <clip> type = structure
        return
    endif
    element = ( $ <clip> )
else)qb";

// The imported songs' motion capture (local_docs/108): GH Metallica's and GH Van Halen's clips are in the old format
// (startnodes, anims, arms, cameras without slots), which WoR's Band_PlayClip_New_CFunc does not read: the clip was
// skipped and the band played its loops. imported_clip_from_old turns one into WoR's format when its animations are
// loaded (the importer puts them in the song pak, as the community's GH Van Halen export does: the game finds a
// downloaded song's files only by what its manifest names, so a pak of their own was never found); without them the
// clip is skipped as before.
constexpr std::string_view kOldClip = R"qb(// Imported songs (local_docs/108): an old-format clip (GH Metallica's, GH Van Halen's) in WoR's format.
if NOT StructureContains struct{structure=element,characters}
    if StructureContains struct{structure=element,anims}
        imported_clip_from_old element = <element>
        if GotParam struct{imported_converted}
            element = <imported_converted>
            imported_capture_clip = 1
        endif
    endif
endif)qb";

// The imported songs' motion capture cameras (local_docs/107 section 5): a song's clip that is played marks its members
// as an imported capture's or not (imported_mark_capture_clip, kSongScripts), which
// imported_camera_request (kVenueScripts) reads in an imported venue. Not a transition's clip (intro_event) nor a
// venue's (imported_clip).
constexpr std::string_view kMarkCapture = R"qb(// Imported songs (local_docs/107 section 5): its members marked as an imported capture's or not.
if NOT GotParam struct{intro_event}
    if NOT GotParam struct{imported_clip}
        imported_mark_capture_clip element = <element> converted = <imported_capture_clip>
    endif
endif)qb";

// An old-format clip's drummer cameras (GH Metallica's drummercameras; local_docs/108 section 16), once the clip is
// played: GH Metallica's Band_PlayClip_CFunc ran ClipPlayDrummerCamera for each, its anim on the drummer's own mocap
// camera (the camera notes 25 / 26, Drummer_Mocap01 / 02), not on a moment slot. imported_clip_from_old keeps them as
// imported_drummer_cameras.
constexpr std::string_view kDrummerCameras = R"qb(// Imported songs (local_docs/108 section 16): the drummer's own capture cameras.
if StructureContains struct{structure=element,imported_drummer_cameras}
    imported_play_drummer_cameras anims = ( <element> . imported_drummer_cameras )
endif)qb";

bool g_song_mocap = true;

void PatchBandPlayClip(Text& t) {
  constexpr std::string_view kSong = "if NOT songglobalexists name = <clip> type = structure";
  constexpr std::string_view kGet = "getsongglobal name = <clip>";
  constexpr std::string_view kEventTime = "if NOT GotParam struct{event_time}";
  constexpr std::string_view kDropped = "if ( <clip_dropped> = true )";
  const size_t song = Need(t.Find(kSong), kSong);
  const size_t get = Need(t.Find(kGet, song + 1), kGet);
  const size_t event_time = Need(t.Find(kEventTime, get + 1), kEventTime);
  const size_t dropped = Need(t.Find(kDropped, event_time + 1), kDropped);
  const size_t dropped_end = Need(t.Find("endif", dropped + 1), "endif");
  t.Insert(dropped_end + 1, kMarkCapture);
  if (g_song_mocap) t.Insert(dropped_end + 1, kDrummerCameras);
  if (g_song_mocap) t.Insert(event_time, kOldClip);
  t.Insert(event_time, "imported_capture_clip = 0");
  t.Insert(get + 1, "endif");
  t.Insert(song, kImportedClip);
}

// --- Downloads_EnumContent (the imported songs' folders first) -------------------------------------------------------
// The game finds a downloaded song's files in the folder whose manifest names the song, the first folder resolved
// keeping it: the disc's known_dlc_manifest first (the official GH5-era packages), then the others' own manifests in a
// random order. A song imported from the player's disc (under WoR's own name, the official one's) and also in an
// official or a community package was found in that package, at random (local_docs/108: an SDK that hid the other's
// files made the game report it damaged). Ours are resolved first, by their own manifests, the same way.
void PatchDownloadsEnum(Text& t) {
  constexpr std::string_view kKnown =
      "ContentFolderManager struct{func=resolve_folders_using_manifest,manifest_array_name=known_dlc_manifest}";
  const size_t known = Need(t.Find(kKnown), kKnown);
  t.Insert(known,
           "// Imported songs (local_docs/108): their folders resolved first, so their songs are found in them.\n"
           "imported_resolve_song_folders");
  // Marks for the start's timing (src/boot_timing.cpp): a global read in a condition that never holds, seen by the
  // script interpreter's hook. Left out, without a word, where the line they stand before is not found.
  constexpr std::string_view kStarts = "Downloads_UnloadContent";
  constexpr std::string_view kResolved = "PopUnsafeForShutdown struct{context=EnumContentFiles}";
  if (const auto at = t.Find(kStarts)) {
    t.Insert(*at, "if ( $autolaunch_go = 999999 )\n    ghwor_boot_mark = 1\nendif");
  }
  if (const auto at = t.Find(kResolved)) {
    t.Insert(*at, "if ( $g_skip_intro_movie = 999999 )\n    ghwor_boot_mark = 2\nendif");
  }
  if (const auto at = t.Find("Downloads_PostEnumContent")) {
    t.Insert(*at + 1, "if ( $g_skip_social_networks = 999999 )\n    ghwor_boot_mark = 3\nendif");
  }
}

// --- is_song_downloaded (the imported songs switched off) -------------------------------------------------------------
// The launcher switches an imported song off (DLC > Import, a game's songs; imported_songs_off): the song list, the
// setlists and online play take it as not downloaded, as a package that is not there.
void PatchSongDownloaded(Text& t) {
  constexpr std::string_view kDisabled = "if ( $disable_downloaded_songs = 0 )";
  const size_t i = Need(t.Find(kDisabled), kDisabled);
  t.Insert(i,
           "// Imported songs switched off in the launcher (imported_songs_off, src/imported_characters.cpp).\n"
           "if StructureContains structure = $imported_songs_off <song_checksum>\n"
           "    return struct{download=1,patched=0,false}\n"
           "endif");
}

// --- create_visualizer (the imported venues' screens) ----------------------------------------------------------------
// The venue's visualizer (an audio-driven preset drawn into the zone's texture tex\zones\Z_visualizer\OG_visualizer.dds,
// on its screens) is made only for the zones of venues_requiring_visualizer, which names WoR's: a venue of another game
// whose screens showed it there (imported_venue_visualizer_zones) keeps it. Its presets are the game's own or the
// zone's (its <zone>_visualizer_banks; the converter adds the ones WoR lacks).
void PatchCreateVisualizer(Text& t) {
  constexpr std::string_view kList = "if NOT ArrayContains array = ( $venues_requiring_visualizer ) contains = <pak>";
  const size_t i = Need(t.Find(kList), kList);
  t.Insert(i + 1,
           "    // Imported venues (src/imported_venues.cpp): one whose screens showed the visualizer keeps it.\n"
           "    if NOT StructureContains structure = $imported_venue_visualizer_zones <pak>");
  const size_t end = Need(t.Find("endif", i + 2), "endif");
  t.Insert(end, "    endif");
}

// The jumbotron (create_jumbotron, from create_movie_viewport): the band's close-up cameras drawn into the zone's
// screens' texture, jumbotron_viewport_params.textureasset, when the zone's texture dictionary holds it. WoR's (and
// GH5's) is tex\zones\Metalfest\JG_MF_TVScreen_D.dds; GH Van Halen's screens use tex\JumboTronScreen_D.dds, so they
// kept that texture's bars (Dallas; local_docs/102). An imported venue's own texture (imported_venue_jumbotrons, the
// definitions' jumbotron=) is used instead.
void PatchCreateJumbotron(Text& t) {
  constexpr std::string_view kParams = "AddParams ( $ <jumbotron> )";
  t.Insert(Need(t.Find(kParams), kParams) + 1,
           "// Imported venues (src/imported_venues.cpp): the screens' texture of the venue's own game.\n"
           "FormatText checksumname = imported_zone \"%s\" s = <pakname>\n"
           "if StructureContains structure = $imported_venue_jumbotrons <imported_zone>\n"
           "    textureasset = ( $imported_venue_jumbotrons . <imported_zone> )\n"
           "endif");
}

// The jumbotron's next camera (jumbotron_camera_startcallback): each camera's PlayIGCCam calls it again as its
// exitscript after 5 s, without the pakname create_jumbotron gave the first call, and WoR's (and GH5's) version
// returns at once without it (GH Van Halen's own does not need it): after the first camera the screens kept its last
// frame, a still picture (Gustavo, Dallas; local_docs/102). The current zone's name is taken when it is missing.
void PatchJumbotronCallback(Text& t) {
  constexpr std::string_view kParams = "AddParams ( <jumbotron> )";
  t.Insert(Need(t.Find(kParams), kParams) + 1,
           "// Imported venues (src/imported_venues.cpp): the camera's exitscript call comes without pakname.\n"
           "if NOT GotParam struct{pakname}\n"
           "    GetPakManCurrentName struct{map=zones}\n"
           "endif");
}

// The venue's screen effects as in its own game (local_docs/95, "The LUTs"). WoR's Venue_ScreenFX gives every zone but
// Barbarian WoR's tone map (lut_default) and turns its godray on; GH5's and Band Hero's give each of their venues its
// own LUT (GH5's desaturated ones, Band Hero's one a venue) and never turn the godray on (only a zone's silhouette mood
// and its encore do). An imported venue gets its game's LUT (imported_venue_tone_maps, the definitions' tone_map; the
// texture is in WoR's z_in_game or the zone's pak) and the godray off.
constexpr std::string_view kScreenFx = R"qb(// Imported venues (src/imported_venues.cpp): World Tour's venues take only the bloom-flagged objects
// into the bloom (GHWoRSelectiveBloomHook reads this).
if StructureContains structure = $imported_venue_selective_bloom <pak>
    Change struct{imported_bloom_selective=1}
else
    Change struct{imported_bloom_selective=0}
endif
// Imported venues (src/imported_venues.cpp): the screen saturation of the venue's own game (GH Metallica's
// MetallicaFX) and the brightness the launcher gives its game's venues, through WoR's Brightness___Saturation (off in
// WoR); WoR's back after it.
if StructureContains structure = $imported_venue_colors <pak>
    imported_color = ( $imported_venue_colors . <pak> )
    if ScreenFX_FXInstanceExists viewport = <viewport> name = Brightness___Saturation
        ScreenFX_UpdateFXInstanceParams {
            viewport = <viewport>
            name = Brightness___Saturation
            scefName = Brightness___Saturation
            type = bright_sat
            on = 1
            contrast = 1.0
            hue = 1.0
            <imported_color>
        }
        Change struct{imported_color_applied=1}
    endif
elseif ( $imported_color_applied = 1 )
    if ScreenFX_FXInstanceExists viewport = <viewport> name = Brightness___Saturation
        ScreenFX_UpdateFXInstanceParams {
            viewport = <viewport>
            name = Brightness___Saturation
            scefName = Brightness___Saturation
            type = bright_sat
            on = 0
            brightness = 1.0
            saturation = 1.0
        }
    endif
    if ( <viewport> = bg_viewport )
        Change struct{imported_color_applied=0}
    endif
endif
// Imported venues (src/imported_venues.cpp): the tone map turned on again after a venue without one (WoR's own scripts
// never pass `on`, and the effect keeps what it was given last).
if NOT StructureContains structure = $imported_venue_no_tone_map <pak>
    if ( $imported_tone_map_off = 1 )
        if ScreenFX_FXInstanceExists viewport = <viewport> name = Tone_Map
            ScreenFX_UpdateFXInstanceParams {
                viewport = <viewport>
                name = Tone_Map
                scefName = Tone_Map
                type = tonemap
                on = 1
            }
        endif
        if ( <viewport> = bg_viewport )
            Change struct{imported_tone_map_off=0}
        endif
    endif
endif
// Imported venues (src/imported_venues.cpp): the tone map of the venue's own game (none for GH Metallica's: no LUT, as
// in its game), and no godray.
if StructureContains structure = $imported_venue_zones <pak>
    if StructureContains structure = $imported_venue_no_tone_map <pak>
        if ScreenFX_FXInstanceExists viewport = <viewport> name = Tone_Map
            ScreenFX_UpdateFXInstanceParams {
                viewport = <viewport>
                name = Tone_Map
                scefName = Tone_Map
                type = tonemap
                on = 0
            }
            Change struct{imported_tone_map_off=1}
        endif
    elseif StructureContains structure = $imported_venue_tone_maps <pak>
        imported_lut = ( $imported_venue_tone_maps . <pak> )
        if NOT ScreenFX_FXInstanceExists viewport = <viewport> name = Tone_Map
            ScreenFX_AddFXInstance {
                viewport = <viewport>
                name = Tone_Map
                scefName = Tone_Map
                type = tonemap
                texture = <imported_lut>
            }
        else
            ScreenFX_UpdateFXInstanceParams {
                viewport = <viewport>
                name = Tone_Map
                scefName = Tone_Map
                type = tonemap
                texture = <imported_lut>
            }
        endif
    else
        ApplyVenueToneMap_Default viewport = <viewport>
    endif
    if ScreenFX_FXInstanceExists struct{viewport=bg_viewport,name=godray}
        ScreenFX_UpdateFXInstanceParams struct{viewport=bg_viewport,name=godray,scefName=godray,type=godray,on=0,lightsource=object}
    endif
    return
endif)qb";

void PatchScreenFx(Text& t) {
  constexpr std::string_view kSwitch = "switch <pak>";
  t.Insert(Need(t.Find(kSwitch), kSwitch), kScreenFx);
}

// WoR runs Venue_ScreenFX only from the band lobby and the main menu (the tone map and the godray then stay into the
// song); GH5 and Band Hero also run it from enable_bg_viewport_properties, as a venue's gameplay viewport comes up. In
// an imported venue that is where its own tone map goes on (and WoR's godray off); after one, in a WoR venue, WoR's
// own are put back the same way (imported_screen_fx_applied), so WoR's venues are as before.
void PatchBgViewport(Text& t) {
  constexpr std::string_view kEnd = "endscript";
  t.Insert(Need(t.Find(kEnd), kEnd),
           "// Imported venues (src/imported_venues.cpp): the venue's own screen effects, as GH5 runs Venue_ScreenFX here.\n"
           "if ExistsPakManMap struct{map=zones}\n"
           "    GetPakManCurrent struct{map=zones}\n"
           "    if StructureContains structure = $imported_venue_zones <pak>\n"
           "        Venue_ScreenFX\n"
           "        Change struct{imported_screen_fx_applied=1}\n"
           "    elseif ( $imported_screen_fx_applied = 1 )\n"
           "        Change struct{imported_screen_fx_applied=0}\n"
           "        Venue_ScreenFX\n"
           "    endif\n"
           "endif");
}

// The encore's sound (local_docs/95, "The encores' sounds"). GH5's and Band Hero's Preload_Encore_Event_Stream
// preloads the zone's "<zone>_encore" stream (5.1) and Start_Preloaded_Encore_Event_Stream (our common encore steps,
// at 100 ms) plays it on the Encore_Events buss; WoR's preloads its rocker's transformation stream instead, so an
// imported encore was silent. For a zone of imported_venue_encore_streams: the pack's banks loaded the first time
// (LoadFSB, as guitar_startup_spawned loads the game's own), then GH5's preload, its wait bounded (a stream that never
// comes must not hold the transition).
constexpr std::string_view kPreloadEncore = R"qb(// Imported venues (src/imported_venues.cpp): the encore's sound of the venue's own game.
GetPakManCurrentName struct{map=zones}
FormatText checksumname = imported_zone "%s" s = <pakname>
if StructureContains structure = $imported_venue_encore_streams <imported_zone>
    if ( $imported_encore_banks_loaded = 0 )
        Change struct{imported_encore_banks_loaded=1}
        GetArraySize struct{$imported_encore_banks}
        if ( <array_size> > 0 )
            imported_bank = 0
            begin
                LoadFSB filename = ( $imported_encore_banks [ <imported_bank> ] ) numstreams = 1
                imported_bank = ( <imported_bank> + 1 )
            repeat <array_size>
        endif
    endif
    if NOT ( $encore_event_stream_id = none )
        StopSound unique_id = ( $encore_event_stream_id )
        Change struct{encore_event_stream_id=none}
    endif
    FormatText checksumname = encore_stream_name "%s_encore" s = <pakname> AddToStringLookup = true
    PreLoadStream <encore_stream_name>
    if GotParam struct{unique_id}
        Change encore_event_stream_id = <unique_id>
        imported_wait = 0
        begin
            if PreLoadStreamDone <unique_id>
                break
            endif
            if ( <imported_wait> > 600 )
                break
            endif
            imported_wait = ( <imported_wait> + 1 )
            wait struct{1,gameframe}
        repeat
    endif
    return
endif)qb";

void PatchPreloadEncore(Text& t) {
  constexpr std::string_view kCrowd = "SpawnScriptNow struct{audio_change_crowd_to_celeb_state,params={celeb_state=encore}}";
  t.Insert(Need(t.Find(kCrowd), kCrowd), kPreloadEncore);
}

// An imported venue's LUT can live in its zone's pak (Band Hero's all, GH5's that WoR lacks: luts.py), and a screen
// effect keeps the texture it was given: once the zone went, the next frame's tone map bound freed memory (a crash in
// SetTexture, stage 7, from the composite's sub_8263F658, entering a song in another venue after a Band Hero one;
// ghwor_863). Band Hero's Zones_PakMan_DeInit first puts the tone map back on the default LUT, which lives in
// z_in_game (LightShow_DisableToneMap); WoR's never needed to. Ours does it for an imported zone, on the gameplay
// viewport and the band lobby's four (where Venue_ScreenFX also runs), with WoR's own ApplyVenueToneMap_Default. A
// texture is found by its name and the zone's own copy came first: Band Hero's zones carry one of lut_default, which
// the converter renames (luts.py's rename_shared_luts), so the name finds z_in_game's.
constexpr std::string_view kPakManDeInit = R"qb(// Imported venues (src/imported_venues.cpp): its LUT may live in the zone's pak: WoR's back before the zone goes.
if StructureContains structure = $imported_venue_zones <pak_name>
    imported_reset_tone_map viewport = bg_viewport
    imported_reset_tone_map viewport = band_viewport_0
    imported_reset_tone_map viewport = band_viewport_1
    imported_reset_tone_map viewport = band_viewport_2
    imported_reset_tone_map viewport = band_viewport_3
endif)qb";

void PatchPakManDeInit(Text& t) {
  constexpr std::string_view kZoneName = "zone_name = <pak_name>";
  t.Insert(Need(t.Find(kZoneName), kZoneName), kPakManDeInit);
}

// --- Online play (loaded with or without anything imported: kOnlineScripts) ------------------------------------------
// The host's venue reaches the others as a checksum (net_songlist_continue_msg, net_set_randomized_playlist: the
// host's quickplay_choose_random_venue picks among LevelZoneArray, which has no imported venue). A venue this machine
// does not have (a player with other packs) would fail its load: it becomes the game's default venue.
constexpr std::string_view kNetVenue = R"qb(// Imported venues (src/imported_venues.cpp): a venue this machine lacks becomes the game's default.
if NOT StructureContains structure = $LevelZones <level_checksum>
    level_checksum = ( $Default_Venue )
endif)qb";

void PatchNetSongVenue(Text& t) {
  constexpr std::string_view kRequire = "RequireParams struct{[n:song_checksum,level_checksum],all}";
  t.Insert(Need(t.Find(kRequire), kRequire) + 1, kNetVenue);
}

void PatchNetPlaylistVenue(Text& t) {
  constexpr std::string_view kRequire = "RequireParams struct{[n:level_checksum,randomized_playlist,host_rush_scene],all}";
  t.Insert(Need(t.Find(kRequire), kRequire) + 1, kNetVenue);
}

// A remote player's rocker comes as an appearance (start_song_got_net_appearance, from the network's message: a part
// this machine lacks would be our GHWoRCasLookupMissHook's stand-in, a stock look). When the appearance names a CAS
// part this machine does not have (an imported character or instrument of a pack it lacks), the player comes as a
// random rocker of the game's: the script's own userandomplayer path.
void PatchNetAppearance(Text& t) {
  constexpr std::string_view kRandom = "if GotParam struct{userandomplayer}";
  t.Insert(Need(t.Find(kRandom), kRandom),
           "// Imported characters (src/imported_characters.cpp): a rocker with a part this machine lacks comes as a\n"
           "// random rocker of the game's.\n"
           "if NOT GotParam struct{userandomplayer}\n"
           "    if NOT imported_appearance_here appearance = <appearance>\n"
           "        userandomplayer = true\n"
           "    endif\n"
           "endif");
}

// --- CameraCuts_SetArrayPrefix (an imported venue's cameras) ---------------------------------------------------------
// Every camera request (the songs' camera notes through CameraCuts_NoteMapping, the transitions, the outro) comes here
// with an array's prefix and a type or a name; set_defaultcameracut_perf then takes <zone>_<prefix>, or WoR's
// default_<prefix> when the zone lacks it, and CameraCuts_StartCallback the array's cameras of that type or name, or
// its first camera when none has it. WoR's songs ask for arrays GH Metallica's and GH Van Halen's venues lack
// (cameras_G_across_stage, _S_across_stage, _Verts_Front, _Verts_Rear; no_flyby in every imported venue): WoR's
// generic cameras, placed for WoR's stage, landed in or behind the venue's props or outside it (Gustavo,
// local_docs/107). Our imported_camera_request (kVenueScripts) answers such a request with the venue's own nearest
// shot, after Cameras_NonStandardCloseups' choice.
void PatchCameraPrefix(Text& t) {
  constexpr std::string_view kAlt = "adjust_cameras_for_alt_closeups <...>";
  t.Insert(Need(t.Find(kAlt), kAlt) + 1,
           "// Imported venues (src/imported_venues.cpp): the venue's own cameras for what it lacks.\n"
           "imported_camera_request prefix = <prefix> type = <type> name = <name>");
}

// --- a song's prop in a band member's hand (local_docs/182; our scripts imported_song_prop_* in kBandScripts) ---------
// GH Van Halen's drill in Intruder / (Oh) Pretty Woman ([song_prop], src/imported_characters.cpp SetSongProps): whoever
// plays guitar there is built with it in the microphone slot (set_parts_with_mic gives every player a microphone, so
// create_band_member builds a guitarist as guitar_and_vocals and persistent_band_setup_new_character hides the
// microphone), tagged with it, and shows it while the song's clips put the drill in the right hand.
constexpr std::string_view kPropLook = "imported_song_prop_look player = <player> profile_struct = <profile_struct>";

// persistent_band_refresh_changed_character: the member compared with what is built for this song (its prop), so it
// is built again when a song with a prop comes or goes, and not again for nothing.
void PatchPropRefreshChanged(Text& t) {
  constexpr std::string_view kCompare = "if StructureContains struct{structure=profile_struct,appearance}";
  t.Insert(Need(t.Find(kCompare), kCompare),
           "// Imported characters (local_docs/182): the song's prop in the hand of the part that holds it.\n" +
               std::string(kPropLook));
}

// persistent_band_refresh_character: the model built with the song's prop, in both its paths.
void PatchPropRefresh(Text& t) {
  constexpr std::string_view kRequest = "if NOT cas_queue_add_request {";
  const size_t first = Need(t.Find(kRequest), kRequest);
  const size_t second = Need(t.Find(kRequest, first + 1), kRequest);
  t.Insert(second, std::string(kPropLook));
  t.Insert(first, "// Imported characters (local_docs/182): the song's prop in the hand of the part that holds it.\n" +
                      std::string(kPropLook));
}

// create_band_member: the member tagged with the prop it was built with.
void PatchPropTag(Text& t) {
  constexpr std::string_view kOrient = "<name> : obj_setorientation Quat = <Quat>";
  t.Insert(Need(t.Find(kOrient), kOrient) + 1,
           "// Imported characters (local_docs/182): the song's prop this member was built with.\n"
           "imported_song_prop_tag name = <name> profile_struct = <profile_struct>");
}

// handle_moment_anim_blending (a clip starts on a member; the C spawns it at each clip): the prop's watch.
void PatchPropClipStart(Text& t) {
  constexpr std::string_view kId = "Obj_GetID";
  t.Insert(Need(t.Find(kId), kId) + 1,
           "// Imported characters (local_docs/182): a song's prop shown while it is in the hand.\n"
           "imported_song_prop_start");
}

// band_member_start_anims (a song's setup), play_win_anims_foreach, play_lose_anims_foreach: the prop hidden.
void PatchPropSongStart(Text& t) {
  constexpr std::string_view kTeleport = "<name> : obj_teleport";
  t.Insert(Need(t.Find(kTeleport), kTeleport) + 1,
           "// Imported characters (local_docs/182): a song's prop hidden until the clips put it in the hand.\n"
           "imported_song_prop_hide name = <name>");
}
void PatchPropSongEnd(Text& t) {
  constexpr std::string_view kExists = "if CompositeObjectExists name = <checksum>";
  t.Insert(Need(t.Find(kExists), kExists) + 1,
           "// Imported characters (local_docs/182): a song's prop hidden at the song's end.\n"
           "imported_song_prop_hide name = <checksum>");
}

// --- the singer with a guitar (local_docs/108 section 14; our scripts in kSongScripts) ------------------------------
// GH Metallica's band capture has James sing and play the guitar. GH5 had such a singer for its career bands with
// vocalist_has_guitar (Johnny Cash, Kurt Cobain, Matt Bellamy, Santana; Band Hero's Taylor Swift): change_band_for_song
// gives the vocalist the part vocals_and_guitar, persistent_band_refresh_character a mic with it, create_band_member
// plays it as guitar. WoR keeps that code but no band of its own uses it, and one line of create_band_member broke it:
// GH5 handed the model builder the instrument played (guitar) and the mic, WoR hands it the part, and its
// instrument_part_sets has no vocals_and_guitar (only guitar_and_vocals, the guitarist with a mic of parts_with_mic).
// The patches below make that mode work again and give it, in Quickplay, to the vocalist of an imported song whose
// capture's singer plays a guitar ($imported_vocalist_guitar_songs, from the converter's songs.txt).

// create_band_member: vocals_and_guitar built as GH5 built it, a guitar with a mic (guitar_and_vocals), its strings
// made as a guitar's. A song whose singer plays a bass ($imported_vocalist_guitar_now 2: Lemmy in Ace of Spades,
// local_docs/118) gets a bass with a mic (bass_and_vocals) and a bass's strings, and the singer plays as a bass.
void PatchSingerGuitarBuild(Text& t) {
  constexpr std::string_view kPlayed = "instrument_played = guitar";
  constexpr std::string_view kCas = "cas_instrument = <instrument>";
  constexpr std::string_view kStrings = "if ( ( <instrument> = bass ) OR ( <instrument> = guitar ) )";
  t.Insert(Need(t.Find(kPlayed), kPlayed) + 1,
           "// Imported songs (local_docs/118): the singer of a song whose capture plays a bass.\n"
           "if ( $imported_vocalist_guitar_now = 2 )\n"
           "    instrument_played = bass\n"
           "endif");
  t.Insert(Need(t.Find(kCas), kCas) + 1,
           "// Imported songs (local_docs/108): GH5's singer with a guitar, a guitar (or a bass) with a mic as GH5 "
           "built it.\n"
           "if ( <cas_instrument> = vocals_and_guitar )\n"
           "    cas_instrument = <instrument_played>\n"
           "    with_mic = 1\n"
           "endif");
  t.Insert(Need(t.Find(kStrings), kStrings),
           "if ( <instrument> = vocals_and_guitar )\n"
           "    <name> : curve_createstrings instrument = <instrument_played>\n"
           "endif");
}

void PatchBandMember(Text& t);

void PatchCreateBandMember(Text& t) {
  PatchSingerGuitarBuild(t);
  if (g_with_imports) {
    PatchBandMember(t);
    PatchPropTag(t);
  }
}

// persistent_band_setup_new_character: the singer with a guitar keeps the mic (every other part but vocals hides it).
void PatchSingerNewCharacter(Text& t) {
  constexpr std::string_view kHide = "if ( <instrument> != vocals )";
  t.Insert(Need(t.Find(kHide), kHide),
           "// Imported songs (local_docs/108): the singer with a guitar keeps the mic.\n"
           "if ( <instrument> = vocals_and_guitar )\n"
           "    instrument = vocals\n"
           "endif");
}

// persistent_band_update_all_aliases: the singer with a guitar (stored as guitar) is the vocalist, as in GH5's career,
// where the part came from the band (persistent_band_get_celeb_part_from_character_id).
void PatchSingerAliases(Text& t) {
  constexpr std::string_view kPart = "part = ( $g_persistent_band_data [ <i> ] . instrument )";
  t.Insert(Need(t.Find(kPart), kPart) + 1,
           "// Imported songs (local_docs/108): the singer with a guitar is the vocalist.\n"
           "if imported_singer_with_guitar index = <i>\n"
           "    part = vocals_and_guitar\n"
           "endif");
}

// persistent_band_prepare_for_song: the song's choice made at its start; the singer with a guitar shows the mic.
void PatchSingerPrepare(Text& t) {
  constexpr std::string_view kSong = "Playlist_GetCurrentSong";
  constexpr std::string_view kPosition = "position_part = <part>";
  t.Insert(Need(t.Find(kSong), kSong) + 1,
           "// Imported songs (local_docs/108): does this song's singer play a guitar?\n"
           "imported_vocalist_guitar_prepare song = <current_song>");
  t.Insert(Need(t.Find(kPosition), kPosition) + 1,
           "if imported_singer_with_guitar index = <i>\n"
           "    position_part = vocals\n"
           "endif");
}

// persistent_band_prepare_for_song_exit: the choice ends with the preparation (the lobby builds the singer again).
void PatchSingerPrepareExit(Text& t) {
  t.Insert(1, "// Imported songs (local_docs/108): the song's singer with a guitar chosen until here.\n"
              "Change imported_vocalist_guitar_now = 0");
}

// persistent_band_refresh_changed_character: the singer compared with what create_band_member stores for one (guitar
// and a mic), so the band is not built again for nothing.
void PatchSingerRefreshChanged(Text& t) {
  constexpr std::string_view kData = "object_data = ( $g_persistent_band_data [ <index> ] )";
  t.Insert(Need(t.Find(kData), kData),
           "// Imported songs (local_docs/108): a singer with a guitar is stored as a guitar with a mic.\n"
           "imported_vocalist_guitar_part player = <player> part = <part> built");
  if (g_with_imports) PatchPropRefreshChanged(t);
}

// persistent_band_refresh_character: the vocalist's part vocals_and_guitar (and a mic) in both its paths: the
// player's own character, and the override persistent_band_get_correct_vocals_character gives a singer no one plays.
void PatchSingerRefresh(Text& t) {
  constexpr std::string_view kOwn = "if CharacterProfileGetStruct name = <character_id> savegame = <character_savegame>";
  constexpr std::string_view kOverride = "if ( <part> = vocals_and_guitar )";
  constexpr std::string_view kHook = "imported_vocalist_guitar_part player = <player> part = <part>";
  t.Insert(Need(t.Find(kOwn), kOwn),
           "// Imported songs (local_docs/108): the vocalist of a song whose singer plays a guitar.\n" +
               std::string(kHook));
  t.Insert(Need(t.Find(kOverride), kOverride), std::string(kHook));
  if (g_with_imports) PatchPropRefresh(t);
}

// CameraCuts_StartCallback: the camera a cut takes (camparams) locked to WoR's lock target for a member's mocap camera
// (local_docs/108 section 17). The imported venues' own camera arrays (GH5's, Band Hero's, GH Van Halen's, GH
// Metallica's) lock their member mocap cameras (guitarist_mocap01 ..., the camera notes 10/11, 15/16, 20/21, 25/26) to
// their games' guitarist_ / bassist_ / vocalist_ / drummer_mocap_lock_target_01/02, which WoR never makes (its own are
// musician1..4_mocap_lock_target_01/02, by part): a song's capture camera there (imported_camera_request keeps it)
// was a camera locked to nothing. imported_remap_mocap_lock (kVenueScripts) gives the member's WoR lock target.
void PatchCameraStart(Text& t) {
  constexpr std::string_view kRemap = "CameraCut_RemapBandMemberLookAts";
  t.Insert(Need(t.Find(kRemap), kRemap) + 1,
           "// Imported venues (local_docs/108 section 17): their games' mocap lock targets are WoR's.\n"
           "imported_remap_mocap_lock camparams = <camparams>");
}

// setup_character_anims: the singer with a guitar takes the song's `rhythm` loops (GH Metallica's band songs give James,
// who sings and plays, the member rhythm: L_SING_James_FourHorse_anims_set; local_docs/108 section 19). WoR looks the
// member up by the instrument, guitar for him (create_band_member plays vocals_and_guitar as guitar), so he took the
// guitarist's loops. Without a rhythm member (the song's struct or WoR's) he keeps the guitar's.
void PatchSingerAnimMember(Text& t) {
  constexpr std::string_view kLookup =
      "if get_anim_struct_member anim_struct = <anim_struct> loading_into_song = <loading_into_song> member = <instrument>";
  const size_t i = Need(t.Find(kLookup), kLookup);
  t[i] = "if get_anim_struct_member anim_struct = <anim_struct> loading_into_song = <loading_into_song> member = "
         "<imported_anim_member>";
  t.Insert(i,
           "// Imported songs (local_docs/108 section 19): the singer with a guitar's loops are the song's rhythm.\n"
           "imported_anim_member = <instrument>\n"
           "if GotParam struct{loading_into_song}\n"
           "    if ( ( <instrument> = guitar ) OR ( <instrument> = bass ) )\n"
           "        imported_singer_anim_member name = <name> anim_struct = <anim_struct> loading_into_song = "
           "<loading_into_song>\n"
           "    endif\n"
           "endif");
}

// determine_if_moments_should_play: a song whose props name a band of its own (get_band_configuration; WoR's disc
// gives GH Metallica's Ace of Spades band = Band_Lemmy) plays no clip and no moment camera outside the career. An
// imported song's clips are made for whatever band plays it (Lemmy's three in Ace of Spades, local_docs/118): the
// converter names such a song default_band in songs.txt ($imported_default_band_songs), and here it counts as the
// default band.
void PatchMomentsBand(Text& t) {
  constexpr std::string_view kBand = "get_band_configuration song = <current_song> skip_dlc_check";
  t.Insert(Need(t.Find(kBand), kBand) + 1,
           "// Imported songs (local_docs/118): their clips are made for any band.\n"
           "if StructureContains structure = $imported_default_band_songs <current_song>\n"
           "    band = default_band\n"
           "endif\n"
           "// A guest's song while its game's guests are on (local_docs/126 \"A\", 174 step 3).\n"
           "if ScriptExists struct{imported_band_song_on}\n"
           "    imported_band_song_on song = <current_song>\n"
           "    if ( ( <on> = 1 ) AND ( <guest> = 1 ) )\n"
           "        band = default_band\n"
           "    endif\n"
           "endif");
}

// --- the cymbals Lars hits in his clips (local_docs/114 "The cymbals Lars hits") -----------------------------------
// WoR swings its kit's cymbals and hi-hat from its drummer's own hits (hit_drumkit_piece, from the chart's drummer
// notes), which during a drummer's capture clip are not what the capture hits. The imported GH Metallica songs carry
// GH Metallica's own kit notes as scriptevents (imported_kit_note, kBandScripts); while a drummer plays a clip
// (handle_drummer_moment_anim_blending, spawned on the drummer by the clip's C function) the kit follows those and
// WoR's hits leave it (hold_drumkit_piece through imported_kit_wor_hit). The scriptevent must be in
// g_valid_script_events (src/imported_characters.cpp AddValidScriptEvent).
constexpr std::string_view kDrummerClipTag = "SetTags imported_drummer_clip = 0";

// handle_drummer_moment_anim_blending: the drummer's tag on while its clip's moment blend is on.
void PatchDrummerMomentBlend(Text& t) {
  constexpr std::string_view kOff =
      "anim_command struct{target=moment_blend,command=partialswitch_setstate,params={off,blendduration=0.1}}";
  t.Insert(Need(t.Find(kOff), kOff) + 1, std::string(kDrummerClipTag));
  t.Insert(1, "// Imported songs (local_docs/114): the kit follows GH Metallica's kit notes during a drummer's clip.\n"
              "SetTags imported_drummer_clip = 1");
}

// end_moment_anim: it kills handle_drummer_moment_anim_blending, whose own end then never comes.
void PatchEndMomentAnim(Text& t) {
  constexpr std::string_view kKill = "obj_killspawnedscript struct{name=handle_drummer_moment_anim_blending}";
  t.Insert(Need(t.Find(kKill), kKill) + 1, std::string(kDrummerClipTag));
  if (g_with_imports) {
    constexpr std::string_view kId = "Obj_GetID";
    t.Insert(Need(t.Find(kId), kId) + 1,
             "// Imported characters (local_docs/182): a song's prop hidden at its clip's end.\n"
             "imported_song_prop_end");
  }
}

// hold_drumkit_piece: WoR's hit on each drummer through imported_kit_wor_hit, which leaves it during a drummer's
// clip in a song with GH Metallica's kit notes (hit_drumkit_piece itself is one of the game's compiled scripts, type
// 29: no text to patch).
void PatchHoldDrumkitPiece(Text& t) {
  constexpr std::string_view kHit =
      "( <drummer_ids> [ <index> ] ) : hit_drumkit_piece strength = <strength> pieces_hit = <pieces_hit>";
  t[Need(t.Find(kHit), kHit)] =
      "( <drummer_ids> [ <index> ] ) : imported_kit_wor_hit strength = <strength> pieces_hit = <pieces_hit>";
}

// Default_Kit_anims: the fifth blend (db_drum_cymbal_4, src/imported_characters.cpp MoveDrumKitAboveClips) gets its
// still branch as the other four.
void PatchDefaultKitAnims(Text& t) {
  const size_t end = t.Find("endscript").value_or(t.size());
  t.Insert(end,
           "// Imported songs (local_docs/114): Lars's kit's cymbal 4.\n"
           "if ( $imported_kit_cymbal_4_blend = 1 )\n"
           "    <name> : anim_command target = db_drum_cymbal_4 command = degenerateblend_addbranch params = { "
           "blendduration = 0.0 tree = $gh_drum_cymbal_3_branch params = { strength = 0.0 anim = gh_drum_cymbal_3_1 } }\n"
           "endif");
}

// lightshow_add_mood_override_reason / lightshow_remove_mood_override_reason: GH Metallica's and GH Van Halen's zones
// have no starpower mood (their games never change the light show at Star Power). WoR's override set a mood the zone's
// mapping lacks and held the song's moods off until Star Power ended: the lights stood still, the stage often dark
// (local_docs/117). In such a zone Star Power leaves the light show to the song, as in those games; both scripts
// return, so add and remove stay paired. WoR's, GH5's and Band Hero's zones define starpower: unchanged.
void PatchMoodOverride(Text& t) {
  constexpr std::string_view kSwitch = "switch ( <reason> )";
  t.Insert(Need(t.Find(kSwitch), kSwitch),
           "// Imported venues (local_docs/117): no starpower mood in the zone, no Star Power override.\n"
           "if ( <reason> = starpower )\n"
           "    if GetPakManCurrentName struct{map=zones}\n"
           "        FormatText checksumname = imported_mapping \"%s_lightshow_mapping\" s = <pakname>\n"
           "        if GlobalExists name = <imported_mapping>\n"
           "            if NOT StructureContains structure = $ <imported_mapping> starpower\n"
           "                return\n"
           "            endif\n"
           "        endif\n"
           "    endif\n"
           "endif");
}

// guitar_support_init_players: at each song's start, the drummers' lanes again. UseFourLaneHighway (reset) takes the
// kit's, and four for a song of the player's own whose drums have four (imported_set_drum_lanes).
// The game asks it when a player joins or takes the drums, before the song is known.
void PatchInitPlayers(Text& t) {
  constexpr std::string_view kSong = "get_current_songs_struct";
  t.Insert(Need(t.Find(kSong), kSong),
           "// Custom Settings (local_docs/174): whether this song is played with nobody else (the game's cheats then\n"
           "// played with online play on: src/custom_settings.cpp).\n"
           "ghwor_cs_local_check\n"
           "ghwor_cs_speed_apply\n"
           "// The player's own songs (local_docs/138): whether this one's drums have four lanes.\n"
           "Playlist_GetCurrentSong\n"
           "four_lanes = 0\n"
           "if StructureContains structure = $clonehero_four_lane_songs <current_song>\n"
           "    four_lanes = 1\n"
           "endif\n"
           "imported_set_drum_lanes four_lanes = <four_lanes>");
}

bool g_online_menus = false;  // SetOnlineMenus
bool g_skip_intro = false;    // SetSkipIntro

// create_main_menu_elements: no song's lanes there (the studio's drums are the kit's).
void PatchMainMenu(Text& t) {
  constexpr std::string_view kInvite = "if NOT ( $invite_controller = -1 )";
  t.Insert(Need(t.Find(kInvite), kInvite), "// The player's own songs (local_docs/138): the kit's own lanes again.\n"
                                           "imported_set_drum_lanes struct{four_lanes=0}");
  // The Shop, with the menus' other online entries (below).
  if (g_online_menus) return;
  constexpr std::string_view kShop =
      "mainmenu_setup_option struct{choose_script=main_menu_select_music_store,menu_item=music_store}";
  const size_t shop = Need(t.Find(kShop), kShop);
  t.Erase(shop, shop + 1);
}

// --- The closed online services' menu entries (ghwor_online_menus, docs/PS5.md) -------------------------------------
// The game's servers and Xbox LIVE's store have none of this game any more: what only leads there leaves the menus.
// Every line `line` goes; there must be one.
void EraseAll(Text& t, std::string_view line) {
  Need(t.Find(line), line);
  while (const auto at = t.Find(line)) t.Erase(*at, *at + 1);
}

// My Stuff (ui_create_hall_of_records): not My Rock Record, the Star Leaderboard and the Achievements.
void PatchMyStuff(Text& t) {
  constexpr std::string_view kEnd = "main_menu_finalize";
  const auto ours = [&t](size_t at, const char* script, const char* text) {
    t.Insert(at, std::string("mainmenu_setup_option {\nchoose_script = ") + script +
                     "\nback_script = hall_of_records_back\nmenu_item_text = ( $" + text +
                     " )\nscreen_id = hor_menu_id\nhelper_text = ( $ghwor_t_none )\n}");
  };
  // Ours: Statistics from the save (where My Rock Record was) and Get Songs last.
  ours(Need(t.Find(kEnd), kEnd), "ghwor_open_get_songs", "ghwor_t_get_songs");
  constexpr std::string_view kRecord =
      "if CheckForSignIn controller_index = ( $primary_controller ) dont_set_primary network_platform_only";
  constexpr std::string_view kAwards = "choose_script = main_menu_select_award_case";
  const size_t record = Need(t.Find(kRecord), kRecord);
  if (!g_online_menus) {
    const size_t awards = Need(t.Find(kAwards, record), kAwards);
    const size_t close = Need(t.Find("}", awards), "}");
    constexpr std::string_view kSongs = "choose_script = ghwor_open_get_songs";
    t.Erase(close + 1, Need(t.Find(kSongs, close), kSongs) - 1);
    t.Erase(record, awards - 1);
  }
  ours(record, "ghwor_open_statistics", "ghwor_t_statistics");
}

// GHMix (create_jam_menu): not GHTracks, the songs other players shared.
void PatchStudioMenu(Text& t) {
  if (g_online_menus) return;
  EraseAll(t, R"qb(add_generic_musicstudio_menu_text_item struct{icon=icon_jam_ghtunes,text=$menu_jam_ghtunes_string,pad_choose_script=jam_picked_ghtunes,additional_focus_script=musicstudio_set_ambience,additional_focus_params={ambience=ghtunes_focus_ambience,update_extra_info},additional_choose_script=musicstudio_set_ambience,additional_choose_params={ambience=ghtunes_choose_ambience}})qb");
}

// One of our own studio songs (create_jam_song_select_popup): not Publish Song.
void PatchStudioSongPopup(Text& t) {
  if (g_online_menus) return;
  constexpr std::string_view kPublish = "func = jam_popup_publish_song";
  const size_t publish = Need(t.Find(kPublish), kPublish);
  const size_t close = Need(t.Find("}", publish), "}");
  t.Erase(publish - 1, close + 1);
}

// The band lobby's buttons (band_lobby_update_button_helpers, band_lobby_update_submenu_pad_handlers): not the friends
// list and the search for players online. The players here, their join and Play stay.
void PatchLobbyHelpers(Text& t) {
  if (g_online_menus) return;
  EraseAll(t, "add_user_control_helper controller = <controller> text = ( $band_lobby_strings . button_friends ) "
              "button = yellow z = 100000");
  EraseAll(t, "add_user_control_helper controller = <controller> text = ( $band_lobby_strings . button_search ) "
              "button = orange z = 100000");
}

void PatchLobbyHandlers(Text& t) {
  if (g_online_menus) return;
  EraseAll(t, R"qb(AddArrayElement array = <array> element = { pad_option2 band_lobby_submenu_pad_handler_wrapper params = { choose_script = band_lobby_friendslist submenu_index = <submenu_index> params = <standard_params> } })qb");
  EraseAll(t, R"qb(AddArrayElement array = <array> element = { pad_L1 band_lobby_submenu_pad_handler_wrapper params = { choose_script = band_lobby_net_continue submenu_index = <submenu_index> params = <standard_params> choose = 1 } })qb");
}

// --- The song list's lists (src/song_lists.cpp, local_docs/150) ----------------------------------------------------
// The sticky bar shows a list's row as "<source> / <list>" (its imported_list), without the sort's name after it (the
// bar has no room for both).
void PatchStickyHeader(Text& t) {
  constexpr std::string_view kFormat = "FormatText textname = header_text";
  t.Insert(Need(t.Find(kFormat, 0, true), kFormat) + 1,
           "if StructureContains struct{structure=header_struct,imported_list}\n"
           "header_text = ( <header_struct> . imported_list )\n"
           "endif");
}

// The jump menu sorted by source: our ghwor_song_lists_menu gives the items (level 1 without the lists' rows, a source
// with lists opening them; level 2 / 3 a source's lists), and an item may name its own choose script.
void PatchJumpMenu(Text& t) {
  constexpr std::string_view kJump = "elseif ( <type> = #584CF9E9 )";
  const size_t jump = Need(t.Find(kJump), kJump);
  constexpr std::string_view kArray = "<header_array> = ( ( $g_songlist_headers ) . <header_type> )";
  const size_t array = Need(t.Find(kArray, jump), kArray);
  t.Insert(array + 1,
           "if ( <header_type> = source )\n"
           "ghwor_song_lists_menu header_array = <header_array>\n"
           "header_array = <ghwor_array>\n"
           "endif");
  constexpr std::string_view kQuit = "dont_force_quit = 1";
  const size_t quit = Need(t.Find(kQuit, array), kQuit);
  constexpr std::string_view kClose = "}";
  const size_t close = Need(t.Find(kClose, quit), kClose);
  t.Insert(close + 1,
           "if StructureContains structure = <curr_header_struct> ghwor_choose\n"
           "params = { <params> pad_choose_script = ( <curr_header_struct> . ghwor_choose ) "
           "pad_choose_params = ( <curr_header_struct> . ghwor_params ) }\n"
           "endif");
}

// --- The song list's search (src/song_search.cpp, local_docs/150) --------------------------------------------------
// Blue: its helper and its handler, in Quickplay+ (our ghwor_song_search_helper), added with the list's own.
void PatchSongListHelpers(Text& t) {
  const size_t end = t.Find("endscript").value_or(t.size());
  t.Insert(end, "ghwor_song_search_helper mode = <mode>");
}

// The search panel (type ghwor_search) gets the options panel's back handler.
void PatchOptionsSetup(Text& t) {
  constexpr std::string_view kTypes =
      "if ( ( <type> = main ) OR ( <type> = sort ) OR ( <type> = #584CF9E9 ) OR ( <type> = music_store ) )";
  const size_t i = Need(t.Find(kTypes), kTypes);
  t[i] = "if ( ( <type> = main ) OR ( <type> = sort ) OR ( <type> = #584CF9E9 ) OR ( <type> = music_store ) OR "
         "( <type> = ghwor_search ) )";
}

// The search panel's items: ours.
void PatchSearchPanel(Text& t) {
  constexpr std::string_view kFirst =
      "if ( ( <type> = main ) OR ( <type> = playlist ) OR ( <type> = display ) OR ( <type> = music_store ) )";
  t.Insert(Need(t.Find(kFirst), kFirst), "if ( <type> = ghwor_search )\nghwor_song_search_panel\nreturn\nendif");
}

// A new song list (its first opening, and after each song): no search (our ghwor_song_search_reset; the component
// exists by then).
void PatchSongListCreate(Text& t) {
  constexpr std::string_view kMoreInfo = "Change g_songlist_show_more_info = <show_more_info>";
  t.Insert(Need(t.Find(kMoreInfo), kMoreInfo),
           "ghwor_song_search_reset\nSpawnScriptNow ghwor_song_queue_watch\nif ( $ghwor_phone_on = 1 )\nSpawnScriptNow ghwor_phone_watch\nendif");
}

// The phone's live queue: our ghwor_phone_song_started and ghwor_phone_queue_sync.
void PatchPhoneStarted(Text& t) { t.Insert(1, "ghwor_phone_song_started"); }
void PatchPhoneNext(Text& t) {
  t.Insert(Need(t.Find("Playlist_SwitchToNextSong"), "Playlist_SwitchToNextSong") + 1, "ghwor_phone_song_started");
}
void PatchPhoneQueue(Text& t) { t.Insert(1, "ghwor_phone_queue_sync"); }

void PatchStageShuffle(Text& t) {
  constexpr std::string_view kAfter = "songlist_deinit_music_store";
  t.Insert(Need(t.Find(kAfter), kAfter) + 1, "ghwor_stage_shuffle");
}

// The stage picked at the start stays for the whole session. On the PS5 the same one came at start after start, so a
// number of draws that the host picks (src/phone_page.cpp) is thrown away first.
void PatchRandomVenue(Text& t) {
  constexpr std::string_view kDraw = "Randomize";
  t.Insert(Need(t.Find(kDraw), kDraw) + 1, R"qb(<ghwor_draws> = ( $ghwor_random_draws )
begin
    GetRandomValue a = 0 b = 1000 integer name = ghwor_draw
repeat <ghwor_draws>)qb");
}

// --- Custom Settings (src/custom_settings.cpp, local_docs/174; our scripts ghwor_cs_* in kCustomSettingsScripts) ----
// The panel's pages of our types are ours (ghwor_cs_panel), and the song's options are our list (ghwor_cs_main_array:
// the game's with our item after "Play Song" and without "Download Similar Songs").
void PatchCustomSettingsPanel(Text& t) {
  constexpr std::string_view kFirst =
      "if ( ( <type> = main ) OR ( <type> = playlist ) OR ( <type> = display ) OR ( <type> = music_store ) )";
  t.Insert(Need(t.Find(kFirst), kFirst),
           "if ( ( <type> = ghwor_custom ) OR ( <type> = ghwor_custom_modifiers ) OR ( <type> = ghwor_custom_speed ) OR "
           "( <type> = ghwor_custom_characters ) )\n"
           "ghwor_cs_panel type = <type>\nreturn\nendif");
  constexpr std::string_view kExtend = "ExtendCrc <type> \"_songlist_options\" out = options_array";
  t.Insert(Need(t.Find(kExtend), kExtend) + 1,
           "if ( ( <type> = main ) AND ( $ghwor_cs_on = 1 ) )\n"
           "ghwor_cs_main_array\n"
           "options_array = ghwor_cs_main_options\n"
           "endif");
}

// IsBandCheating: a song at another speed than 100 % is not saved (Gustavo: its scores go to a scoreboard of our own,
// local_docs/168 7.1), as with the game's cheats.
void PatchBandCheating(Text& t) {
  t.Insert(1, "if NOT ( $current_speedfactor = 1.0 )\n    return struct{true}\nendif");
}

// A song's end turns off every cheat its players have not unlocked with the game's codes (invalidate_globaltags,
// from kill_gem_scroller): with Custom Settings on they are chosen in the song list, unlocked or not, and stay.
void PatchCustomSettingsLocked(Text& t) {
  constexpr std::string_view kOff = "cheat_turnoffalllocked";
  const size_t i = Need(t.Find(kOff), kOff);
  t[i] = "if NOT ( $ghwor_cs_on = 1 )\ncheat_turnoffalllocked\nendif";
}

// The song's options' flags are read by position for the first items (Play Song, Star Challenges, Add, Remove): ours
// is the second, always allowed there (its own option_boolean_script hides it online with others).
void PatchCustomSettingsFlags(Text& t) {
  constexpr std::string_view kFlags = "<song_options_bool_array> = [ 1 1 ]";
  t.Insert(Need(t.Find(kFlags), kFlags) + 1,
           "if ( $ghwor_cs_on = 1 )\n<song_options_bool_array> = [ 1 1 1 ]\nendif");
}

void PatchOptionsMenu(Text& t) {
  PatchSearchPanel(t);
  PatchCustomSettingsPanel(t);
  PatchJumpMenu(t);
}

// Scrolling past a header moves the list's index over one header (isitemanheader, then the master vector's index on
// by one), while the menu's focus passes every row that cannot be focused: past a source's row and its first list's row
// (two headers together) the index stayed on the list's row, and choosing the song chose that header ("this song
// requires the free update", issongselectable failing). Every header together is passed now (4 at most).
void PassHeaders(Text& t, std::string_view step) {
  const std::string line = "songlist_component : membfunc_songlist_uistack_" + std::string(step);
  const size_t i = Need(t.Find(line), line);
  constexpr std::string_view kIf = "if songlist_component : membfunc_songlist_uistack_isitemanheader";
  if (i == 0 || !t.Is(i - 1, kIf) || !t.Is(i + 1, "endif")) throw Missing{std::string(kIf)};
  t[i - 1] = "begin";
  t[i] = std::string(kIf) + "\n" + line + "\nelse\nbreak\nendif";
  t[i + 1] = "repeat 4";
}
void PatchScrollDown(Text& t) { PassHeaders(t, "incrementmastervectorindex"); }
void PatchScrollUp(Text& t) { PassHeaders(t, "decrementmastervectorindex"); }

// The panel closed: the jump menu opens at its first level next time.
void PatchOptionsDestroy(Text& t) {
  constexpr std::string_view kDestroy = "DestroyScreenElement struct{id=songlist_options}";
  t.Insert(Need(t.Find(kDestroy), kDestroy) + 1,
           "Change ghwor_jump_source = -1\nChange ghwor_jump_page = -1\nChange ghwor_jump_from = -1\n"
           "Change ghwor_jump_to = -1\nChange ghwor_jump_depth = 0\nChange ghwor_jump_stack = [ ]");
}

// --- backup_vocals_create_highway: the lyrics on screen (src/lyrics.cpp) ----------------------------------------------
// Their size chosen: the display scaled and placed again, before anything is put in it.
//
// start_gem_scroller makes the display before the band's intro, and it shows the first phrase at once: the phrase sat
// on screen through the intro (Gustavo, 2026-12-21). Made before the music starts, it is made hidden;
// begin_song_after_intro brings it in when the music starts (PatchMusicStart).
void PatchLyricsSize(Text& t) {
  const std::string line = ghwor::lyrics::SizeLine();
  constexpr std::string_view kAlias =
      "<backup_vocals_highway_id> : Desc_ResolveAlias name = alias_note_scale param = lyrics_container";
  const size_t at = Need(t.Find(kAlias), kAlias);
  t.Insert(at, "// Hidden until the music starts (local_docs/191).\n"
               "if ( $ghwor_music_started = 0 )\n"
               "    <backup_vocals_highway_id> : SE_SetProps alpha = 0\n"
               "endif");
  // Its id kept for the in-game menu (ghwor_menu_pause_watch's action 2: the size changed in a song).
  t.Insert(at, "Change ghwor_lyrics_highway_id = <backup_vocals_highway_id>");
  if (!line.empty()) t.Insert(at, line);
}

// begin_song_after_intro: the music has started (SongAudioPlay); the lyrics' display fades in over a second.
void PatchMusicStart(Text& t) {
  constexpr std::string_view kPlay = "SongAudioPlay";
  t.Insert(Need(t.Find(kPlay), kPlay) + 1,
           "// The music has started: the lyrics' display, hidden until now, fades in (local_docs/191).\n"
           "Change ghwor_music_started = 1\n"
           "<lyrics_id> = ( $ghwor_lyrics_highway_id )\n"
           "if ScreenElementExists id = <lyrics_id>\n"
           "    <lyrics_id> : SE_SetProps alpha = 1 time = 1.0\n"
           "endif");
}

// setup_highway: the player's own notes' colours (src/player_gem_colors.cpp) before anything is made with them, and the
// hit window's band (src/hit_window_band.cpp), made with the highway's picture, when it is on.
void PatchSetupHighway(Text& t) {
  if (ghwor::player_gem_colors::Ready()) t.Insert(1, "ghwor_gem_copies player = <player>");
  if (!ghwor::hit_window_band::Enabled()) return;
  constexpr std::string_view kSpeed = "Set2DHighwaySpeed speed = <highway_speed> id = <highway_name> player = <player>";
  t.Insert(Need(t.Find(kSpeed), kSpeed) + 1,
           "if ( <jam_room_highway> = 0 )\n"
           "ghwor_hit_window_make player = <player> parent = <container_id>\n"
           "endif");
}

// The in-game menu (src/ingame_menu.cpp, local_docs/155): the pause starts our watcher, which hides the pause's
// elements while the panel is open.
void PatchPauseMenu(Text& t) { t.Insert(1, "SpawnScriptNow ghwor_menu_pause_watch"); }

// --- scene_swap_do (scripts/guitar/scene_swapping.qb): a scene name WoR does not know (local_docs/159) ---------------
// The script knows z_Modular's scenes only (main, hypersphere, none, dream, temple, cube); for another name it asserts
// (nothing in the retail build) and goes on to SetViewportProperties with no viewport_mask, which leaves the band
// without its lights for the rest of the song (black figures before a lit stage). Community songs call it with names
// of their own (El Noa Noa: seven, "ScreenShot" among them): such a name now changes nothing.
void PatchSceneSwap(Text& t) {
  constexpr std::string_view kAssert = "ScriptAssert \"scene_swap received unknown name %n\" n = <name>";
  for (size_t i = 0; i < t.size(); ++i) {
    if (t.Is(i, "ScriptAssert", true) && t[i].find("unknown name") != std::string::npos) {
      const std::string indent = t[i].substr(0, t[i].find_first_not_of(" \t"));
      t.Insert(i + 1, indent + "return");
      return;
    }
  }
  throw Missing{std::string(kAssert)};
}


// --- The guitar's open notes, as the bass's (docs/technical/clone-hero-notes.md) -----------------------------------------------
// The game's own guitar charts have no open note: its flames while one is held are the bass's only, and its wave on a
// hit takes the drum kick's orange.
void PatchOpenWhammy(Text& t) {
  constexpr std::string_view kBass = "if ( <part> = bass AND <pattern> = <open_note_pattern> )";
  t[Need(t.Find(kBass), kBass)] = "if ( <part> != drum AND <pattern> = <open_note_pattern> )";
}
void PatchOpenSustain(Text& t) {
  constexpr std::string_view kBass = "if ( <part> != bass )";
  t[Need(t.Find(kBass), kBass)] = "if ( <part> = drum )";
}
void PatchOpenHit(Text& t) {
  constexpr std::string_view kHit = "guitarevent_kick_drum_hit_note player = <player>";
  t[Need(t.Find(kHit), kHit)] = "guitarevent_kick_drum_hit_note player = <player> open_note = 1";
}
void PatchKickHit(Text& t) {
  constexpr std::string_view kColors = "if ( <part> = bass )";
  t.Insert(Need(t.Find(kColors), kColors), "if GotParam struct{open_note}\n<part> = bass\nendif");
}

// --- play_special_facial_anim (a song's face animations) --------------------------------------------------------------
// The game goes from the face a member has to a song's animation, and back, from one frame to the next. The player's own
// songs have many short ones, for those who only answer the singer: a blend in and out.
void PatchSpecialFace(Text& t) {
  constexpr std::string_view kPlay = "hero_play_facial_anim anim = <anim>";
  t[Need(t.Find(kPlay), kPlay)] = "hero_play_facial_anim anim = <anim> blendduration = 0.15";
  constexpr std::string_view kLoop = "obj_spawnscriptnow struct{facial_anim_loop}";
  t[Need(t.Find(kLoop), kLoop)] = "obj_spawnscriptnow facial_anim_loop params = { blend_duration = 0.25 }";
}

// --- The calibration's range (docs/technical/calibration-range.md, local_docs/179 step 1) ----------------------------
// The game keeps the audio calibration in 0..200 ms and the video one in -200..0 (stored negative, shown positive), in
// its scripts only: the arrows' two scripts and the automatic calibration's average (and a developers' override,
// override_audio_lag / _video_lag, clamped to 200 in setup_user_option_tags: never set, left alone). The save holds the
// value as it is and get_lag_values applies it without a bound. Both now -1000..+1000; held orange (a
// controller's LB) + strum up / down moves 10 ms a step (ghwor_calibration_step). The value is clamped to the range,
// and a step that changes nothing still returns as the game's did.

// Replaces `count` lines from the line that Is `first` (each checked) with `text`.
void ReplaceLines(Text& t, std::initializer_list<std::string_view> lines, std::string_view text) {
  const std::string_view first = *lines.begin();
  const size_t i = Need(t.Find(first), first);
  size_t k = 0;
  for (std::string_view line : lines) {
    if (!t.Is(i + k, line)) throw Missing{std::string(line)};
    ++k;
  }
  t[i] = std::string(text);
  for (size_t j = 1; j < k; ++j) t[i + j] = "";
}

// The menu's arrows (the values on the calibration screen before they are saved).
void PatchCalibrationMenu(Text& t) {
  constexpr std::string_view kStart = "should_return = 0";
  t.Insert(Need(t.Find(kStart), kStart),
           "ghwor_calibration_step device_num = <device_num> change_val = <change_val>");
  ReplaceLines(t, {"if ( <video_offset> > 0 )", "should_return = 1", "endif", "if ( <video_offset> < -200 )",
                   "should_return = 1", "endif"},
               "if ( <video_offset> > 1000 )\nvideo_offset = 1000\nendif\n"
               "if ( <video_offset> < -1000 )\nvideo_offset = -1000\nendif\n"
               "if ( <video_offset> = <temp_video_offset> )\nshould_return = 1\nendif");
  ReplaceLines(t, {"if ( <audio_offset> < 0 )", "should_return = 1", "endif", "if ( <audio_offset> > 200 )",
                   "should_return = 1", "endif"},
               "if ( <audio_offset> < -1000 )\naudio_offset = -1000\nendif\n"
               "if ( <audio_offset> > 1000 )\naudio_offset = 1000\nendif\n"
               "if ( <audio_offset> = <temp_audio_offset> )\nshould_return = 1\nendif");
}

// The arrows while the highway plays (adjusting the video lag against the notes, the audio lag against the beeps).
void PatchCalibrationHighway(Text& t) {
  constexpr std::string_view kVideo = "if ( $calibrate_highway_gameplay_state = video )";
  t.Insert(Need(t.Find(kVideo), kVideo),
           "ghwor_calibration_step device_num = <device_num> change_val = <change_val>");
  ReplaceLines(t, {"if ( <video_offset> < -200 OR <video_offset> > 0 )"},
               "if ( <video_offset> < -1000 )\nvideo_offset = -1000\nendif\n"
               "if ( <video_offset> > 1000 )\nvideo_offset = 1000\nendif\n"
               "if ( <video_offset> = $calibrate_highway_video_offset )");
  ReplaceLines(t, {"if ( <audio_offset> < 0 OR <audio_offset> > 200 )"},
               "if ( <audio_offset> < -1000 )\naudio_offset = -1000\nendif\n"
               "if ( <audio_offset> > 1000 )\naudio_offset = 1000\nendif\n"
               "if ( <audio_offset> = $current_calibrate_audio_lag )");
}

// The automatic calibration (the notes strummed): the average was taken as 0 below the threshold (every negative
// one too) and at most 200. Now 0 only within the threshold either way, and -1000..1000.
void PatchCalibrationAverage(Text& t) {
  ReplaceLines(t, {"if ( <avg> < $calibrate_lag_min_threshold )", "avg = 0", "endif", "if ( <avg> > 200 )",
                   "avg = 200", "endif"},
               "if ( <avg> < $calibrate_lag_min_threshold )\n"
               "if ( <avg> > ( 0 - $calibrate_lag_min_threshold ) )\navg = 0\nendif\nendif\n"
               "if ( <avg> > 1000 )\navg = 1000\nendif\n"
               "if ( <avg> < -1000 )\navg = -1000\nendif");
}

// Its list (calibrate_create_menu): back leaves it as its Cancel does, saving nothing. The game gives it no way out but
// its last two entries, and a controller's D-pad does not move the list while the highway runs (seen on the PS5).
void PatchCalibrationList(Text& t) {
  constexpr std::string_view kMake =
      "make_generic_barrel_menu struct{parent=calibrate_menu_cont,scale=0.65000004,pad_back_script=nullscript}";
  t[Need(t.Find(kMake), kMake)] =
      "make_generic_barrel_menu struct{parent=calibrate_menu_cont,scale=0.65000004,"
      "pad_back_script=ui_options_calibrate_cancel}";
}

// The button helpers: an orange pill ("Hold: 10 ms steps", ghwor_calibration_step_text, src/custom_settings.cpp) where
// the arrows change a value: the menu's value focused (add_back_pill), the audio lag against the beeps, the video lag
// against the notes (editing).
void PatchCalibrationHelpers(Text& t) {
  constexpr std::string_view kPill =
      "add_user_control_helper override_parent = <parent> text = ( $ghwor_calibration_step_text ) button = orange";
  constexpr std::string_view kBack = "add_user_control_helper override_parent = <parent> text = qs'AF4D5DD2' button = red";
  const size_t back = Need(t.Find(kBack), kBack);
  t.Insert(back + 1, kPill);
  constexpr std::string_view kStrum =
      "add_user_control_helper override_parent = <parent> text = qs'8E935177' button = strumbar";
  for (const std::string_view state : {"elseif ( $calibrate_highway_state = audio )",
                                       "elseif ( $calibrate_highway_state = editing )"}) {
    const size_t at = Need(t.Find(state), state);
    if (!t.Is(at + 1, kStrum)) throw Missing{std::string(kStrum)};
    t.Insert(at + 2, kPill);
  }
}

// --- The main menu's quit pill (local_docs/179) ----------------------------------------------------------------------
// B quits from the main menu (the SDK's quit prompt, src/quit_prompt.cpp) and nothing said so: a red pill "Quit Game"
// (ghwor_quit_text, five languages, src/custom_settings.cpp) after the main menu's yellow Party Play pill, in the five
// scripts that put the main menu's pills up: ui_create_mainmenu_spawned (the menu made), main_menu_add_control_helpers,
// and the friends' feed's news_feed_fix_main_menu_button_helpers, news_feed_signin_change_cleanup and
// ff_cleanup_expanded_view. Not with ui.quit_prompt = false (ghwor_quit_pill 0).
void PatchQuitPill(Text& t) {
  constexpr std::string_view kYellow =
      "add_user_control_helper struct{text=qs'8A778398',button=yellow,z=100,all_buttons}";
  size_t from = 0;
  int found = 0;
  while (const auto at = t.Find(kYellow, from)) {
    t.Insert(*at + 1,
             "if ( $ghwor_quit_pill = 1 )\n"
             "add_user_control_helper text = ( $ghwor_quit_text ) button = red z = 100 all_buttons\n"
             "endif");
    from = *at + 2;
    ++found;
  }
  if (!found) throw Missing{std::string(kYellow)};
}

// The players who joined on the main menu (src/player_slots.cpp): into the band lobby after the one who opened it,
// into Party Play after the one it joins itself; and who was in the lobby, before it forgets them.
void PatchLobbyInit(Text& t) {
  constexpr std::string_view kJoined = "NetSessionFunc struct{obj=live_settings,func=get_settings}";
  t.Insert(Need(t.Find(kJoined), kJoined) + 1, "ghwor_slots_join_lobby device_num = <device_num>");
}
void PatchLobbyDeinit(Text& t) { t.Insert(1, "ghwor_slots_from_lobby"); }
void PatchFreeplayJoin(Text& t) {
  constexpr std::string_view kJoins =
      "LaunchEvent type = pad_btn_top target = freeplay_join_event_handler data = { device_num = "
      "<freeplay_auto_join_device> auto_join = true }";
  t.Insert(Need(t.Find(kJoins), kJoins) + 1,
           "SpawnScriptNow ghwor_slots_join_freeplay params = { first = <freeplay_auto_join_device> }");
}

// The main menu's own way to Party Play when nobody moves in it: its time starts again if the players' bar was used
// meanwhile ($ghwor_slots_busy, 0 with the setting off). In the timer itself, not in a script of ours it would call: the
// game stops it by its name as an item is chosen.
void PatchFreeplayTimer(Text& t) {
  constexpr std::string_view kWait = "wait ( $g_mainmenu_freeplay_timer ) seconds";
  t.Insert(Need(t.Find(kWait), kWait) + 1,
           "begin\nif ( $ghwor_slots_busy = 0 )\nbreak\nendif\nChange ghwor_slots_busy = 0\n" + std::string(kWait) +
               "\nrepeat");
}

// The game's Options in our order (docs/PS5.md): Settings (the launcher's, src/settings_menu.cpp), Sound, Controls, Saves,
// Cheats. Each opens a screen of the game's; Controls is its Game Settings (the lefty screens go back to that state).
void PatchOptions(Text& t) {
  // Not Share: Facebook, Twitter and the closed community site's passcode.
  if (!g_online_menus) {
    EraseAll(t, "mainmenu_setup_option struct{choose_script=ui_options_game_setup,back_script=ui_options_pad_back_script,"
                "menu_item_text=qs'9C20D63A',screen_id=options_menu_id,helper_text=qs'03AC90F0'}");
  }
  constexpr std::string_view kGame =
      "mainmenu_setup_option struct{choose_script=ui_options_gameplay_settings,back_script=ui_options_pad_back_script,"
      "menu_item_text=qs'AF9F86E6',screen_id=options_menu_id,helper_text=qs'03AC90F0'}";
  constexpr std::string_view kLag =
      "mainmenu_setup_option struct{choose_script=ui_options_choose_calibrate_lag,back_script=ui_options_pad_back_script,"
      "menu_item_text=qs'550B8C8E',screen_id=options_menu_id,helper_text=qs'FB6DA5BC'}";
  EraseAll(t, kLag);
  const size_t game = Need(t.Find(kGame), kGame);
  t.Erase(game, game + 1);
  t.Insert(game,
           "if ( $ghwor_settings_on = 1 )\n"
           "mainmenu_setup_option {\n"
           "choose_script = ghwor_open_settings\n"
           "back_script = ui_options_pad_back_script\n"
           "menu_item_text = ( $ghwor_t_settings )\n"
           "screen_id = options_menu_id\n"
           "helper_text = ( $ghwor_settings_help )\n"
           "}\n"
           "endif\n"
           "mainmenu_setup_option {\n"
           "choose_state = UIstate_options_audio\n"
           "choose_params = { from_pause_menu = 0 }\n"
           "back_script = ui_options_pad_back_script\n"
           "menu_item_text = ( $ghwor_t_sound )\n"
           "screen_id = options_menu_id\n"
           "helper_text = qs'DBC6E6A9'\n"
           "}\n"
           "mainmenu_setup_option {\n"
           "choose_script = ui_options_gameplay_settings\n"
           "back_script = ui_options_pad_back_script\n"
           "menu_item_text = ( $ghwor_t_controls )\n"
           "screen_id = options_menu_id\n"
           "helper_text = ( $ghwor_t_controls_help )\n"
           "}");
  // Saves: the game's Load/Save Game, shown (or greyed) as it does.
  constexpr std::string_view kSaves =
      "mainmenu_setup_option struct{choose_state=UIstate_options_data,back_script=ui_options_pad_back_script,"
      "menu_item_text=qs'C20B11FB',screen_id=options_menu_id,helper_text=qs'EDF319FA'}";
  const size_t saves = Need(t.Find(kSaves), kSaves);
  t.Erase(saves, saves + 1);
  t.Insert(saves,
           "mainmenu_setup_option {\n"
           "choose_state = UIstate_options_data\n"
           "back_script = ui_options_pad_back_script\n"
           "menu_item_text = ( $ghwor_t_saves )\n"
           "screen_id = options_menu_id\n"
           "helper_text = ( $ghwor_t_backups_help )\n"
           "}");
  constexpr std::string_view kEnd = "endif";
  const size_t end = Need(t.Find(kEnd, saves), kEnd);
  t.Insert(end + 1,
           "mainmenu_setup_option {\n"
           "choose_state = UIstate_options_cheats_new\n"
           "back_script = ui_options_pad_back_script\n"
           "menu_item_text = ( $ghwor_t_cheats )\n"
           "screen_id = options_menu_id\n"
           "helper_text = ( $ghwor_t_cheats_help )\n"
           "}");
  // Not Update Library (with its greyed twin for a signed out profile): the songs the phone page adds are in the list at
  // once, and its scan of every package ran the PS5 short of memory for threads (27 December 2026, 93 warnings).
  constexpr std::string_view kLibrary =
      "mainmenu_setup_option struct{choose_script=ui_options_setlist_warning,back_script=ui_options_pad_back_script,"
      "menu_item_text=qs'A5D1B2AF',screen_id=options_menu_id,helper_text=qs'F869B4EE'}";
  constexpr std::string_view kSignedIn = "if CheckForSignIn local controller_index = ( $primary_controller )";
  const size_t library = Need(t.Find(kLibrary), kLibrary);
  if (library == 0 || !t.Is(library - 1, kSignedIn)) throw Missing{std::string(kSignedIn)};
  t.Erase(library - 1, Need(t.Find(kEnd, library), kEnd) + 1);
}

// Its Controls (ui_create_options_gameplay): Calibrate Lag and the lefty modes. Sound and Cheats are in Options itself.
void PatchControls(Text& t) {
  constexpr std::string_view kTitle = "menu_header_text_text = qs'AF9F86E6'";
  constexpr std::string_view kSound = R"qb(mainmenu_setup_option struct{choose_state=UIstate_options_audio,choose_params={from_pause_menu=0},back_script=ui_options_gameplay_pad_back_script,menu_item_text=qs'A0345D1C',screen_id=options_gameplay_menu_id,helper_text=qs'DBC6E6A9'})qb";
  constexpr std::string_view kCheats = R"qb(mainmenu_setup_option struct{choose_state=UIstate_options_cheats_new,back_script=ui_options_gameplay_pad_back_script,menu_item_text=qs'E6C0D255',screen_id=options_gameplay_menu_id,helper_text=qs'03AC90F0'})qb";
  t[Need(t.Find(kTitle), kTitle)] = "menu_header_text_text = ( $ghwor_t_controls )";
  const size_t sound = Need(t.Find(kSound), kSound);
  t[sound] = "mainmenu_setup_option struct{choose_script=ghwor_options_calibrate_lag,"
             "back_script=ui_options_gameplay_pad_back_script,menu_item_text=qs'550B8C8E',screen_id=options_gameplay_menu_id,"
             "helper_text=qs'FB6DA5BC'}";
  EraseAll(t, kCheats);
}

// Its Saves (ui_create_options_data).
void PatchSavesMenu(Text& t) {
  constexpr std::string_view kTitle = "menu_header_text_text = qs'C20B11FB'";
  t[Need(t.Find(kTitle), kTitle)] = "menu_header_text_text = ( $ghwor_t_saves )";
  // Our backups (src/save_backups.cpp) after the game's.
  constexpr std::string_view kEnd = "main_menu_finalize";
  t.Insert(Need(t.Find(kEnd), kEnd),
           "mainmenu_setup_option {\n"
           "choose_script = ghwor_open_backups\n"
           "back_script = ui_options_check_settings\n"
           "menu_item_text = ( $ghwor_t_backups )\n"
           "screen_id = options_data_menu_id\n"
           "helper_text = ( $ghwor_t_backups_help )\n"
           "}");
}

// The Hero Feed's tips (request_news_feed_item_hint): ours for the ones about the closed services, and every second time.
void PatchFeedTips(Text& t) {
  if (g_online_menus) return;
  constexpr std::string_view kTip = "GetRandomArrayElement ( $g_news_feed_hints )";
  t.Insert(Need(t.Find(kTip), kTip) + 1,
           "if ( ( $ghwor_tip_turn = 1 ) OR ( <element> = qs'ABF0B650' ) OR ( <element> = qs'BE4FEEB9' ) OR ( <elemen"
           "t> = qs'8E14FA15' ) OR ( <element> = qs'74111FD6' ) OR ( <element> = qs'631636E0' ) OR ( <element> ="
           " qs'35B096DB' ) OR ( <element> = qs'BABAAF85' ) OR ( <element> = qs'4F1F0E1C' ) OR ( <element> = qs'"
           "BC9AF294' ) OR ( <element> = qs'DA689EC7' ) OR ( <element> = qs'5D0DA1AE' ) )\n"
           "<element> = ( $ghwor_tip )\n"
           "endif");
}

// The boot's loading screen (create_loading_screen, which guitar_startup_spawned calls with the video logo_intro): the
// still picture the game has for the other loads, ingame_loading with its turning wheel, and no video. This script is
// looked up after guitar_startup_critical_loads, where ours are loaded; guitar_startup_spawned itself runs already.
void PatchBootLoadingScreen(Text& t) {
  if (!g_skip_intro) return;
  constexpr std::string_view kStatic = "if ( <loading_screen_type> = static )";
  t.Insert(Need(t.Find(kStatic), kStatic),
           "if ( <bink> = \"logo_intro\" )\n"
           "<loading_screen_type> = static\n"
           "endif");
}

// The song list's details (our ghwor_song_details, ghwor_song_stars): the new menus' layout has texts and a picture for
// them. Any other layout does not have these names, and nothing changes there.
void PatchSongDetails(Text& t) {
  constexpr std::string_view kMeters = "if ( <do_intensity> = 1 )";
  t.Insert(Need(t.Find(kMeters), kMeters),
           "if NOT ( <mode> = music_store )\n"
           "ghwor_song_details ui_struct = <ui_struct> about = <genre_year_text> length = <duration_text>\n"
           "endif");
}
void PatchSongStars(Text& t) {
  constexpr std::string_view kFirst = "if song_is_jamsession song = <song_checksum>";
  t.Insert(Need(t.Find(kFirst), kFirst), "ghwor_song_stars_clear details = <objid>");
  constexpr std::string_view kLast = "bar_fill = 0.0";
  t.Insert(Need(t.Find(kLast), kLast),
           "ghwor_song_stars details = <objid> total = ( <awards_earned> + <qp_power_stars> ) got = <challenge_awards> "
           "all = <challenge_awards_total> best = <best_stars>");
}

struct Patcher {
  std::string_view name;
  void (*patch)(Text&);
  bool always = false;  // online play's: patched with or without anything imported
};
constexpr Patcher kPatchers[] = {
    {"backup_vocals_create_highway", PatchLyricsSize, true},
    {"begin_song_after_intro", PatchMusicStart, true},
    {"ui_create_pausemenu", PatchPauseMenu, true},
    {"setup_highway", PatchSetupHighway, true},
    {"scene_swap_do", PatchSceneSwap, true},
    {"play_special_facial_anim", PatchSpecialFace, true},
    {"GuitarEvent_WhammyOn", PatchOpenWhammy, true},
    {"GuitarEvent_WhammyOff", PatchOpenWhammy, true},
    {"GuitarEvent_Open_Note_Sustain", PatchOpenSustain, true},
    {"GuitarEvent_Hit_Open_Note", PatchOpenHit, true},
    {"guitarevent_kick_drum_hit_note", PatchKickHit, true},
    {"net_songlist_continue_msg", PatchNetSongVenue, true},
    {"net_set_randomized_playlist", PatchNetPlaylistVenue, true},
    {"start_song_got_net_appearance", PatchNetAppearance, true},
    {"cas_drum_stick_bake_transforms", PatchSticks},
    {"create_band_member", PatchCreateBandMember, true},
    {"persistent_band_setup_new_character", PatchSingerNewCharacter, true},
    {"persistent_band_update_all_aliases", PatchSingerAliases, true},
    {"persistent_band_prepare_for_song", PatchSingerPrepare, true},
    {"persistent_band_prepare_for_song_exit", PatchSingerPrepareExit, true},
    {"persistent_band_refresh_changed_character", PatchSingerRefreshChanged, true},
    {"persistent_band_refresh_character", PatchSingerRefresh, true},
    {"setup_character_anims", PatchSingerAnimMember, true},
    {"register_initial_character_profiles", PatchRegister},
    {"band_lobby_build_select_rocker_submenu", PatchRockerMenu},
    {"change_band_for_song", PatchChangeBand},
    {"persistent_band_get_correct_vocals_character", PatchVocals},
    {"profile_can_be_modified", PatchCanBeModified},
    {"has_custom_rocker_been_modified", PatchRockerModified},
    {"restore_custom_musician_parts", PatchRestoreParts},
    {"ui_create_customize_character", PatchCustomizeHub},
    {"ui_init_character_selection", PatchCreatorInit},
    {"ui_create_character_selection", PatchCreatorList},
    {"band_lobby_select_rocker", PatchLobbyAccept},
    {"GuitarEvent_SongWon", PatchRestore},
    {"GuitarEvent_SongFailed", PatchRestore},
    {"ui_destroy_gameplay", PatchDestroyGameplay, true},
    {"is_venue_unlocked", PatchVenueUnlocked, true},
    {"is_moment_flag_enabled", PatchMomentFlag},
    {"band_lobby_build_select_venue_submenu", PatchVenueMenu},
    {"freeplay_pause_generate_entries_venue", PatchFreeplayVenueMenu},
    {"create_freeplay_menu", PatchFreeplayMenu},
    {"quickplay_choose_random_venue", PatchVenueDraw, true},
    {"debug_menu_build_change_venue_menu", PatchDebugVenues},
    {"debug_menu_change_venue_menu_name_builder", PatchDebugVenueName},
    {"create_crowd_models", PatchCrowdModels},
    {"Transition_SelectTransition", PatchTransitionSelect},
    {"band_lobby_VenueText", PatchVenueText},
    {"Load_Venue", PatchLoadVenue},
    {"start_gem_scroller", PatchGemScrollerStart, true},
    {"ensure_current_venue_is_loaded", PatchZoneCompare},
    {"Progression_SetProgressionNodeFlags", PatchProgressionFlags},
    {"Transition_Play", PatchTransitionPlay},
    {"Transition_GetProps", PatchTransitionProps},
    {"scriptevents_iterator", PatchScriptEvents},
    // An imported venue's clips, and (always: the songs need no other import) the imported songs' old-format clips.
    {"Band_PlayClip", PatchBandPlayClip, true},
    {"determine_if_moments_should_play", PatchMomentsBand, true},
    {"handle_drummer_moment_anim_blending", PatchDrummerMomentBlend, true},
    {"end_moment_anim", PatchEndMomentAnim, true},
    {"handle_moment_anim_blending", PatchPropClipStart},
    {"band_member_start_anims", PatchPropSongStart},
    {"play_win_anims_foreach", PatchPropSongEnd},
    {"play_lose_anims_foreach", PatchPropSongEnd},
    {"hold_drumkit_piece", PatchHoldDrumkitPiece, true},
    {"Default_Kit_anims", PatchDefaultKitAnims, true},
    {"Downloads_EnumContent", PatchDownloadsEnum, true},
    {"is_song_downloaded", PatchSongDownloaded, true},
    {"guitar_support_load_song", PatchLoadSong, true},
    {"guitar_support_init_players", PatchInitPlayers, true},
    {"create_main_menu_elements", PatchMainMenu, true},
    {"ui_create_hall_of_records", PatchMyStuff, true},
    {"ui_create_options_gameplay", PatchControls, true},
    {"request_news_feed_item_hint", PatchFeedTips, true},
    {"create_loading_screen", PatchBootLoadingScreen, true},
    {"ui_create_options_data", PatchSavesMenu, true},
    {"create_jam_menu", PatchStudioMenu, true},
    {"create_jam_song_select_popup", PatchStudioSongPopup, true},
    {"band_lobby_update_button_helpers", PatchLobbyHelpers, true},
    {"band_lobby_update_submenu_pad_handlers", PatchLobbyHandlers, true},
    {"create_visualizer", PatchCreateVisualizer},
    {"create_jumbotron", PatchCreateJumbotron},
    {"jumbotron_camera_startcallback", PatchJumbotronCallback},
    {"Venue_ScreenFX", PatchScreenFx},
    {"enable_bg_viewport_properties", PatchBgViewport},
    {"Preload_Encore_Event_Stream", PatchPreloadEncore},
    {"Zones_PakMan_DeInit", PatchPakManDeInit},
    {"lightshow_add_mood_override_reason", PatchMoodOverride},
    {"lightshow_remove_mood_override_reason", PatchMoodOverride},
    {"CameraCuts_SetArrayPrefix", PatchCameraPrefix},
    {"CameraCuts_StartCallback", PatchCameraStart},
    // The song list's lists (local_docs/150): with or without anything imported.
    {"songlist_update_sticky_header", PatchStickyHeader, true},
    {"songlist_options_create_menu_options", PatchOptionsMenu, true},
    {"ui_destroy_songlist_options", PatchOptionsDestroy, true},
    {"songlist_scroll_down", PatchScrollDown, true},
    {"songlist_scroll_up", PatchScrollUp, true},
    // The song list's search (local_docs/150).
    {"songlist_create_default_user_control_helpers", PatchSongListHelpers, true},
    {"songlist_options_setup_menu", PatchOptionsSetup, true},
    {"songlist_create", PatchSongListCreate, true},
    {"songlist_item_focus", PatchSongDetails, true},
    {"quickplay_songlist_update_awards", PatchSongStars, true},
    // The phone's live queue (src/phone_page.cpp).
    {"quickplay_song_started", PatchPhoneStarted, true},          // the first song only
    {"quickplay_set_new_song_in_gig_list", PatchPhoneNext, true},  // each one after it
    {"GuitarEvent_SongWon_Spawned", PatchPhoneQueue, true},
    {"GuitarEvent_SongFailed_Spawned", PatchPhoneQueue, true},
    {"quickplay_skip_song", PatchPhoneQueue, true},
    {"songlist_continue", PatchStageShuffle, true},
    // Custom Settings (local_docs/174).
    {"ui_create_songlist_options", PatchCustomSettingsFlags, true},
    {"invalidate_globaltags", PatchCustomSettingsLocked, true},
    {"IsBandCheating", PatchBandCheating, true},
    // The calibration's range (local_docs/179 step 1).
    {"ui_calibrate_lag_change", PatchCalibrationMenu, true},
    {"calibrate_highway_change_lag", PatchCalibrationHighway, true},
    {"calibrate_lag_calc_avg", PatchCalibrationAverage, true},
    {"calibrate_highway_setup_button_helpers", PatchCalibrationHelpers, true},
    {"calibrate_create_menu", PatchCalibrationList, true},
    // The main menu's quit pill (local_docs/179).
    {"ui_create_mainmenu_spawned", PatchQuitPill, true},
    {"main_menu_add_control_helpers", PatchQuitPill, true},
    {"news_feed_fix_main_menu_button_helpers", PatchQuitPill, true},
    {"news_feed_signin_change_cleanup", PatchQuitPill, true},
    {"ff_cleanup_expanded_view", PatchQuitPill, true},
    // The players who joined on the main menu (docs/technical/player-slots.md).
    {"ui_init_band_lobby", PatchLobbyInit, true},
    {"ui_deinit_band_lobby", PatchLobbyDeinit, true},
    {"create_freeplay_jump_in_event_handler", PatchFreeplayJoin, true},
    {"mainmenu_freeplay_timer", PatchFreeplayTimer, true},
    {"ui_create_options", PatchOptions, true},
};

// "Elige un rockero" by game (local_docs/87 "The rocker menu by game"): the games (GH WoR first, its list the game's
// own), a game's pages when it has more than 50 characters (local_docs/112), a game's or page's characters, a
// character's variants. Each level a state of band_lobby_submenu_states of its own, made
// as band_lobby_build_select_rocker_submenu makes select_rocker<i>; the data is the C++'s imported_rocker_menu
// (src/imported_characters.cpp, SetRockerMenu). Written in the game's own forms.
constexpr std::string_view kOwnScripts = R"qb(
// true when the imported characters' menu has a game (our band_lobby_build_select_rocker_submenu opens it then).
script imported_rocker_menu_has_games
games = ( ( $imported_rocker_menu ) . games )
GetArraySize <games>
if ( <array_size> > 0 )
    return struct{true}
endif
return struct{false}
endscript

// The profile list without the imported characters (the GH WoR list).
script imported_remove_from_list
RequireParams struct{[n:profile_list],all}
kept = [ ]
GetArraySize <profile_list>
num = <array_size>
if ( <num> > 0 )
    i = 0
    begin
        this_id = ( <profile_list> [ <i> ] )
        if NOT StructureContains structure = $imported_character_ids <this_id>
            AddArrayElement {
                array = <kept>
                element = <this_id>
            }
            kept = <array>
        endif
        i = ( <i> + 1 )
    repeat <num>
endif
return profile_list = <kept>
endscript

// Back to a level before (each level's back_script past the first).
script imported_rocker_back
RequireParams struct{[n:menu,player,submenu_index],all}
band_lobby_change_menu action = back menu = <menu> player = <player> submenu_index = <submenu_index> no_forced
endscript

// Level 1: "GH WoR" (the game's list) and the games with imported characters.
script imported_build_rocker_games
RequireParams struct{[n:player,submenu_index],all}
FormatText checksumname = submenu_data "band_lobby_submenu_data_%i" i = <submenu_index>
submenu_states = ( $band_lobby_submenu_states )
if ( $ <submenu_data> . is_managed = 0 )
    back_menu = main
    add_shortcuts = 1
else
    back_menu = manage_member
    add_shortcuts = 0
endif
games = ( ( $imported_rocker_menu ) . games )
array = [ ]
AddArrayElement {
    array = <array>
    element = {
        text = ( ( $imported_rocker_menu ) . wor_text )
        checksum = imported_rocker_wor
        choose_script = band_lobby_build_select_rocker_submenu
        select_params = { wor_list }
    }
}
GetArraySize <games>
num_games = <array_size>
i = 0
begin
    game = ( <games> [ <i> ] )
    pages = ( <game> . pages )
    GetArraySize <pages>
    if ( <array_size> > 0 )
        choose = imported_build_rocker_pages
    else
        choose = imported_build_rocker_characters
    endif
    AddArrayElement {
        array = <array>
        element = {
            text = ( <game> . text )
            checksum = ( <game> . id )
            choose_script = <choose>
            select_params = { game_index = <i> }
        }
    }
    i = ( <i> + 1 )
repeat <num_games>
FormatText checksumname = games_menu "imported_rocker_games%i" i = <submenu_index>
state = {
    options = <array>
    add_shortcuts = <add_shortcuts>
    back_script = band_lobby_cancel_select_rocker
    back_params = {
        menu = <back_menu>
        player = <player>
        submenu_index = <submenu_index>
    }
    title = qs'D1D16496'
}
AddParam structure_name = submenu_states name = <games_menu> value = <state>
Change band_lobby_submenu_states = <submenu_states>
band_lobby_change_menu action = Forward menu = <games_menu> player = <player> submenu_index = <submenu_index> no_forced
endscript

// Level 2 of a game with pages: its pages (SetRockerMenu: 50 characters each, named by the first and the last).
script imported_build_rocker_pages
RequireParams struct{[n:player,submenu_index,game_index],all}
submenu_states = ( $band_lobby_submenu_states )
games = ( ( $imported_rocker_menu ) . games )
pages = ( ( <games> [ <game_index> ] ) . pages )
array = [ ]
GetArraySize <pages>
num_pages = <array_size>
i = 0
begin
    page = ( <pages> [ <i> ] )
    AddArrayElement {
        array = <array>
        element = {
            text = ( <page> . text )
            checksum = ( <page> . id )
            choose_script = imported_build_rocker_characters
            select_params = {
                game_index = <game_index>
                page_index = <i>
            }
        }
    }
    i = ( <i> + 1 )
repeat <num_pages>
FormatText checksumname = games_menu "imported_rocker_games%i" i = <submenu_index>
FormatText checksumname = pages_menu "imported_rocker_pages%i" i = <submenu_index>
state = {
    options = <array>
    add_shortcuts = 0
    back_script = imported_rocker_back
    back_params = {
        menu = <games_menu>
        player = <player>
        submenu_index = <submenu_index>
    }
    title = qs'D1D16496'
}
AddParam structure_name = submenu_states name = <pages_menu> value = <state>
Change band_lobby_submenu_states = <submenu_states>
band_lobby_change_menu action = Forward menu = <pages_menu> player = <player> submenu_index = <submenu_index> no_forced
endscript

// Level 2 (or 3 under a page, page_index): a game's characters, or a page's (the preview shows each one's first
// variant). character_index is the character's place in the game's whole list.
script imported_build_rocker_characters
RequireParams struct{[n:player,submenu_index,game_index],all}
get_savegame_from_player player = <player>
submenu_states = ( $band_lobby_submenu_states )
games = ( ( $imported_rocker_menu ) . games )
game = ( <games> [ <game_index> ] )
characters = ( <game> . characters )
array = [ ]
GetArraySize <characters>
num_characters = <array_size>
i = 0
FormatText checksumname = back_menu "imported_rocker_games%i" i = <submenu_index>
if GotParam struct{page_index}
    page = ( ( <game> . pages ) [ <page_index> ] )
    i = ( <page> . first )
    num_characters = ( <page> . count )
    FormatText checksumname = back_menu "imported_rocker_pages%i" i = <submenu_index>
endif
begin
    character = ( <characters> [ <i> ] )
    first = ( <character> . first )
    AddArrayElement {
        array = <array>
        element = {
            text = ( <character> . text )
            checksum = ( <character> . id )
            choose_script = imported_build_rocker_variants
            select_params = {
                game_index = <game_index>
                character_index = <i>
            }
            additional_focus_script = band_lobby_focus_rocker
            additional_focus_params = {
                player = <player>
                submenu_index = <submenu_index>
                character_id = <first>
                savegame = <savegame>
            }
            additional_unfocus_script = band_lobby_unfocus_rocker
            additional_unfocus_params = {
                player = <player>
                submenu_index = <submenu_index>
                character_id = <first>
                savegame = <savegame>
            }
        }
    }
    i = ( <i> + 1 )
repeat <num_characters>
FormatText checksumname = characters_menu "imported_rocker_characters%i" i = <submenu_index>
state = {
    options = <array>
    add_shortcuts = 0
    back_script = imported_rocker_back
    back_params = {
        menu = <back_menu>
        player = <player>
        submenu_index = <submenu_index>
    }
    title = qs'D1D16496'
}
AddParam structure_name = submenu_states name = <characters_menu> value = <state>
Change band_lobby_submenu_states = <submenu_states>
band_lobby_change_menu action = Forward menu = <characters_menu> player = <player> submenu_index = <submenu_index> no_forced
endscript

// Level 3: a character's variants, each element as the game's own rocker elements are (band_lobby_select_rocker).
script imported_build_rocker_variants
RequireParams struct{[n:player,submenu_index,game_index,character_index],all}
get_savegame_from_player player = <player>
submenu_states = ( $band_lobby_submenu_states )
// The focus on the player's own character only when it is one of these (else the game's search runs past the end).
FormatText checksumname = submenu_data "band_lobby_submenu_data_%i" i = <submenu_index>
GetPlayerInfo ( $ <submenu_data> . player ) character_id out = current_character_id
found = 0
games = ( ( $imported_rocker_menu ) . games )
game = ( <games> [ <game_index> ] )
characters = ( <game> . characters )
character = ( <characters> [ <character_index> ] )
variants = ( <character> . variants )
array = [ ]
GetArraySize <variants>
num_variants = <array_size>
i = 0
begin
    variant = ( <variants> [ <i> ] )
    this_id = ( <variant> . id )
    if ( <this_id> = <current_character_id> )
        found = 1
    endif
    AddArrayElement {
        array = <array>
        element = {
            text = ( <variant> . text )
            checksum = <this_id>
            choose_script = band_lobby_select_rocker
            select_params = {
                savegame = <savegame>
                character_id = <this_id>
                character_savegame = <savegame>
                player = <player>
                submenu_index = <submenu_index>
            }
            additional_focus_script = band_lobby_focus_rocker
            additional_focus_params = {
                player = <player>
                submenu_index = <submenu_index>
                character_id = <this_id>
                savegame = <savegame>
            }
            additional_unfocus_script = band_lobby_unfocus_rocker
            additional_unfocus_params = {
                player = <player>
                submenu_index = <submenu_index>
                character_id = <this_id>
                savegame = <savegame>
            }
        }
    }
    i = ( <i> + 1 )
repeat <num_variants>
FormatText checksumname = characters_menu "imported_rocker_characters%i" i = <submenu_index>
FormatText checksumname = variants_menu "imported_rocker_variants%i" i = <submenu_index>
state = {
    options = <array>
    add_shortcuts = 0
    back_script = imported_rocker_back
    back_params = {
        menu = <characters_menu>
        player = <player>
        submenu_index = <submenu_index>
    }
    title = qs'D1D16496'
}
if ( <found> = 1 )
    AddParam structure_name = state name = focus_param value = character_id
endif
AddParam structure_name = submenu_states name = <variants_menu> value = <state>
// "Aceptar / Editar rockero" for a variant (band_lobby_select_rocker gives it to an imported character as the game's
// accept_gh_rocker to its Guitar Heroes), the same options, its back to these variants.
FormatText checksumname = accept_menu "imported_accept_rocker%i" i = <submenu_index>
accept = ( ( $band_lobby_submenu_states ) . accept_gh_rocker )
AddParam structure_name = accept name = back_script value = imported_rocker_back
AddParam structure_name = accept name = back_params value = { menu = <variants_menu> player = <player> submenu_index = <submenu_index> }
AddParam structure_name = submenu_states name = <accept_menu> value = <accept>
Change band_lobby_submenu_states = <submenu_states>
band_lobby_change_menu action = Forward menu = <variants_menu> player = <player> submenu_index = <submenu_index> no_forced
endscript

// true for an imported character the player can edit (src/imported_edits.cpp: every character of
// imported_original_appearances; the songs' hidden variants are not).
script imported_is_editable
RequireParams struct{[n:id],all}
if StructureContains structure = $imported_original_appearances <id>
    return struct{true}
endif
return struct{false}
endscript

// The Rocker Creator by game (ui_create_character_selection from the main menu, local_docs/101): its level in
// imported_creator_level (top, wor, game, page, character; src/imported_characters.cpp's SetRockerMenu makes it). true at
// the first level, or with no imported game (the creator as the game's).
script imported_creator_at_top
if NOT imported_rocker_menu_has_games
    return struct{true}
endif
if ( $imported_creator_level = top )
    return struct{true}
endif
return struct{false}
endscript

// The character imported_creator_game / imported_creator_character name, as <character>; false when there is none.
// (Not named as the global imported_creator_character: a script of a global's name is left out at the load.)
script imported_creator_find_character
games = ( ( $imported_rocker_menu ) . games )
GetArraySize <games>
game_index = ( $imported_creator_game )
if ( <game_index> >= <array_size> )
    return struct{false}
endif
characters = ( ( <games> [ <game_index> ] ) . characters )
GetArraySize <characters>
character_index = ( $imported_creator_character )
if ( <character_index> >= <array_size> )
    return struct{false}
endif
return true character = ( <characters> [ <character_index> ] )
endscript

// The level's own profiles out of the game's list (CharacterProfileGetList): the created rockers at the first level,
// the others without ours in GH WoR (the game's Guitar Heroes, as the creator listed them), a character's variants in
// the menu's order at its level, none at a game's or a page's (imported_creator_add_items gives its pages or
// characters).
script imported_creator_list
RequireParams struct{[n:profile_list],all}
if NOT imported_rocker_menu_has_games
    return profile_list = <profile_list>
endif
level = ( $imported_creator_level )
kept = [ ]
if ( <level> = game )
    return profile_list = <kept>
endif
if ( <level> = page )
    return profile_list = <kept>
endif
if ( <level> = character )
    if imported_creator_find_character
        variants = ( <character> . variants )
        GetArraySize <variants>
        num = <array_size>
        if ( <num> > 0 )
            i = 0
            begin
                AddArrayElement {
                    array = <kept>
                    element = ( ( <variants> [ <i> ] ) . id )
                }
                kept = <array>
                i = ( <i> + 1 )
            repeat <num>
        endif
    endif
    return profile_list = <kept>
endif
GetArraySize <profile_list>
num = <array_size>
if ( <num> > 0 )
    i = 0
    begin
        this_id = ( <profile_list> [ <i> ] )
        keep = 0
        if is_completely_custom_musician id = <this_id>
            if NOT ( <level> = wor )
                keep = 1
            endif
        elseif ( <level> = wor )
            if NOT StructureContains structure = $imported_character_ids <this_id>
                keep = 1
            endif
        endif
        if ( <keep> = 1 )
            AddArrayElement {
                array = <kept>
                element = <this_id>
            }
            kept = <array>
        endif
        i = ( <i> + 1 )
    repeat <num>
endif
return profile_list = <kept>
endscript

// After the profiles ui_create_character_selection listed (menu_index counts its elements, focus_index the one it
// focuses): the first level's GH WoR and games, or a game's characters. The element a level came back up from
// (imported_creator_focus, set by imported_creator_back) is focused, once.
script imported_creator_add_items
RequireParams struct{[n:savegame,menu_index,focus_index],all}
if NOT imported_rocker_menu_has_games
    return
endif
level = ( $imported_creator_level )
focus = ( $imported_creator_focus )
Change struct{imported_creator_focus=none}
games = ( ( $imported_rocker_menu ) . games )
if ( <level> = top )
    add_character_selection_item {
        name = ( ( $imported_rocker_menu ) . wor_text )
        bio = ( ( $imported_rocker_menu ) . wor_text )
        pad_choose_script = imported_creator_open
        pad_choose_params = { level = wor }
        additional_focus_script = imported_creator_item_focus
        additional_focus_params = {
            item = imported_rocker_wor
            savegame = <savegame>
            vmenu = create_character_selection_vmenu
        }
        additional_unfocus_script = change_character_unfocus
        additional_unfocus_params = { savegame = <savegame> }
    }
    if ( <focus> = imported_rocker_wor )
        focus_index = <menu_index>
    endif
    menu_index = ( <menu_index> + 1 )
    GetArraySize <games>
    num_games = <array_size>
    i = 0
    begin
        game = ( <games> [ <i> ] )
        add_character_selection_item {
            name = ( <game> . text )
            bio = ( <game> . text )
            pad_choose_script = imported_creator_open
            pad_choose_params = { level = game game_index = <i> }
            additional_focus_script = imported_creator_item_focus
            additional_focus_params = {
                item = ( <game> . id )
                savegame = <savegame>
                vmenu = create_character_selection_vmenu
            }
            additional_unfocus_script = change_character_unfocus
            additional_unfocus_params = { savegame = <savegame> }
        }
        if ( ( <game> . id ) = <focus> )
            focus_index = <menu_index>
        endif
        menu_index = ( <menu_index> + 1 )
        i = ( <i> + 1 )
    repeat <num_games>
elseif ( <level> = game )
    GetArraySize <games>
    game_index = ( $imported_creator_game )
    if ( <game_index> < <array_size> )
        game = ( <games> [ <game_index> ] )
        pages = ( <game> . pages )
        GetArraySize <pages>
        num_pages = <array_size>
        if ( <num_pages> > 0 )
            i = 0
            begin
                page = ( <pages> [ <i> ] )
                add_character_selection_item {
                    name = ( <page> . text )
                    bio = ( <page> . text )
                    pad_choose_script = imported_creator_open
                    pad_choose_params = { level = page game_index = <game_index> page_index = <i> }
                    additional_focus_script = imported_creator_item_focus
                    additional_focus_params = {
                        item = ( <page> . id )
                        savegame = <savegame>
                        vmenu = create_character_selection_vmenu
                    }
                    additional_unfocus_script = change_character_unfocus
                    additional_unfocus_params = { savegame = <savegame> }
                }
                if ( ( <page> . id ) = <focus> )
                    focus_index = <menu_index>
                endif
                menu_index = ( <menu_index> + 1 )
                i = ( <i> + 1 )
            repeat <num_pages>
        else
            characters = ( <game> . characters )
            GetArraySize <characters>
            imported_creator_add_characters {
                savegame = <savegame>
                menu_index = <menu_index>
                focus_index = <focus_index>
                focus = <focus>
                game_index = <game_index>
                first_index = 0
                count = <array_size>
            }
        endif
    endif
elseif ( <level> = page )
    GetArraySize <games>
    game_index = ( $imported_creator_game )
    if ( <game_index> < <array_size> )
        pages = ( ( <games> [ <game_index> ] ) . pages )
        GetArraySize <pages>
        page_index = ( $imported_creator_page )
        if ( <page_index> < <array_size> )
            page = ( <pages> [ <page_index> ] )
            imported_creator_add_characters {
                savegame = <savegame>
                menu_index = <menu_index>
                focus_index = <focus_index>
                focus = <focus>
                game_index = <game_index>
                first_index = ( <page> . first )
                count = ( <page> . count )
            }
        endif
    endif
endif
return menu_index = <menu_index> focus_index = <focus_index>
endscript

// A game's characters [first_index, first_index + count) as the creator's elements (imported_creator_add_items, at a
// game's level or a page's); character_index is the character's place in the game's whole list.
script imported_creator_add_characters
RequireParams struct{[n:savegame,menu_index,focus_index,focus,game_index,first_index,count],all}
if ( <count> > 0 )
    games = ( ( $imported_rocker_menu ) . games )
    characters = ( ( <games> [ <game_index> ] ) . characters )
    i = <first_index>
    begin
        character = ( <characters> [ <i> ] )
        add_character_selection_item {
            name = ( <character> . text )
            bio = ( <character> . text )
            pad_choose_script = imported_creator_open
            pad_choose_params = { level = character game_index = <game_index> character_index = <i> }
            additional_focus_script = imported_creator_item_focus
            additional_focus_params = {
                item = ( <character> . id )
                preview_id = ( <character> . first )
                savegame = <savegame>
                vmenu = create_character_selection_vmenu
            }
            additional_unfocus_script = change_character_unfocus
            additional_unfocus_params = { savegame = <savegame> }
        }
        if ( ( <character> . id ) = <focus> )
            focus_index = <menu_index>
        endif
        menu_index = ( <menu_index> + 1 )
        i = ( <i> + 1 )
    repeat <count>
endif
return menu_index = <menu_index> focus_index = <focus_index>
endscript

// The focus on a GH WoR, game or character element: the element's look (character_selection_focus), the choose and
// back helpers, and for a character its first variant shown, as change_character_focus shows a profile (without its
// Restablecer and delete handlers). The barrel menu sends a focus twice (check_character_vmenu_flag): shown once.
script imported_creator_item_focus
SetSpawnInstanceLimits struct{max=1,management=ignore_spawn_request}
RequireParams struct{[n:savegame,item,id,vmenu],all}
skip_preview = 0
if NOT <vmenu> : check_character_vmenu_flag character_id = <item>
    skip_preview = 1
endif
character_selection_focus id = <id>
cleanup_character_select_handlers
character_select_num_custom_profiles : SE_SetProps struct{alpha=0.0}
add_user_control_helper struct{text=qs'C18D5E76',button=green,z=100000}
add_user_control_helper struct{text=qs'AF4D5DD2',button=red,z=100000}
if ( <skip_preview> = 0 )
    if GotParam struct{preview_id}
        CharacterProfileGetStruct name = <preview_id> savegame = <savegame>
        cas_queue_add_request appearance = ( <profile_struct> . appearance ) player = ( $cas_current_player ) instrument = none
    endif
endif
endscript

// The creator's list built again at its level, as the game builds it again after a dialog
// (ui_character_select_return_spawned): menu_refresh runs ui_create_character_selection again with the state's data.
script imported_creator_refresh
if ScreenElementExists struct{id=create_character_selection_vmenu}
    LaunchEvent struct{type=unfocus,target=create_character_selection_vmenu}
    create_character_selection_vmenu : SE_SetProps struct{block_events}
endif
ui_event_wait struct{event=menu_refresh}
endscript

// A level opened (GH WoR, a game, a page, a character).
script imported_creator_open
RequireParams struct{[n:level],all}
if ScriptIsRunning struct{ui_create_character_selection}
    return
endif
Change imported_creator_level = <level>
if GotParam struct{game_index}
    Change imported_creator_game = <game_index>
endif
if GotParam struct{page_index}
    Change imported_creator_page = <page_index>
endif
if GotParam struct{character_index}
    Change imported_creator_character = <character_index>
endif
Change struct{imported_creator_focus=none}
imported_creator_refresh
endscript

// Back below the first level (its pad_back_script there): the level above, the element it came from focused. The
// first level's back is the game's character_select_back_out.
script imported_creator_back
if ScriptIsRunning struct{ui_create_character_selection}
    return
endif
level = ( $imported_creator_level )
focus = imported_rocker_wor
games = ( ( $imported_rocker_menu ) . games )
GetArraySize <games>
num_games = <array_size>
game_index = ( $imported_creator_game )
num_pages = 0
if ( <game_index> < <num_games> )
    pages = ( ( <games> [ <game_index> ] ) . pages )
    GetArraySize <pages>
    num_pages = <array_size>
endif
if ( <level> = character )
    if imported_creator_find_character
        focus = ( <character> . id )
    endif
    if ( <num_pages> > 0 )
        Change struct{imported_creator_level=page}
    else
        Change struct{imported_creator_level=game}
    endif
elseif ( <level> = page )
    page_index = ( $imported_creator_page )
    if ( <page_index> < <num_pages> )
        focus = ( ( <pages> [ <page_index> ] ) . id )
    endif
    Change struct{imported_creator_level=game}
elseif ( <level> = game )
    if ( <game_index> < <num_games> )
        focus = ( ( <games> [ <game_index> ] ) . id )
    endif
    Change struct{imported_creator_level=top}
else
    Change struct{imported_creator_level=top}
endif
Change imported_creator_focus = <focus>
imported_creator_refresh
endscript
)qb";


// The songs' bands (local_docs/94 section 5; the data from src/imported_characters.cpp's SetSongBands). Written in the
// game's own forms; the players' characters are set as the band lobby sets them (set_chosen_character_id), not stored.
constexpr std::string_view kBandScripts = R"qb(
// Whether an entry of $imported_song_bands plays now (local_docs/174 step 3): a guest's while its game's guests are
// on ($imported_guests_now_<game>), a band's while its game's band is in the entry's look
// ($imported_band_look_now_<game>). Custom Settings changes them in game.
script imported_band_entry_on
FormatText checksumname = guests_now "imported_guests_now_%s" s = ( <band> . game )
FormatText checksumname = look_now "imported_band_look_now_%s" s = ( <band> . game )
if StructureContains structure = <band> guest
    if GlobalExists name = <guests_now>
        if ( ( $ <guests_now> ) = 1 )
            return on = 1
        endif
    endif
    return on = 0
endif
if GlobalExists name = <look_now>
    if ( ( $ <look_now> ) = ( <band> . look ) )
        return on = 1
    endif
endif
return on = 0
endscript

// A song a [song] block names ($imported_band_songs): whether its band or guests play now (on), and its singer
// with a guitar (singer: 1 a guitar, 2 a bass) and whether it is a guest's song (guest).
script imported_band_song_on
if NOT GlobalExists name = imported_band_songs
    return on = 0 singer = 0 guest = 0
endif
if NOT StructureContains structure = ( $imported_band_songs ) <song>
    return on = 0 singer = 0 guest = 0
endif
flags = ( ( $imported_band_songs ) . <song> )
on = 0
if ( ( <flags> . guest ) = 1 )
    FormatText checksumname = guests_now "imported_guests_now_%s" s = ( <flags> . game )
    if GlobalExists name = <guests_now>
        if ( ( $ <guests_now> ) = 1 )
            on = 1
        endif
    endif
else
    FormatText checksumname = look_now "imported_band_look_now_%s" s = ( <flags> . game )
    if GlobalExists name = <look_now>
        if NOT ( ( $ <look_now> ) = off )
            on = 1
        endif
    endif
endif
return on = <on> singer = ( <flags> . singer ) guest = ( <flags> . guest )
endscript

// Called at change_band_for_song's end outside career. In Quickplay+ off the network, a song of $imported_song_bands
// (its name or its title and artist) gets its band: each part's player the member of that part ($imported_auto_assign: bots, the
// parts no one plays; all, every part); a guitarist with the song's guitar is a profile of its own (the C++'s variant).
script imported_band_apply
imported_band_restore
if ( $imported_auto_assign = off )
    return
endif
// online with someone else (with online play on, alone is an internet session too: local_docs/174)
if NOT ghwor_cs_allowed
    return
endif
gamemode_gettype
if NOT ( <type> = quickplay )
    return
endif
Playlist_GetCurrentSong
if ( <current_song> = null OR <current_song> = none )
    return
endif
if NOT FastStructureContains structure = $gh_songlist_props name = <current_song>
    return
endif
song_struct = ( $gh_songlist_props . <current_song> )
// a band by the song's name, or by its title and artist (local_docs/164 section 5)
keys = 0
if StructureContains structure = <song_struct> title
    if StructureContains structure = <song_struct> artist
        keys = 1
    endif
endif
songs = ( $imported_song_bands )
GetArraySize <songs>
num_songs = <array_size>
if ( <num_songs> = 0 )
    return
endif
// the song's band in its game's look now, or its guests while they are on (imported_band_entry_on)
found = 0
i = 0
begin
    band = ( <songs> [ <i> ] )
    match = 0
    if StructureContains structure = <band> song
        if ( <current_song> = ( <band> . song ) )
            match = 1
        endif
    endif
    if ( <keys> = 1 )
        if StructureContains structure = <band> title
            if ( ( <song_struct> . title ) = ( <band> . title ) )
                if ( ( <song_struct> . artist ) = ( <band> . artist ) )
                    match = 1
                endif
            endif
        endif
    endif
    if ( <match> = 1 )
        imported_band_entry_on band = <band>
        if ( <on> = 1 )
            found = 1
            break
        endif
    endif
    i = ( <i> + 1 )
repeat <num_songs>
if ( <found> = 0 )
    return
endif
saved = { }
given = { }
get_player_infos_in_use
i = 0
begin
    player = ( <player_infos_in_use> [ <i> ] )
    GetPlayerInfo <player> part
    member = none
    if ( <part> = guitar )
        member = ( <band> . guitarist )
    elseif ( <part> = bass )
        member = ( <band> . bassist )
    elseif ( <part> = drum )
        member = ( <band> . drummer )
    elseif ( <part> = vocals )
        member = ( <band> . vocalist )
    endif
    if ( $imported_auto_assign = bots )
        if PlayerInfoEquals <player> in_game = 1
            member = none
        endif
    endif
    if NOT ( <member> = none )
        if StructureContains structure = <given> <member>
            member = none
        endif
    endif
    if NOT ( <member> = none )
        GetPlayerInfo <player> chosen_character_id
        GetPlayerInfo <player> chosen_character_savegame
        FormatText checksumname = key "player%i" i = <player>
        AddParam structure_name = saved name = <key> value = { id = <chosen_character_id> savegame = <chosen_character_savegame> member = <member> }
        AddParam structure_name = given name = <member> value = 1
        GetPlayerInfo <player> character_savegame
        savegame = <character_savegame>
        if ( <savegame> < 0 )
            get_persistent_band_savegame
        endif
        set_chosen_character_id player = <player> id = <member> savegame = <savegame> no_store
    endif
    i = ( <i> + 1 )
repeat 4
Change imported_band_saved = <saved>
endscript

// The players' own characters back (unless a player chose another meanwhile): the kit variants first, then the band.
script imported_band_restore
imported_kit_restore
saved = ( $imported_band_saved )
GetMaxPlayers
player = 1
begin
    FormatText checksumname = key "player%i" i = <player>
    if StructureContains structure = <saved> <key>
        entry = ( <saved> . <key> )
        GetPlayerInfo <player> chosen_character_id
        if ( <chosen_character_id> = ( <entry> . member ) )
            set_chosen_character_id player = <player> id = ( <entry> . id ) savegame = ( <entry> . savegame ) no_store
        endif
    endif
    player = ( <player> + 1 )
repeat <max_players>
Change imported_band_saved = { }
endscript

// Called after imported_band_apply (local_docs/114). A look with a drum kit of its own ($imported_kit_variants: Lars
// Ulrich's, Alex Van Halen's) that drums a song whose clips give the drummer a capture ($imported_drummer_capture_songs)
// plays its kit variant there: the same look with that kit, and its drummer skeleton with the kit's pieces where the
// capture hits them. A look with a kit per venue ($imported_kit_venue_variants: Alex's five, local_docs/122) plays the
// venue's ($current_level) in GH Van Halen's venues, the chosen one elsewhere. Off the network only (the other side
// may lack the variant).
script imported_kit_apply
Change imported_kit_notes_now = 0
Change imported_kit_cymbal_4_now = 0
if NOT ghwor_cs_allowed
    return
endif
Playlist_GetCurrentSong
if ( <current_song> = null OR <current_song> = none )
    return
endif
if StructureContains structure = ( $imported_kit_note_songs ) <current_song>
    Change imported_kit_notes_now = 1
endif
songs = ( $imported_drummer_capture_songs )
if NOT StructureContains structure = <songs> <current_song>
    return
endif
kits = ( $imported_kit_variants )
saved = { }
get_player_infos_in_use
i = 0
begin
    player = ( <player_infos_in_use> [ <i> ] )
    GetPlayerInfo <player> part
    if ( <part> = drum )
        GetPlayerInfo <player> chosen_character_id
        // A player's own look is its chosen_character_id; a band member played by the game (the band's drummer) has
        // its look in character_id only (local_docs/114).
        look = <chosen_character_id>
        if NOT StructureContains structure = <kits> <look>
            GetPlayerInfo <player> character_id
            look = <character_id>
        endif
        if StructureContains structure = <kits> <look>
            variant = ( <kits> . <look> )
            // a look whose kit is chosen (Alex's, $imported_kit_now_ghvh: Custom Settings changes it)
            if StructureContains structure = ( $imported_kit_choices ) <look>
                choices = ( ( $imported_kit_choices ) . <look> )
                GetArraySize <choices>
                k = ( ( $imported_kit_now_ghvh ) - 1 )
                if ( ( <k> >= 0 ) AND ( <k> < <array_size> ) )
                    if NOT ( ( <choices> [ <k> ] ) = none )
                        variant = ( <choices> [ <k> ] )
                    endif
                endif
            endif
            venue_kits = ( $imported_kit_venue_variants )
            if StructureContains structure = <venue_kits> <look>
                per_venue = ( <venue_kits> . <look> )
                level = ( $current_level )
                if StructureContains structure = <per_venue> <level>
                    variant = ( <per_venue> . <level> )
                endif
            endif
            GetPlayerInfo <player> chosen_character_savegame
            FormatText checksumname = key "player%i" i = <player>
            AddParam structure_name = saved name = <key> value = { id = <chosen_character_id> savegame = <chosen_character_savegame> member = <variant> }
            GetPlayerInfo <player> character_savegame
            savegame = <character_savegame>
            if ( <savegame> < 0 )
                get_persistent_band_savegame
            endif
            set_chosen_character_id player = <player> id = <variant> savegame = <savegame> no_store
            Change imported_kit_cymbal_4_now = 1
        endif
    endif
    i = ( <i> + 1 )
repeat 4
Change imported_kit_saved = <saved>
endscript

// The looks imported_kit_apply gave their kit variant back (unless a player chose another meanwhile).
script imported_kit_restore
Change imported_kit_notes_now = 0
Change imported_kit_cymbal_4_now = 0
saved = ( $imported_kit_saved )
GetMaxPlayers
player = 1
begin
    FormatText checksumname = key "player%i" i = <player>
    if StructureContains structure = <saved> <key>
        entry = ( <saved> . <key> )
        GetPlayerInfo <player> chosen_character_id
        if ( <chosen_character_id> = ( <entry> . member ) )
            set_chosen_character_id player = <player> id = ( <entry> . id ) savegame = ( <entry> . savegame ) no_store
        endif
    endif
    player = ( <player> + 1 )
repeat <max_players>
Change imported_kit_saved = { }
endscript

// true while the player plays the member imported_band_apply gave it (persistent_band_get_correct_vocals_character
// leaves it then).
script imported_band_holds
RequireParams struct{[n:player],all}
saved = ( $imported_band_saved )
FormatText checksumname = key "player%i" i = <player>
if StructureContains structure = <saved> <key>
    GetPlayerInfo <player> chosen_character_id
    if ( <chosen_character_id> = ( ( <saved> . <key> ) . member ) )
        return struct{true}
    endif
endif
return struct{false}
endscript

// --- a song's prop in a band member's hand (local_docs/182; src/imported_characters.cpp SetSongProps) ----------------
// GH Van Halen's drill in Intruder / (Oh) Pretty Woman: whoever plays the [song_prop]'s part in that song is built with
// the prop in the microphone slot (every guitarist and bassist has a hidden microphone), tagged with it, and shows it
// while the song's clips put the prop's bone in the hand. No animation is changed.

// persistent_band_refresh_character / _changed_character: <profile_struct> with the song's prop in the microphone slot
// when <player> plays the part that holds it. Not in the band lobby or the Rocker Creator, in Quest or Party Play
// (freeplay builds no band again between songs), nor online with someone else.
script imported_song_prop_look
if NOT GotParam struct{profile_struct}
    return
endif
if ( ( $in_band_lobby = 1 ) OR ( $is_in_cas = 1 ) )
    return
endif
gamemode_gettype
if ( ( <type> = career ) OR ( <type> = freeplay ) )
    return
endif
if imported_online_with_others
    return
endif
Playlist_GetCurrentSong
if NOT StructureContains structure = $imported_song_props <current_song>
    return
endif
imported_prop = ( $imported_song_props . <current_song> )
GetPlayerInfo <player> part
if NOT ( <part> = ( <imported_prop> . part ) )
    return
endif
if NOT StructureContains structure = <profile_struct> appearance
    return
endif
imported_look = ( <profile_struct> . appearance )
imported_mic = { desc_id = ( <imported_prop> . prop ) }
return profile_struct = { <profile_struct> appearance = { <imported_look> CAS_Mic = <imported_mic> } }
endscript

// create_band_member: band member <name> tagged with the song's prop it was built with (imported_song_prop), or none.
script imported_song_prop_tag
imported_tag = none
if GotParam struct{profile_struct}
    if StructureContains structure = <profile_struct> appearance
        imported_look = ( <profile_struct> . appearance )
        if StructureContains structure = <imported_look> CAS_Mic
            imported_mic = ( <imported_look> . CAS_Mic )
            if StructureContains structure = <imported_mic> desc_id
                imported_desc = ( <imported_mic> . desc_id )
                if StructureContains structure = $imported_song_prop_ids <imported_desc>
                    imported_tag = <imported_desc>
                endif
            endif
        endif
    endif
endif
<name> : SetTags imported_song_prop = <imported_tag>
endscript

// handle_moment_anim_blending (a clip starts on a band member; the member's script): a member built with this song's
// prop watches its hand while the clip plays.
script imported_song_prop_start
if NOT GetSingleTag struct{imported_song_prop}
    return
endif
if ( <imported_song_prop> = none )
    return
endif
Playlist_GetCurrentSong
if NOT StructureContains structure = $imported_song_props <current_song>
    return
endif
imported_prop = ( $imported_song_props . <current_song> )
if NOT ( ( <imported_prop> . prop ) = <imported_song_prop> )
    return
endif
obj_killspawnedscript struct{name=imported_song_prop_watch}
obj_spawnscriptnow struct{imported_song_prop_watch}
endscript

// The member's prop shown while its bone is within the song's distance of the hand that holds it (the drill: 0.19 m
// from the right hand's target while Eddie holds it, 0.5 to 4 m while the clip has it set down; local_docs/182). Ends
// with the clip (end_moment_anim), the song's end (the win and lose anims), the band lobby or the Rocker Creator.
script imported_song_prop_watch
Playlist_GetCurrentSong
if NOT StructureContains structure = $imported_song_props <current_song>
    return
endif
imported_prop = ( $imported_song_props . <current_song> )
imported_shown = 2
begin
    if ( ( $in_band_lobby = 1 ) OR ( $is_in_cas = 1 ) )
        hide_mic_microphone
        return
    endif
    imported_want = 0
    imported_check = 1
    if ( $cheat_airinstruments = 1 )
        imported_check = 0
    endif
    // Not while a transition plays (the band's intro before the song, its outro): its clips are WoR's own animations,
    // whose strum layer puts the prop's bone by the hand (local_docs/182 section 7). Nor before the music starts.
    if NOT ( $current_playing_transition = none )
        imported_check = 0
    endif
    GetSongTimeMs
    if ( <time> < 0.0 )
        imported_check = 0
    endif
    if ( <imported_check> = 1 )
        obj_getboneposition Bone = ( <imported_prop> . bone )
        imported_px = <x>
        imported_py = <y>
        imported_pz = <z>
        obj_getboneposition Bone = ( <imported_prop> . hand )
        imported_dx = ( <imported_px> - <x> )
        imported_dy = ( <imported_py> - <y> )
        imported_dz = ( <imported_pz> - <z> )
        imported_d2 = ( ( ( <imported_dx> * <imported_dx> ) + ( <imported_dy> * <imported_dy> ) ) + ( <imported_dz> * <imported_dz> ) )
        if ( <imported_d2> < ( <imported_prop> . distance2 ) )
            imported_want = 1
        endif
    endif
    if NOT ( <imported_want> = <imported_shown> )
        imported_shown = <imported_want>
        if ( <imported_shown> = 1 )
            show_mic_microphone
        else
            hide_mic_microphone
        endif
    endif
    wait struct{1,gameframe}
repeat
endscript

// end_moment_anim (a clip's end; the member's script): its watch ends and the prop hides.
script imported_song_prop_end
if NOT GetSingleTag struct{imported_song_prop}
    return
endif
if ( <imported_song_prop> = none )
    return
endif
obj_killspawnedscript struct{name=imported_song_prop_watch}
hide_mic_microphone
endscript

// band_member_start_anims (a song's setup, a retry too) and the win and lose anims: member <name>'s prop hidden.
script imported_song_prop_hide
if NOT CompositeObjectExists name = <name>
    return
endif
if NOT <name> : GetSingleTag struct{imported_song_prop}
    return
endif
if ( <imported_song_prop> = none )
    return
endif
<name> : obj_killspawnedscript struct{name=imported_song_prop_watch}
<name> : hide_mic_microphone
endscript

)qb";

// The venue menu by game (local_docs/95): "GH WoR" (the game's list) and each game with imported venues, then a
// game's venues. Each level a state of band_lobby_submenu_states of its own, made as
// band_lobby_build_select_venue_submenu makes select_venue; the data is the C++'s imported_venue_menu
// (src/imported_venues.cpp). A venue's element is the game's own (band_lobby_change_global). Written in the game's
// own forms.
constexpr std::string_view kVenueScripts = R"qb(
// A cut's camera (camparams, our CameraCuts_StartCallback) locked to its game's member mocap lock target (an imported
// venue's own arrays: guitarist_ / bassist_ / vocalist_ / drummer_mocap_lock_target_01/02, and the head-to-head
// vocalist2_ / drummer2_) gets WoR's for that member (musicianN_mocap_lock_target_01/02, get_musician_mocap_lock_target),
// which WoR animates (local_docs/108 section 17).
script imported_remap_mocap_lock
if NOT GotParam struct{camparams}
    return
endif
if NOT StructureContains structure = <camparams> LockTo
    return
endif
imported_lock = ( <camparams> . LockTo )
imported_role = none
imported_cam = 1
if ( <imported_lock> = guitarist_mocap_lock_target_01 )
    imported_role = guitarist
elseif ( <imported_lock> = guitarist_mocap_lock_target_02 )
    imported_role = guitarist
    imported_cam = 2
elseif ( <imported_lock> = bassist_mocap_lock_target_01 )
    imported_role = bassist
elseif ( <imported_lock> = bassist_mocap_lock_target_02 )
    imported_role = bassist
    imported_cam = 2
elseif ( ( <imported_lock> = vocalist_mocap_lock_target_01 ) OR ( <imported_lock> = vocalist2_mocap_lock_target_01 ) )
    imported_role = vocalist
elseif ( ( <imported_lock> = vocalist_mocap_lock_target_02 ) OR ( <imported_lock> = vocalist2_mocap_lock_target_02 ) )
    imported_role = vocalist
    imported_cam = 2
elseif ( ( <imported_lock> = drummer_mocap_lock_target_01 ) OR ( <imported_lock> = drummer2_mocap_lock_target_01 ) )
    imported_role = drummer
elseif ( ( <imported_lock> = drummer_mocap_lock_target_02 ) OR ( <imported_lock> = drummer2_mocap_lock_target_02 ) )
    imported_role = drummer
    imported_cam = 2
endif
if ( <imported_role> = none )
    return
endif
get_musician_mocap_lock_target name = <imported_role> camera = <imported_cam>
return camparams = { <camparams> LockTo = <lock_target> }
endscript

// Playing online with someone else: the imported venues are left out then (every player would need them). Not
// InInternetMode alone: with online play on, every band lobby is an internet session (band_lobby_net_setup ->
// net_init: the party friends can join), a player alone in it too. A remote player in the game, or in the party.
script imported_online_with_others
if NOT InInternetMode
    return struct{false}
endif
GetNumPlayersInGame struct{remote}
if ( <num_players> > 0 )
    return struct{true}
endif
if bl_does_have_remote_party_connections
    return struct{true}
endif
return struct{false}
endscript

// g_crowd_members for the zone loaded (called first in create_crowd_models): its crowd config's 2D peds crowd1..crowdN
// (N its ped viewports: an imported venue's own config, imported_venue_crowd_configs, else the game's), then the list's
// other members (the 3D crowd's) in their order. For WoR's own zones that is WoR's list as it ships.
script imported_crowd_members_update
if NOT GlobalExists struct{name=g_crowd_members}
    return
endif
crowd_config = $crowd_config_xenon
if GetPakManCurrentName struct{map=zones}
    FormatText checksumname = imported_zone "%s" s = <pakname>
    if StructureContains structure = $imported_venue_crowd_configs <imported_zone>
        crowd_config = ( $imported_venue_crowd_configs . <imported_zone> )
    endif
endif
GetArraySize ( $ <crowd_config> . ped_viewport_params )
num_peds = <array_size>
members = [ ]
i = 1
begin
    FormatText checksumname = ped "crowd%d" d = <i>
    AddArrayElement array = <members> element = <ped>
    members = <array>
    i = ( <i> + 1 )
repeat <num_peds>
old = ( $g_crowd_members )
GetArraySize <old>
num_old = <array_size>
if ( <num_old> > 0 )
    i = 0
    begin
        member = ( <old> [ <i> ] )
        if NOT StructureContains structure = $imported_crowd_peds <member>
            AddArrayElement array = <members> element = <member>
            members = <array>
        endif
        i = ( <i> + 1 )
    repeat <num_old>
endif
Change g_crowd_members = <members>
endscript

// true when the imported venues' menu has a game (our band_lobby_build_select_venue_submenu opens it then).
script imported_venue_menu_has_games
games = ( ( $imported_venue_menu ) . games )
GetArraySize <games>
if ( <array_size> > 0 )
    return struct{true}
endif
return struct{false}
endscript

// true when the venue is one of the game's (an element of imported_venue_menu's games).
script imported_venue_in_game
RequireParams struct{[n:game,venue],all}
venues = ( <game> . venues )
GetArraySize <venues>
num = <array_size>
if ( <num> > 0 )
    i = 0
    begin
        if ( ( ( <venues> [ <i> ] ) . id ) = <venue> )
            return struct{true}
        endif
        i = ( <i> + 1 )
    repeat <num>
endif
return struct{false}
endscript

// Level 1: "GH WoR" (the game's list) and the games with imported venues. The current venue's game gets the venue's
// key as its checksum, so focus_param = venue focuses it.
script imported_build_venue_games
RequireParams struct{[n:player,submenu_index],all}
submenu_states = ( $band_lobby_submenu_states )
current_venue = ( $g_band_lobby_current_level )
games = ( ( $imported_venue_menu ) . games )
wor_checksum = imported_venues_wor
if NOT StructureContains structure = $imported_venue_ids <current_venue>
    wor_checksum = <current_venue>
endif
array = [ ]
AddArrayElement {
    array = <array>
    element = {
        text = ( ( $imported_venue_menu ) . wor_text )
        checksum = <wor_checksum>
        choose_script = band_lobby_build_select_venue_submenu
        select_params = { wor_list }
    }
}
GetArraySize <games>
num_games = <array_size>
i = 0
begin
    game = ( <games> [ <i> ] )
    checksum = ( <game> . id )
    if imported_venue_in_game game = <game> venue = <current_venue>
        checksum = <current_venue>
    endif
    AddArrayElement {
        array = <array>
        element = {
            text = ( <game> . text )
            checksum = <checksum>
            choose_script = imported_build_venue_list
            select_params = { game_index = <i> }
        }
    }
    i = ( <i> + 1 )
repeat <num_games>
FormatText checksumname = games_menu "imported_venue_games%i" i = <submenu_index>
state = {
    options = <array>
    add_shortcuts = 1
    focus_param = venue
    back_script = band_lobby_change_menu
    back_params = {
        menu = main
        action = back
        player = <player>
        submenu_index = <submenu_index>
    }
    title = qs'2734D9A3'
}
AddParam structure_name = submenu_states name = <games_menu> value = <state>
Change band_lobby_submenu_states = <submenu_states>
band_lobby_change_menu action = Forward menu = <games_menu> player = <player> submenu_index = <submenu_index>
endscript

// Level 2: a game's venues, each element as the game's own venue elements are.
script imported_build_venue_list
RequireParams struct{[n:player,submenu_index,game_index],all}
submenu_states = ( $band_lobby_submenu_states )
current_venue = ( $g_band_lobby_current_level )
games = ( ( $imported_venue_menu ) . games )
game = ( <games> [ <game_index> ] )
venues = ( <game> . venues )
found = 0
array = [ ]
GetArraySize <venues>
num_venues = <array_size>
i = 0
begin
    venue = ( <venues> [ <i> ] )
    venue_id = ( <venue> . id )
    if ( <venue_id> = <current_venue> )
        found = 1
    endif
    venue_text = ( <venue> . text )
    // An encore entry (local_docs/110): "<title> (Encore)", the title maybe a localized string.
    if StructureContains structure = <venue> encore
        FormatText textname = venue_text qs"%a %b" a = <venue_text> b = "(Encore)"
    endif
    AddArrayElement {
        array = <array>
        element = {
            text = <venue_text>
            checksum = <venue_id>
            choose_script = band_lobby_change_global
            select_params = {
                global = g_band_lobby_current_level
                value = <venue_id>
                action = back
                menu = main
                player = <player>
                submenu_index = <submenu_index>
            }
        }
    }
    i = ( <i> + 1 )
repeat <num_venues>
FormatText checksumname = games_menu "imported_venue_games%i" i = <submenu_index>
FormatText checksumname = list_menu "imported_venue_list%i" i = <submenu_index>
state = {
    options = <array>
    add_shortcuts = 1
    back_script = band_lobby_change_menu
    back_params = {
        menu = <games_menu>
        action = back
        player = <player>
        submenu_index = <submenu_index>
    }
    title = qs'2734D9A3'
}
if ( <found> = 1 )
    AddParam structure_name = state name = focus_param value = venue
endif
AddParam structure_name = submenu_states name = <list_menu> value = <state>
Change band_lobby_submenu_states = <submenu_states>
band_lobby_change_menu action = Forward menu = <list_menu> player = <player> submenu_index = <submenu_index>
endscript

// A viewport's tone map back on WoR's own LUT (lut_default, in z_in_game), as Band Hero's LightShow_DisableToneMap puts
// it back before a zone goes (called by our Zones_PakMan_DeInit).
script imported_reset_tone_map
if ViewportExists id = <viewport>
    if ScreenFX_FXInstanceExists viewport = <viewport> name = Tone_Map
        ApplyVenueToneMap_Default viewport = <viewport>
    endif
endif
endscript

// A camera request in an imported venue (called by our CameraCuts_SetArrayPrefix with its prefix, type and name;
// returns them): the venue's own cameras only (local_docs/107).
//   - imported_venue_own_cameras: a member's mocap cameras (the _c01 / _c02 of whatever the member plays), made for
//     their own game's stage, become the venue's shots (the member's close-up or stage shot at random). Not in GH5's
//     and Band Hero's venues (imported_venue_member_camera_zones), whose own games play these cameras there with the
//     same loops: replacing them took a fifth of their songs' shots away (7 Things; local_docs/183). There only a
//     capture member's camera its clip has no anim for is replaced, as in WoR's own venues. Only the
//     song's own camera notes: during a transition (Transition_Play's current_playing_transition, none in a song) the
//     game's cameras stay (local_docs/107). Not the moments (a clip's own cameras, Moment01-10, which only a clip
//     played in this song makes valid: Bohemian Rhapsody's, Kung Fu Fighting's; local_docs/130), nor an imported
//     song's motion capture cameras (imported_camera_is_capture: the members a capture clip of the song filled, GH Van
//     Halen's and GH Metallica's), which go to the venue's own camera of that name (local_docs/107 section 5).
//   - An array the venue lacks becomes its nearest own array and shot (the game took WoR's default_<prefix>);
//     Cameras_NonStandardCloseups (a member at another instrument) stays WoR's, as in WoR's own venues.
//   - A name the array lacks: a camera of that type, else the nearest shot.
//   - A type the array lacks: a camera of that name (the stage shots, which the other games name and WoR asks by type;
//     its own type when it has one, so the game picks among them), else the next nearer type, else any of the array
//     (the game took the array's first camera).
script imported_camera_request
if NOT GetPakManCurrentName struct{map=zones}
    return
endif
FormatText checksumname = imported_zone "%s" s = <pakname>
if NOT StructureContains structure = $imported_venue_zones <imported_zone>
    // WoR's own venues (local_docs/164): a capture member's mocap camera its clip has no anim for goes to the
    // member's own close-up or stage shot.
    if imported_camera_without_capture name = <name>
        GetRandomValue name = imported_pick integer a = 0 b = 1
        if ( ( <name> = Bassist_Mocap01 ) OR ( <name> = Bassist_Mocap02 ) )
            if ( <imported_pick> = 0 )
                return prefix = "cameras_bassist" type = bassist_closeup name = none
            endif
            return prefix = "cameras_bassist" type = none name = bassist_stage
        endif
        imported_member = guitarist
        if ( ( <name> = Singer_Mocap01 ) OR ( <name> = Singer_Mocap02 ) )
            imported_member = singer
        endif
        imported_camera_member_shot member = <imported_member> pick = <imported_pick>
        return prefix = <imported_prefix> type = <imported_type> name = none
    endif
    return
endif
imported_prefix = <prefix>
imported_type = <type>
imported_name = <name>
FormatText checksumname = imported_key "%p" p = <imported_prefix>
if ( <imported_key> = cameras_nonstandardcloseups )
    return
endif
imported_song_cameras = 0
if ( $imported_venue_own_cameras = 1 )
    if ( $current_playing_transition = none )
        imported_song_cameras = 1
    endif
endif
if ( <imported_key> = cameras_moments )
    imported_song_cameras = 0
endif
if ( <imported_song_cameras> = 1 )
    if imported_camera_is_capture name = <imported_name>
        imported_song_cameras = 0
    elseif StructureContains structure = $imported_venue_member_camera_zones <imported_zone>
        if NOT imported_camera_without_capture name = <imported_name>
            imported_song_cameras = 0
        endif
    endif
endif
if ( <imported_song_cameras> = 1 )
    imported_member = none
    if ( ( <imported_name> = Guitarist_Mocap01 ) OR ( <imported_name> = Guitarist_Mocap02 ) )
        imported_member = guitarist
    elseif ( ( <imported_name> = Singer_Mocap01 ) OR ( <imported_name> = Singer_Mocap02 ) )
        imported_member = singer
    elseif ( ( <imported_name> = Bassist_Mocap01 ) OR ( <imported_name> = Bassist_Mocap02 ) )
        imported_member = bassist
    elseif ( ( <imported_name> = Drummer_Mocap01 ) OR ( <imported_name> = Drummer_Mocap02 ) )
        imported_member = drummer
    endif
    if NOT ( <imported_member> = none )
        GetRandomValue name = imported_pick integer a = 0 b = 1
        imported_camera_member_shot member = <imported_member> pick = <imported_pick>
        imported_name = none
    endif
endif
FormatText checksumname = imported_array "%s_%p" s = <pakname> p = <imported_prefix>
if NOT GlobalExists name = <imported_array> type = array
    FormatText checksumname = imported_key "%p" p = <imported_prefix>
    imported_camera_missing_array key = <imported_key>
    FormatText checksumname = imported_array "%s_%p" s = <pakname> p = <imported_prefix>
    if NOT GlobalExists name = <imported_array> type = array
        return
    endif
endif
if NOT ( <imported_name> = none )
    imported_camera_has imported_array = <imported_array> imported_has_name = <imported_name>
    if ( <found> = 0 )
        imported_camera_has imported_array = <imported_array> imported_has_type = <imported_name>
        if ( <found> = 1 )
            imported_type = <imported_name>
            imported_name = none
        else
            imported_camera_missing_name missing = <imported_name>
            FormatText checksumname = imported_array "%s_%p" s = <pakname> p = <imported_prefix>
        endif
    endif
endif
if NOT ( <imported_type> = none )
    begin
        imported_camera_has imported_array = <imported_array> imported_has_type = <imported_type>
        if ( <found> = 1 )
            break
        endif
        imported_camera_has imported_array = <imported_array> imported_has_name = <imported_type>
        if ( <found> = 1 )
            if ( <own_type> = none )
                imported_name = <imported_type>
                imported_type = none
            else
                imported_type = <own_type>
            endif
            break
        endif
        imported_camera_nearer_type nearer = <imported_type>
        if ( <imported_type> = none )
            break
        endif
    repeat 4
endif
return prefix = <imported_prefix> type = <imported_type> name = <imported_name>
endscript

// found = 1 when the zone's array <imported_array> has a camera of the type <imported_has_type> (or the name
// <imported_has_name>); own_type: that camera's type (none without one).
script imported_camera_has
GetArraySize $ <imported_array>
imported_count = <array_size>
if ( <imported_count> > 0 )
    imported_i = 0
    begin
        imported_cam = ( $ <imported_array> [ <imported_i> ] )
        imported_cam_type = none
        if StructureContains structure = <imported_cam> type
            imported_cam_type = ( <imported_cam> . type )
        endif
        if GotParam struct{imported_has_type}
            if ( <imported_cam_type> = <imported_has_type> )
                return found = 1 own_type = <imported_cam_type>
            endif
        else
            if StructureContains structure = <imported_cam> name
                if ( ( <imported_cam> . name ) = <imported_has_name> )
                    return found = 1 own_type = <imported_cam_type>
                endif
            endif
        endif
        imported_i = ( <imported_i> + 1 )
    repeat <imported_count>
endif
return found = 0 own_type = none
endscript

// true when a camera request (name) is an imported song's motion capture's (local_docs/107 section 5): a member's
// mocap camera (its anim's _c01 / _c02) of a member that a capture clip of the current song filled
// (imported_mark_capture_clip, kSongScripts), when that clip's anim has that camera (local_docs/164). The moments are
// never replaced (local_docs/130).
script imported_camera_is_capture
imported_member_index = 4
if ( ( <name> = Guitarist_Mocap01 ) OR ( <name> = Guitarist_Mocap02 ) )
    imported_member_index = 0
elseif ( ( <name> = Bassist_Mocap01 ) OR ( <name> = Bassist_Mocap02 ) )
    imported_member_index = 1
elseif ( ( <name> = Singer_Mocap01 ) OR ( <name> = Singer_Mocap02 ) )
    imported_member_index = 2
elseif ( ( <name> = Drummer_Mocap01 ) OR ( <name> = Drummer_Mocap02 ) )
    imported_member_index = 3
endif
if ( <imported_member_index> = 4 )
    return struct{false}
endif
Playlist_GetCurrentSong
imported_song = <current_song>
if NOT ( $imported_capture_song = <imported_song> )
    return struct{false}
endif
imported_mark = ( $imported_capture_members [ <imported_member_index> ] )
if ( <imported_mark> = 1 )
    return struct{true}
endif
if ( <imported_mark> = 7 )
    return struct{true}
endif
if ( ( <name> = Guitarist_Mocap01 ) OR ( <name> = Bassist_Mocap01 ) OR ( <name> = Singer_Mocap01 ) )
    if ( <imported_mark> = 5 )
        return struct{true}
    endif
elseif ( ( <name> = Guitarist_Mocap02 ) OR ( <name> = Bassist_Mocap02 ) OR ( <name> = Singer_Mocap02 ) )
    if ( <imported_mark> = 6 )
        return struct{true}
    endif
endif
return struct{false}
endscript

// A capture member's mocap camera (name) its clip has no anim for (local_docs/164): marks 4-6. WoR's own venues
// (imported_camera_request) then give the member's own shot, as the imported venues do.
script imported_camera_without_capture
imported_member_index = 4
if ( ( <name> = Guitarist_Mocap01 ) OR ( <name> = Guitarist_Mocap02 ) )
    imported_member_index = 0
elseif ( ( <name> = Bassist_Mocap01 ) OR ( <name> = Bassist_Mocap02 ) )
    imported_member_index = 1
elseif ( ( <name> = Singer_Mocap01 ) OR ( <name> = Singer_Mocap02 ) )
    imported_member_index = 2
endif
if ( <imported_member_index> = 4 )
    return struct{false}
endif
Playlist_GetCurrentSong
imported_song = <current_song>
if NOT ( $imported_capture_song = <imported_song> )
    return struct{false}
endif
imported_mark = ( $imported_capture_members [ <imported_member_index> ] )
if ( <imported_mark> < 4 )
    return struct{false}
endif
if imported_camera_is_capture name = <name>
    return struct{false}
endif
return struct{true}
endscript

// A member's own close-up (pick 0) or stage shot (pick 1), for a song's mocap camera.
script imported_camera_member_shot
if ( <member> = guitarist )
    if ( <pick> = 0 )
        return imported_prefix = "cameras_guitarist" imported_type = guitarist_closeup
    endif
    return imported_prefix = "cameras_guitarist" imported_type = guitarist_stage
elseif ( <member> = singer )
    if ( <pick> = 0 )
        return imported_prefix = "cameras_singer" imported_type = singer_closeup
    endif
    return imported_prefix = "cameras_singer" imported_type = singer_stage
elseif ( <member> = bassist )
    if ( <pick> = 0 )
        return imported_prefix = "cameras_bassist" imported_type = bassist_closeup
    endif
    return imported_prefix = "cameras_bassist" imported_type = bassist_stage
endif
if ( <pick> = 0 )
    return imported_prefix = "cameras_drummer" imported_type = drummer_closeup
endif
return imported_prefix = "cameras_drummer" imported_type = drummer_stage
endscript

// The venue's nearest array and shot for one it lacks (key: the array's prefix as a key): WoR's across-stage shots
// (a telephoto from the guitarist's / singer's side) as the member's stage shot, its vertical moves in front of and
// behind the stage and the outro's no_flyby as the venue's long and stage shots, any other its main array.
script imported_camera_missing_array
if ( <key> = cameras_g_across_stage )
    return imported_prefix = "cameras_guitarist" imported_type = guitarist_stage imported_name = none
elseif ( <key> = cameras_s_across_stage )
    return imported_prefix = "cameras_singer" imported_type = singer_stage imported_name = none
elseif ( ( <key> = cameras_verts_front ) OR ( <key> = cameras_no_flyby ) )
    return imported_prefix = "cameras" imported_type = longshot imported_name = none
elseif ( <key> = cameras_verts_rear )
    return imported_prefix = "cameras" imported_type = generic_stage_shot imported_name = none
endif
return imported_prefix = "cameras" imported_type = none imported_name = none
endscript

// The nearest shot for a camera name the array lacks (missing): WoR's pan to the guitarist's face as his close-up, a
// vocal or bass solo shot as the singer's or bassist's close-up, the bassist's stage shot as his close-up; any other
// as any camera of the array.
script imported_camera_missing_name
if ( <missing> = Guitar_Face_Pan )
    return imported_prefix = "cameras_guitarist" imported_type = guitarist_closeup imported_name = none
elseif ( <missing> = solo_vocal )
    return imported_prefix = "cameras_singer" imported_type = singer_closeup imported_name = none
elseif ( <missing> = solo_bass )
    return imported_prefix = "cameras_bassist" imported_type = bassist_closeup imported_name = none
elseif ( <missing> = bassist_stage )
    return imported_prefix = "cameras_bassist" imported_type = bassist_closeup imported_name = none
endif
return imported_type = none imported_name = none
endscript

// The next nearer type for one the array answers neither by type nor by name (nearer): WoR's vertical, motion and
// across-stage shots of a member as the member's stage shot, a stage shot as the close-up; none at the end (any
// camera of the array).
script imported_camera_nearer_type
if ( <nearer> = Guitarist_vert )
    return imported_type = guitarist_stage
elseif ( <nearer> = Singer_vert )
    return imported_type = singer_stage
elseif ( <nearer> = Bassist_vert )
    return imported_type = bassist_stage
elseif ( ( <nearer> = Drummer_vert ) OR ( <nearer> = Drummer_Motion ) OR ( <nearer> = D_across_stage_S ) OR ( <nearer> = D_across_stage_G ) )
    return imported_type = drummer_stage
elseif ( <nearer> = guitarist_stage )
    return imported_type = guitarist_closeup
elseif ( <nearer> = singer_stage )
    return imported_type = singer_closeup
elseif ( <nearer> = bassist_stage )
    return imported_type = bassist_closeup
elseif ( <nearer> = drummer_stage )
    return imported_type = drummer_closeup
endif
return imported_type = none
endscript

// Party Play's venue menu by game (local_docs/191): its pause menu's Venue lists "GH WoR" and the games with imported
// venues, as the lobby's (imported_build_venue_games), each a level of its own. Two states of ours in the game's
// freeplay_menu_states (generate_entries_script, as its venue state); our push keeps the game's index in the player's
// menu stack (tags of the player's highway HUD, freeplay_get_menu_state_stack), so each player has their own.

// The games level (our freeplay_pause_generate_entries_venue): the current venue's game focused.
script ghwor_freeplay_venue_games
RequireParams struct{[n:player],all}
current_venue = ( $current_level )
games = ( ( $imported_venue_menu ) . games )
array = [ ]
AddArrayElement {
    array = <array>
    element = {
        text = ( ( $imported_venue_menu ) . wor_text )
        scr = ghwor_freeplay_venue_push
        params = { state = ghwor_venue_wor game_index = -1 }
    }
}
focus = 0
GetArraySize <games>
num_games = <array_size>
i = 0
begin
    game = ( <games> [ <i> ] )
    if imported_venue_in_game game = <game> venue = <current_venue>
        focus = ( <i> + 1 )
    endif
    AddArrayElement {
        array = <array>
        element = {
            text = ( <game> . text )
            scr = ghwor_freeplay_venue_push
            params = { state = ghwor_venue_list game_index = <i> }
        }
    }
    i = ( <i> + 1 )
repeat <num_games>
return menu_focus_idx = <focus> menu_entries = <array>
endscript

// freeplay_menu_push, the game's index kept in the new entry of the stack (four entries: base, options, venue, a game).
script ghwor_freeplay_venue_push
RequireParams struct{[n:player,state,game_index],all}
if NOT StructureContains structure = $freeplay_menu_states ghwor_venue_list
    states = ( $freeplay_menu_states )
    AddParam structure_name = states name = ghwor_venue_wor value = { generate_entries_script = ghwor_freeplay_venue_wor }
    AddParam structure_name = states name = ghwor_venue_list value = { generate_entries_script = ghwor_freeplay_venue_list }
    Change freeplay_menu_states = <states>
endif
freeplay_get_menu_state_stack player = <player>
GetArraySize <freeplay_menu_state_stack>
if ( <freeplay_menu_state_stack_top> >= <array_size> )
    return
endif
destroy_freeplay_menu player = <player>
if GotParam struct{focus_idx}
    current_state = ( <freeplay_menu_state_stack> [ ( <freeplay_menu_state_stack_top> - 1 ) ] . state )
    SetArrayElement ArrayName = freeplay_menu_state_stack index = ( <freeplay_menu_state_stack_top> - 1 ) newvalue = { state = <current_state> focus_idx = <focus_idx> }
endif
SetArrayElement ArrayName = freeplay_menu_state_stack index = <freeplay_menu_state_stack_top> newvalue = { state = <state> game_index = <game_index> }
freeplay_menu_state_stack_top = ( <freeplay_menu_state_stack_top> + 1 )
freeplay_set_menu_state_stack player = <player> {
    freeplay_menu_state_stack = <freeplay_menu_state_stack>
    freeplay_menu_state_stack_top = <freeplay_menu_state_stack_top>
}
create_freeplay_menu player = <player> menu_state = <state>
endscript

// "GH WoR": the game's own list (its venues unlocked and switched on).
script ghwor_freeplay_venue_wor
RequireParams struct{[n:player],all}
freeplay_pause_generate_entries_venue player = <player> wor_list
return menu_focus_idx = <menu_focus_idx> menu_entries = <menu_entries>
endscript

// A game's venues; choosing one is the game's own change (freeplay_change_venue: the song again in that venue).
script ghwor_freeplay_venue_list
RequireParams struct{[n:player],all}
freeplay_get_menu_state_stack player = <player>
game_index = ( ( <freeplay_menu_state_stack> [ ( <freeplay_menu_state_stack_top> - 1 ) ] ) . game_index )
games = ( ( $imported_venue_menu ) . games )
venues = ( ( <games> [ <game_index> ] ) . venues )
current_venue = ( $current_level )
focus = 0
array = [ ]
GetArraySize <venues>
num_venues = <array_size>
i = 0
begin
    venue = ( <venues> [ <i> ] )
    venue_id = ( <venue> . id )
    if ( <venue_id> = <current_venue> )
        focus = <i>
    endif
    venue_text = ( <venue> . text )
    // An encore entry (local_docs/110): "<title> (Encore)", as in the lobby.
    if StructureContains structure = <venue> encore
        FormatText textname = venue_text qs"%a %b" a = <venue_text> b = "(Encore)"
    endif
    AddArrayElement {
        array = <array>
        element = {
            text = <venue_text>
            scr = freeplay_change_venue
            params = { zone = <venue_id> }
        }
    }
    i = ( <i> + 1 )
repeat <num_venues>
return menu_focus_idx = <focus> menu_entries = <array>
endscript
)qb";

// Online play's (loaded with or without anything imported).
constexpr std::string_view kMenuScripts = R"qb(
// The hit window's band (src/hit_window_band.cpp, which finds the strips by their names and places them): 24 flat white
// sprites in a guitar's or bass's gem container, over the highway's picture (z 0.1) and under the beat lines and notes.
script ghwor_hit_window_make
if PlayerInfoEquals <player> part = drum
    return
endif
<i> = 0
begin
    FormatText checksumname = strip "ghwor_hit_windowp%p_%i" p = <player> i = <i> AddToStringLookup = true
    CreateScreenElement {
        type = SpriteElement
        id = <strip>
        parent = <parent>
        texture = white
        rgba = [ 255 255 255 255 ]
        dims = (100.0,10.0)
        pos = (0.0,0.0)
        just = [ center top ]
        z_priority = 0.2
        alpha = 0.0
    }
    <i> = ( <i> + 1 )
repeat 24
endscript

// The in-game menu (src/ingame_menu.cpp, local_docs/155). Spawned by the pause (ui_create_pausemenu): while the pause
// shows, its menu, its black curtain and the buttons' helpers are hidden when the C++ sets $ghwor_menu_hide to 1 (the
// panel opened) and shown again at 0, so the frozen highway is seen behind the panel. Runs while the game is paused.
script ghwor_menu_pause_watch
SetSpawnInstanceLimits struct{max=1,management=ignore_spawn_request}
setscriptcannotpause
<hidden> = 0
<seen> = 0
<waited> = 0
begin
    if ScreenElementExists struct{id=pause_menu_desc_id}
        <seen> = 1
        Change ghwor_menu_paused = 1
        if NOT ( $ghwor_menu_hide = <hidden> )
            <hidden> = ( $ghwor_menu_hide )
            if ( <hidden> = 1 )
                <alpha> = 0.0
                <curtain> = 0.0
            else
                <alpha> = 1.0
                <curtain> = ( $g_pause_curtain_max_alpha )
            endif
            pause_menu_desc_id : SE_SetProps alpha = <alpha>
            if ScreenElementExists struct{id=pause_curtain}
                pause_curtain : SE_SetProps alpha = <curtain>
            endif
            if ScreenElementExists struct{id=user_control_container}
                user_control_container : SE_SetProps alpha = <alpha>
            endif
        endif
    else
        if ( <seen> = 1 )
            Change ghwor_menu_paused = 0
            break
        endif
        <waited> = ( <waited> + 1 )
        if ( <waited> > 300 )
            break
        endif
    endif
    // An action the panel asks for (src/ingame_menu.cpp): 1 the highways reshaped with the values changed, 2
    // the lyrics' size, 3 the highways' color only.
    if NOT ( $ghwor_menu_action = 0 )
        <action> = ( $ghwor_menu_action )
        Change ghwor_menu_action = 0
        if ( <action> = 1 )
            ghwor_menu_reshape_highways
        endif
        if ( <action> = 3 )
            // The look only (style, opacity): each highway's color set again from highway_normal (Star Power's
            // while it is on), as GuitarEvent_StarPowerOff and highway_pulse_black do.
            <color_player> = 1
            begin
                FormatText checksumname = highway_sprite "Highway_2Dp%p" p = <color_player> AddToStringLookup = true
                if ScreenElementExists id = <highway_sprite>
                    if PlayerInfoEquals <color_player> star_power_used = 1
                        SetScreenElementProps id = <highway_sprite> rgba = ( $highway_starpower )
                    else
                        SetScreenElementProps id = <highway_sprite> rgba = ( $highway_normal )
                    endif
                endif
                <color_player> = ( <color_player> + 1 )
            repeat 4
        endif
        if ( <action> = 2 )
            // The lyrics' size (src/lyrics.cpp's SizeProps, written by the C++).
            <lyrics_id> = ( $ghwor_lyrics_highway_id )
            if ScreenElementExists id = <lyrics_id>
                <lyrics_pos> = ( ( (1.0,0.0) * $ghwor_menu_lyrics_x ) + ( (0.0,1.0) * $ghwor_menu_lyrics_y ) )
                <lyrics_id> : SE_SetProps pos = <lyrics_pos> scale = ( $ghwor_menu_lyrics_scale )
            endif
        endif
    endif
    wait struct{1,frame}
repeat
endscript

// Every player's highway reshaped in place from the globals as they are now (highway_guitar1, the projection, the
// times), nothing destroyed: the HUD's widgets, the gems on the highway and the meters stay as they are. The game's own
// pieces for it: generate_pos_table (the shape's table, the buttons' data, the fade, the C's rows), init_morph_targets
// (made once a session by the first highway_scale_manager) and update_highway_scale (the sprite's place, the fretbars,
// the sidebars' containers, the nowbar, the gem container, the meters, the whammy, the rails, the fade point), as
// Party Play's highways change when a player comes in; then what setup_highway sets only when it makes an element (the
// sprite's width, the fade, the sidebars' sprites, the buttons, their strings and glows, the prepass), and the times
// (morph_scroll_speed: scroll_time, the texture's speed, the gems' places). local_docs/155.
script ghwor_menu_reshape_highways
<player> = 1
begin
    FormatText checksumname = container "highway_containerp%p" p = <player>
    if ScreenElementExists id = <container>
        generate_pos_table player = <player>
    endif
    <player> = ( <player> + 1 )
repeat 4
init_morph_targets
<player> = 1
begin
    FormatText checksumname = container "highway_containerp%p" p = <player>
    if ScreenElementExists id = <container>
        ghwor_menu_reshape_highway player = <player> container = <container>
    endif
    <player> = ( <player> + 1 )
repeat 4
endscript

// ButtonCheckerInit of a script of its own: the player's button checker reads the buttons' places again (its
// sub_82187930, from button_up_models; ButtonCheckerPerFrame puts the heads, necks and lips there every frame), the
// state it keeps for its script made in this one, not in the song's button_checker.
script ghwor_menu_button_checker_init
ButtonCheckerInit player = <player>
endscript

script ghwor_menu_reshape_highway
GetPlayerInfo <player> difficulty
GetPlayerInfo <player> part
get_num_non_vocals_players_onscreen
get_non_vocalist_player_number player = <player>
get_highway_pos_and_scale num_non_vocals_players = <num_non_vocals_players> non_vocalist_player = <non_vocalist_player> player = <player>
pos_table = ( $highway_pos_table [ ( <player> -1 ) ] )
// The two rows of the chart the highway lies between, as highway_scale_manager works them out.
eof0 = ( ( ( $highway_scale_chart ) [ 0 ] ) . extra_offset_factor )
eof1 = ( ( ( $highway_scale_chart ) [ 1 ] ) . extra_offset_factor )
eof2 = ( ( ( $highway_scale_chart ) [ 2 ] ) . extra_offset_factor )
eof3 = ( ( ( $highway_scale_chart ) [ 3 ] ) . extra_offset_factor )
morph0 = 0
morph1 = 1
morph_eof0 = <eof0>
morph_eof1 = <eof1>
if ( <extra_offset_factor> <= <eof1> )
    if ( <extra_offset_factor> <= <eof2> )
        <morph0> = 2
        <morph1> = 3
        <morph_eof0> = <eof2>
        <morph_eof1> = <eof3>
    else
        <morph0> = 1
        <morph1> = 2
        <morph_eof0> = <eof1>
        <morph_eof1> = <eof2>
    endif
endif
morph_lerp = ( ( <extra_offset_factor> - <morph_eof0> ) / ( <morph_eof1> - <morph_eof0> ) )
// The highway's sprite: its width (its place and scale update_highway_scale sets), and the fade.
FormatText checksumname = highway_name "Highway_2Dp%p" p = <player> AddToStringLookup = true
hdims = ( ( <pos_table> . highway_top_width ) * (1.0,0.0) )
if ScreenElementExists id = <highway_name>
    SetScreenElementProps id = <highway_name> dims = <hdims>
endif
fe = ( ( <pos_table> . highway_playline ) - ( ( <pos_table> . highway_height ) * <hw_y_scale> ) )
fs = ( <fe> + ( ( <pos_table> . highway_fade ) * <hw_y_scale> ) )
Set2DHighwayFade start = <fs> end = <fe> id = <highway_name> player = <player>
SetProjectSpecificSpriteParams highwaystartfade = <fs> highwayendfade = <fe> player = <player>
sethighwayfadeparams topfade = <fe> bottomfade = <fs> player = <player>
// The sidebars' sprites.
scale = ( ( ( <pos_table> . sidebar_x_scale ) * (2.0,0.0) ) + ( ( <pos_table> . sidebar_y_scale ) * (0.0,1.0) ) )
rscale = ( ( ( 0 - ( <pos_table> . sidebar_x_scale ) ) * (2.0,0.0) ) + ( ( <pos_table> . sidebar_y_scale ) * (0.0,1.0) ) )
NSGscale = ( ( ( <pos_table> . sidebar_x_scale ) * (2.0,0.0) ) + ( ( <pos_table> . sidebar_y_scale ) * (0.0,4.0) ) )
NGSrscale = ( ( ( 0 - ( <pos_table> . sidebar_x_scale ) ) * (2.0,0.0) ) + ( ( <pos_table> . sidebar_y_scale ) * (0.0,4.0) ) )
FormatText checksumname = name "Sidebar_NSGLOW_leftp%p" p = <player>
if ScreenElementExists id = <name>
    SetScreenElementProps id = <name> scale = <NSGscale>
endif
FormatText checksumname = name "sidebar_leftp%p" p = <player>
if ScreenElementExists id = <name>
    SetScreenElementProps id = <name> scale = <scale>
    Set2DHighwayFade start = <fs> end = <fe> id = <name> player = <player>
endif
FormatText checksumname = name "Sidebar_NSGLOW_rightp%p" p = <player>
if ScreenElementExists id = <name>
    SetScreenElementProps id = <name> scale = <NGSrscale>
endif
FormatText checksumname = name "sidebar_rightp%p" p = <player>
if ScreenElementExists id = <name>
    SetScreenElementProps id = <name> scale = <rscale>
    Set2DHighwayFade start = <fs> end = <fe> id = <name> player = <player>
endif
// The prepass (the venue's cut-out under the highway).
FormatText checksumname = name "prepass_spritep%p" p = <player>
if ScreenElementExists id = <name>
    hpos = ( ( 0.0 - ( ( <pos_table> . highway_top_width ) / 2.0 ) ) * (1.0,0.0) )
    SetScreenElementProps id = <name> pos = <hpos> dims = <hdims>
endif
ghwor_menu_reshape_buttons player = <player> part = <part> pos_table = <pos_table>
// The C's copies of the lanes: the gems' (SetGemConstants: each color's start, end and angle, from button_models, the
// shape's table and destroy_time) and the button checker's (the buttons' places it animates every frame).
SetGemConstants player = <player>
if NOT ( <part> = vocals )
    SpawnScriptNow ghwor_menu_button_checker_init params = { player = <player> }
endif
// Everything placed for the new shape, the container's tags with it (highway_scale_manager reads them).
update_highway_scale {
    player = <player>
    x_scale_factor = <hw_x_scale>
    y_scale_factor = <hw_y_scale>
    extra_offset_factor = <extra_offset_factor>
    heightoffsetfactor = ( <pos_table> . perspectivefact )
    heightoffsetexp = ( <pos_table> . perspectiveexp )
    lerping_factor = 1.0
    target_player_morph0 = <morph0>
    target_player_morph1 = <morph1>
    target_player_morph_lerp_val = <morph_lerp>
}
<container> : SetTags {
    start_extra_offset_factor = <extra_offset_factor>
    dest_extra_offset_factor = <extra_offset_factor>
    curr_extra_offset_factor = <extra_offset_factor>
    start_x_scale = <hw_x_scale>
    dest_x_scale = <hw_x_scale>
    curr_x_scale = <hw_x_scale>
    start_y_scale = <hw_y_scale>
    dest_y_scale = <hw_y_scale>
    curr_y_scale = <hw_y_scale>
    start_heightoffsetfactor = ( <pos_table> . perspectivefact )
    dest_heightoffsetfactor = ( <pos_table> . perspectivefact )
    curr_heightoffsetfactor = ( <pos_table> . perspectivefact )
    start_heightoffsetexp = ( <pos_table> . perspectiveexp )
    dest_heightoffsetexp = ( <pos_table> . perspectiveexp )
    curr_heightoffsetexp = ( <pos_table> . perspectiveexp )
    lerping_factor = 1.0
}
// The times: scroll_time, the texture's speed and the gems' places (on the new lanes).
morph_scroll_speed player = <player> difficulty = <difficulty> blend_time = 0
updategempositions player = <player>
GetPlayerInfo <player> band_member
if ( ( <band_member> = drummer ) OR ( <band_member> = drummer2 ) )
    GetPlayerInfo <player> scroll_time
    highway_speed = ( 0.0 - ( ( <pos_table> . ghighwaytiling ) / ( <scroll_time> - $destroy_time ) ) )
    if ( <band_member> = drummer )
        SetMaterialProperty mat = "Mat_Drum_Fill" prop = "m_velocityV" x = <highway_speed> y = 0.0 z = 0.0 w = 0.0
    else
        SetMaterialProperty mat = "Mat_Drum_Fill2" prop = "m_velocityV" x = <highway_speed> y = 0.0 z = 0.0 w = 0.0
    endif
endif
endscript

// The buttons at the strike line, their strings and touch glows, and the nowbar's glow, placed as
// setup_button_up_models places them when it makes them (from the button data generate_pos_table set).
script ghwor_menu_reshape_buttons
now_scale = ( ( ( <pos_table> . nowbar_scale_x ) * (1.0,0.0) ) + ( ( <pos_table> . nowbar_scale_y ) * (0.0,1.0) ) )
get_num_non_vocals_players_onscreen
FormatText checksumname = nowbar_glow_name "nowbar_glowp%p" p = <player>
if ScreenElementExists id = <nowbar_glow_name>
    if ( <num_non_vocals_players> = 1 )
        nowbar_glow_scale = ( <now_scale> * $nowbar_glow_scale1 )
    elseif ( <num_non_vocals_players> = 2 )
        nowbar_glow_scale = ( <now_scale> * $nowbar_glow_scale2 )
    else
        nowbar_glow_scale = ( <now_scale> * $nowbar_glow_scale3 )
    endif
    SetScreenElementProps id = <nowbar_glow_name> pos = ( $nowbar_glow_pos ) scale = <nowbar_glow_scale>
endif
string_scale = ( ( ( <pos_table> . string_scale_x ) * (1.0,0.0) ) + ( ( <pos_table> . string_scale_y ) * (0.0,1.0) ) )
tg_x_scale = ( ( <string_scale> [ 0 ] ) * 3.0 )
tg_y_scale = ( ( <string_scale> [ 1 ] ) * 2.5 )
touch_glow_scale = ( ( <tg_x_scale> * (1.0,0.0) ) + ( <tg_y_scale> * (0.0,1.0) ) )
if NOT PlayerInfoEquals <player> part = drum
    props = $touch_glow_props
else
    if UseFourLaneHighway player = <player>
        props = $touch_glow_props_rb_drum
    else
        props = $touch_glow_props_drum
    endif
endif
GetArraySize struct{$gem_colors}
array_count = 0
begin
    color = ( $gem_colors [ <array_count> ] )
    if StructureContains structure = ( ( $button_up_models [ ( <player> -1 ) ] ) . <color> ) name = name
        <pos2d> = ( ( $button_up_models [ ( <player> -1 ) ] ) . <color> . pos_2d )
        <playline_scale> = <now_scale>
        if NOT ( <part> = drum )
            if PlayerInfoEquals <player> lefthanded_button_ups = 1
                <pos2d> = ( ( $button_up_models [ ( <player> -1 ) ] ) . <color> . left_pos_2d )
                <playline_scale> = ( ( ( 0 - <now_scale> . (1.0,0.0) ) * (1.0,0.0) ) + ( <now_scale> . (0.0,1.0) * (0.0,1.0) ) )
            endif
            <flip_scale> = ( ( $button_up_models [ ( <player> -1 ) ] ) . <color> . scale )
        else
            if UseFourLaneHighway player = <player>
                <flip_scale> = ( ( $button_up_models [ ( <player> -1 ) ] ) . <color> . scale_4d )
            else
                <flip_scale> = ( ( $button_up_models [ ( <player> -1 ) ] ) . <color> . scale_5d )
            endif
        endif
        <playline_scale> = ( ( ( <playline_scale> . (1.0,0.0) * <flip_scale> ) * (1.0,0.0) ) + ( <playline_scale> . (0.0,1.0) * (0.0,1.0) ) )
        <color_string> = ( ( $button_up_models [ ( <player> -1 ) ] ) . <color> . name_string )
        FormatText checksumname = name_lip "%s_lipp%p" s = <color_string> p = <player>
        FormatText checksumname = name_mid "%s_midp%p" s = <color_string> p = <player>
        FormatText checksumname = name_neck "%s_neckp%p" s = <color_string> p = <player>
        FormatText checksumname = name_head "%s_headp%p" s = <color_string> p = <player>
        FormatText checksumname = name_string "%s_stringp%p" s = <color_string> p = <player>
        FormatText checksumname = name_touch_glow "%s_touch_glowp%p" s = <color_string> p = <player>
        if ScreenElementExists id = <name_lip>
            SetScreenElementProps id = <name_lip> pos = <pos2d> scale = <playline_scale>
        endif
        if ScreenElementExists id = <name_mid>
            SetScreenElementProps id = <name_mid> pos = <pos2d> scale = <playline_scale>
        endif
        if ScreenElementExists id = <name_head>
            SetScreenElementProps id = <name_head> pos = <pos2d> scale = <playline_scale>
        endif
        if ScreenElementExists id = <name_neck>
            neck_pos = ( <pos2d> - ( $neck_lip_base * (0.0,1.0) ) )
            neck_scale = ( ( ( <playline_scale> . (1.0,0.0) ) * (1.0,0.0) ) + ( ( $neck_lip_add / $neck_sprite_size ) * (0.0,1.0) ) )
            SetScreenElementProps id = <name_neck> pos = <neck_pos> scale = <neck_scale>
        endif
        if ScreenElementExists id = <name_string>
            SetScreenElementProps {
                id = <name_string>
                pos = ( ( $button_up_models [ ( <player> -1 ) ] ) . <color> . pos_2d )
                scale = <string_scale>
                rot_angle = ( ( $button_models [ ( <player> -1 ) ] ) . <color> . Angle )
            }
        endif
        if ScreenElementExists id = <name_touch_glow>
            SetScreenElementProps {
                id = <name_touch_glow>
                pos = ( ( $button_up_models [ ( <player> -1 ) ] ) . <color> . pos_2d )
                scale = <touch_glow_scale>
                rot_angle = ( ( ( $button_models [ ( <player> -1 ) ] ) . <color> . Angle ) + ( <props> [ <array_count> ] . rot_offset ) )
            }
        endif
    endif
    array_count = ( <array_count> + 1 )
repeat <array_size>
endscript
)qb";

constexpr std::string_view kOnlineScripts = R"qb(
// The host's song list is final and has a song that cannot be played here (src/clonehero_online.cpp calls it in place
// of the list): out of the game as when it ends, with the game's own notice, then the lobby. Going on without the list
// crashed at the load.
script own_songs_leave_game
songlist_end_game struct{is_game_over=1}
endscript

// The lanes of the song about to start, 1 for four (src/drums.cpp reads it), and every drummer's highway asked again at
// once: Party Play drops a drummer whose highway is not the kit's in any frame (freeplay_controller_pulling_observer).
script imported_set_drum_lanes
RequireParams struct{[n:four_lanes],all}
Change imported_song_four_lanes = <four_lanes>
GetNumPlayersInGame
if ( <num_players> > 0 )
    GetFirstPlayer
    begin
        if PlayerInfoEquals <player> part = drum
            GetPlayerInfo <player> four_lane_highway out = lanes_before
            UseFourLaneHighway player = <player> reset
            GetPlayerInfo <player> four_lane_highway out = lanes_now
            if NOT ( <lanes_before> = <lanes_now> )
                imported_remake_highway player = <player>
            endif
        endif
        GetNextPlayer player = <player>
    repeat <num_players>
endif
endscript

// Party Play keeps the highways from a song to the next: a drummer's made again for the new song's lanes, as the game
// makes it when a player changes instrument (freeplay_switch_player_normal_to_normal).
script imported_remake_highway
RequireParams struct{[n:player],all}
if NOT ( $game_mode = freeplay )
    return
endif
FormatText checksumname = name "highway_containerp%p" p = <player>
if NOT ScreenElementExists id = <name>
    return
endif
FormatText checksumname = widget_context "player%i_hud" i = <player>
DetachHudWidget context = <widget_context>
DestroyScreenElement id = <name>
destroy_highway_hud player = <player>
setup_highway player = <player> skip_highway_move = true
endscript

// true when this machine has the CAS part <imported_desc> of <part>. GetActualCASOptionStruct (no_resolve: no alias
// followed) merges the part's struct into our params: a part this machine lacks is GHWoRCasLookupMissHook's stand-in,
// of another desc_id (or nothing, with the imported characters off).
script imported_cas_part_here
RequireParams struct{[n:part,imported_desc],all}
if NOT GetActualCASOptionStruct part = <part> desc_id = <imported_desc> no_resolve dont_assert
    return struct{false}
endif
if GotParam struct{desc_id}
    if NOT ChecksumEquals a = <desc_id> b = <imported_desc>
        return struct{false}
    endif
endif
return struct{true}
endscript

// true when this machine has every CAS part <appearance> names (the parts of master_editable_list).
script imported_appearance_here
RequireParams struct{[n:appearance],all}
GetArraySize ( $master_editable_list )
imported_count = <array_size>
imported_i = 0
begin
    imported_part = ( ( $master_editable_list [ <imported_i> ] ) . part )
    if StructureContains structure = <appearance> <imported_part>
        imported_piece = ( <appearance> . <imported_part> )
        if StructureContains structure = <imported_piece> desc_id
            if NOT imported_cas_part_here part = <imported_part> imported_desc = ( <imported_piece> . desc_id )
                return struct{false}
            endif
        endif
    endif
    imported_i = ( <imported_i> + 1 )
repeat <imported_count>
return struct{true}
endscript
)qb";

// The imported songs (local_docs/108): their folders resolved before the others' (imported_song_manifests, their
// manifests' names, src/imported_characters.cpp makes it; loaded and resolved as Downloads_EnumContent's own loop
// does); and an old-format clip in WoR's format, its animations in the song pak (the drummer left out: WoR's songs
// give the drummer no clip, it plays from the drum notes, and GH Van Halen's community export left it out too).
// The jump menu sorted by source (local_docs/150): the items from $g_songlist_headers.source (src/song_lists.cpp's
// rows among them, imported_list). $ghwor_jump_source -1: the sources, a source followed by lists opening them;
// else that header's lists: up to 50 all of them; more, by their folders ($ghwor_jump_from / _to / _depth the node,
// $ghwor_jump_stack the levels before it for B; a level of more than 50 folders in pages, $ghwor_jump_page).
constexpr std::string_view kSongListScripts = R"qb(
script ghwor_song_lists_menu
RequireParams struct{[n:header_array],all}
GetArraySize <header_array>
num = <array_size>
array = [ ]
if ( $ghwor_jump_source < 0 )
    i = 0
    begin
        h = ( <header_array> [ <i> ] )
        if NOT StructureContains structure = <h> imported_list
            next = ( <i> + 1 )
            if ( <next> < <num> )
                if StructureContains structure = ( <header_array> [ <next> ] ) imported_list
                    h = { <h> ghwor_choose = ghwor_song_lists_open ghwor_params = { ghwor_source = <i> } }
                endif
            endif
            AddArrayElement array = <array> element = <h>
        endif
        i = ( <i> + 1 )
    repeat <num>
    return ghwor_array = <array>
endif
source = ( $ghwor_jump_source )
first = ( <source> + 1 )
count = 0
i = <first>
begin
    if ( <i> >= <num> )
        break
    endif
    if NOT StructureContains structure = ( <header_array> [ <i> ] ) imported_list
        break
    endif
    count = ( <count> + 1 )
    i = ( <i> + 1 )
repeat
source_struct = ( <header_array> [ <source> ] )
FormatText textname = title qs'F1A849D1' s = ( <source_struct> . header_text )
songlist_options : SE_SetProps songlist_options_text_text = <title>
if ( <count> <= 50 )
    i = <first>
    begin
        AddArrayElement array = <array> element = ( <header_array> [ <i> ] )
        i = ( <i> + 1 )
    repeat <count>
    return ghwor_array = <array>
endif
// More than 50: the lists by their folders. The node [from, to) of the header array at depth: its lists grouped by
// their folder at depth + 1 (ghwor_l<depth + 1>); a node of a single folder is entered at once.
from = ( $ghwor_jump_from )
to = ( $ghwor_jump_to )
depth = ( $ghwor_jump_depth )
if ( <from> < 0 )
    from = <first>
    to = ( <first> + <count> )
    depth = 0
endif
begin
    ghwor_song_lists_groups header_array = <header_array> from = <from> to = <to> depth = <depth>
    GetArraySize <groups>
    if ( <array_size> = 1 )
        g = ( <groups> [ 0 ] )
        if ( ( <g> . leaf ) = 1 )
            break
        endif
        from = ( <g> . from )
        to = ( <g> . to )
        depth = ( <depth> + 1 )
    else
        break
    endif
repeat 4
GetArraySize <groups>
num_groups = <array_size>
page = ( $ghwor_jump_page )
if ( <num_groups> > 50 )
    if ( <page> < 0 )
        p = 0
        left = <num_groups>
        begin
            if ( <left> <= 0 )
                break
            endif
            n = <left>
            if ( <n> > 50 )
                n = 50
            endif
            a = ( <p> * 50 )
            b = ( <a> + <n> - 1 )
            FormatText textname = text ( ( $ghwor_song_search_texts ) . range ) a = ( ( <groups> [ <a> ] ) . name ) b = ( ( <groups> [ <b> ] ) . name )
            AddArrayElement array = <array> element = { header = 1 header_text = <text> ghwor_choose = ghwor_song_lists_enter ghwor_params = { from = <from> to = <to> depth = <depth> page = <p> } }
            p = ( <p> + 1 )
            left = ( <left> - 50 )
        repeat
        return ghwor_array = <array>
    endif
    g0 = ( <page> * 50 )
    n = ( <num_groups> - <g0> )
    if ( <n> > 50 )
        n = 50
    endif
else
    g0 = 0
    n = <num_groups>
endif
i = <g0>
begin
    g = ( <groups> [ <i> ] )
    if ( ( <g> . leaf ) = 1 )
        h = ( <header_array> [ ( <g> . from ) ] )
        AddArrayElement array = <array> element = { <h> header_text_override = ( <g> . name ) }
    else
        AddArrayElement array = <array> element = { header = 1 header_text = ( <g> . name ) ghwor_choose = ghwor_song_lists_enter ghwor_params = { from = ( <g> . from ) to = ( <g> . to ) depth = ( <depth> + 1 ) } }
    endif
    i = ( <i> + 1 )
repeat <n>
return ghwor_array = <array>
endscript

// The headers [from, to) grouped by their folder at depth + 1, in their order: {name from to leaf}, leaf = 1 for a
// single list with no folder below (chosen, it jumps).
script ghwor_song_lists_groups
RequireParams struct{[n:header_array,from,to,depth],all}
FormatText checksumname = key "ghwor_l%d" d = ( <depth> + 1 )
FormatText checksumname = deeper "ghwor_l%d" d = ( <depth> + 2 )
groups = [ ]
gfrom = -1
i = <from>
num = ( <to> - <from> )
begin
    h = ( <header_array> [ <i> ] )
    lname = ( <h> . <key> )
    if ( <gfrom> >= 0 )
        if NOT ( <lname> = <gname> )
            AddArrayElement array = <groups> element = { name = <gname> from = <gfrom> to = <i> leaf = <gleaf> }
            groups = <array>
            gfrom = -1
        endif
    endif
    if ( <gfrom> < 0 )
        gfrom = <i>
        gname = <lname>
        gleaf = 1
    endif
    if FastStructureContains structure = <h> name = <deeper>
        gleaf = 0
    endif
    i = ( <i> + 1 )
repeat <num>
if ( <gfrom> >= 0 )
    AddArrayElement array = <groups> element = { name = <gname> from = <gfrom> to = <to> leaf = <gleaf> }
    groups = <array>
endif
return groups = <groups>
endscript

// A source's lists (or a page of them): the same panel made again, B one level up.
script ghwor_song_lists_open
RequireParams struct{[n:ghwor_source],all}
Change ghwor_jump_source = <ghwor_source>
Change ghwor_jump_page = -1
Change ghwor_jump_from = -1
Change ghwor_jump_to = -1
Change ghwor_jump_depth = 0
Change ghwor_jump_stack = [ ]
songlist_options_go_to_menu type = #584CF9E9
songlist_options_vmenu : SE_SetProps event_handlers = [ { pad_back ghwor_song_lists_up } ] replace_handlers
endscript

// A folder of lists (or a page of folders): the panel made again, the level before kept for B.
script ghwor_song_lists_enter
RequireParams struct{[n:from,to,depth],all}
stack = ( $ghwor_jump_stack )
AddArrayElement array = <stack> element = { from = ( $ghwor_jump_from ) to = ( $ghwor_jump_to ) depth = ( $ghwor_jump_depth ) page = ( $ghwor_jump_page ) }
Change ghwor_jump_stack = <array>
Change ghwor_jump_from = <from>
Change ghwor_jump_to = <to>
Change ghwor_jump_depth = <depth>
if GotParam struct{page}
    Change ghwor_jump_page = <page>
else
    Change ghwor_jump_page = -1
endif
songlist_options_go_to_menu type = #584CF9E9
songlist_options_vmenu : SE_SetProps event_handlers = [ { pad_back ghwor_song_lists_up } ] replace_handlers
endscript

// The song list's search (local_docs/150; src/song_search.cpp): blue in Quickplay+ opens the panel of fields, a field
// the keyboard; the text typed filters the list (a condition of ours in its filterspec) when a song matches. Blue with
// a search on takes it out. Its texts: $ghwor_song_search_texts, in the game's language.
script ghwor_song_search_helper
if NOT GotParam struct{mode}
    return
endif
if NOT ( ( <mode> = play_song ) OR ( <mode> = playlist ) )
    return
endif
gamemode_gettype
if NOT ( <type> = quickplay )
    return
endif
texts = ( $ghwor_song_search_texts )
if ( $ghwor_song_search_on = 1 )
    add_user_control_helper text = ( <texts> . clear ) button = blue z = 100000
else
    add_user_control_helper text = ( <texts> . search ) button = blue z = 100000
endif
if ScreenElementExists struct{id=current_menu}
    current_menu : SE_SetProps event_handlers = [ { pad_option ghwor_song_search_button } ] replace_handlers
endif
endscript

script ghwor_song_search_button
ghwor_song_search_strip
if ( ( $ghwor_song_search_on = 1 ) OR ( <found> = 1 ) )
    ghwor_song_search_clear
else
    songlist_go_to_options type = ghwor_search
endif
endscript

// The list's filterspec without our condition (found = 1 when it had it).
script ghwor_song_search_strip
kept = [ ]
found = 0
if ScreenElementExists struct{id=songlist_component}
    songlist_component : membfunc_songlist_uistack_getfilterspec
    if GotParam struct{filterspec}
        GetArraySize <filterspec>
        n = <array_size>
        if ( <n> > 0 )
            i = 0
            begin
                f = ( <filterspec> [ <i> ] )
                if ( ( <f> . key ) = ghwor_song_search )
                    found = 1
                else
                    AddArrayElement array = <kept> element = <f>
                    kept = <array>
                endif
                i = ( <i> + 1 )
            repeat <n>
        endif
    endif
endif
return kept = <kept> found = <found>
endscript

// The phone page's panel in the song list, in the place, the frame and the depth of the tips box: a phone, the address, the
// PIN (depths count from the panel's own: under about 3 is behind the list's background) and the address as a QR code
// ($ghwor_phone_qr: x, y, width, height of each dark rectangle on the 1280x720 screen).
script ghwor_phone_panel_make
<z> = ( ( $friend_feed_menu_data . songlist ) . z_priority )
CreateScreenElement {
    type = ContainerElement
    id = ghwor_phone_panel
    parent = root_window
    dims = (1280.0,720.0)
    pos = (0.0,0.0)
    just = [ left top ]
    z_priority = <z>
}
CreateScreenElement {
    type = SpriteElement
    parent = ghwor_phone_panel
    texture = friendsfeed_bord
    rgba = [ 255 255 255 255 ]
    dims = (563.0,152.0)
    pos = (906.0,602.0)
    just = [ center center ]
    z_priority = 6
}
CreateScreenElement {
    type = SpriteElement
    parent = ghwor_phone_panel
    texture = white
    rgba = [ 226 176 92 255 ]
    dims = (26.0,54.0)
    pos = (682.0,570.0)
    just = [ left top ]
    z_priority = 7
}
CreateScreenElement {
    type = SpriteElement
    parent = ghwor_phone_panel
    texture = white
    rgba = [ 226 176 92 255 ]
    dims = (30.0,50.0)
    pos = (680.0,572.0)
    just = [ left top ]
    z_priority = 7
}
CreateScreenElement {
    type = SpriteElement
    parent = ghwor_phone_panel
    texture = white
    rgba = [ 20 14 11 255 ]
    dims = (24.0,37.0)
    pos = (683.0,577.0)
    just = [ left top ]
    z_priority = 8
}
CreateScreenElement {
    type = SpriteElement
    parent = ghwor_phone_panel
    texture = white
    rgba = [ 20 14 11 255 ]
    dims = (6.0,3.0)
    pos = (692.0,617.0)
    just = [ left top ]
    z_priority = 8
}
CreateScreenElement {
    type = TextElement
    parent = ghwor_phone_panel
    text = ( $ghwor_phone_title )
    font = fontgrid_text_a1
    scale = 0.36
    rgba = [ 226 176 92 255 ]
    pos = (729.0,576.0)
    just = [ left center ]
    z_priority = 9
}
CreateScreenElement {
    type = TextElement
    parent = ghwor_phone_panel
    text = ( $ghwor_phone_address )
    font = fontgrid_text_a1
    scale = 0.31
    rgba = [ 232 128 58 255 ]
    pos = (729.0,596.0)
    just = [ left center ]
    z_priority = 9
}
CreateScreenElement {
    type = TextElement
    parent = ghwor_phone_panel
    text = ( $ghwor_phone_pin )
    font = fontgrid_text_a1
    scale = 0.42
    rgba = [ 245 216 150 255 ]
    pos = (729.0,618.0)
    just = [ left center ]
    z_priority = 9
}
GetArraySize struct{$ghwor_phone_qr}
if NOT ( <array_size> > 3 )
    return
endif
CreateScreenElement {
    type = SpriteElement
    parent = ghwor_phone_panel
    texture = white
    rgba = [ 255 255 255 255 ]
    dims = (66.0,66.0)
    pos = (1074.0,563.0)
    just = [ left top ]
    z_priority = 7
}
<i> = 0
begin
    <x> = ( ( $ghwor_phone_qr ) [ <i> ] )
    <i> = ( <i> + 1 )
    <y> = ( ( $ghwor_phone_qr ) [ <i> ] )
    <i> = ( <i> + 1 )
    <w> = ( ( $ghwor_phone_qr ) [ <i> ] )
    <i> = ( <i> + 1 )
    <h> = ( ( $ghwor_phone_qr ) [ <i> ] )
    <i> = ( <i> + 1 )
    CreateScreenElement {
        type = SpriteElement
        parent = ghwor_phone_panel
        texture = white
        rgba = [ 0 0 0 255 ]
        dims = ( ( (1.0,0.0) * <w> ) + ( (0.0,1.0) * <h> ) )
        pos = ( ( (1.0,0.0) * <x> ) + ( (0.0,1.0) * <y> ) )
        just = [ left top ]
        z_priority = 8
    }
    if NOT ( <i> < <array_size> )
        break
    endif
repeat
endscript

// The song list's details in the new menus' layout: the genre, year and length in one line, a number after each meter, and
// the picture of the game the song is from, the one its row has (songlist_add_item). This game's own is the large one.
// Its texts: $ghwor_song_detail_texts. A qs"..." that the game does not have itself stops it in FormatText.
script ghwor_song_details
FormatText textname = line ( ( $ghwor_song_detail_texts ) . line ) g = <about> l = <length>
ghwor_rating_text rating = ( <ui_struct> . song_guitar_difficulty_rating )
<guitar> = <rating_text>
ghwor_rating_text rating = ( <ui_struct> . song_bass_difficulty_rating )
<bass> = <rating_text>
ghwor_rating_text rating = ( <ui_struct> . song_drums_difficulty_rating )
<drums> = <rating_text>
ghwor_rating_text rating = ( <ui_struct> . song_vocals_difficulty_rating )
<vocals> = <rating_text>
<icon> = #8CEF0FBA
if song_is_jamsession song = ( <ui_struct> . song_checksum )
    <icon> = #143D2F06
    <guitar> = qs""
    <bass> = qs""
    <drums> = qs""
    <vocals> = qs""
else
    if ( ( <ui_struct> . song_source ) = gh4_2 )
        GetTerritory
        if ( <territory> = Territory_US )
            <icon> = #E55FE7B7
        else
            <icon> = #CBF130E2
        endif
    else
        GetArraySize struct{$gh_songlist}
        <i> = 0
        begin
            <source> = ( $gh_songlist [ <i> ] )
            if ( ( <ui_struct> . song_source ) = ( <source> . crc ) )
                <icon> = ( <source> . icon )
                break
            endif
            <i> = ( <i> + 1 )
        repeat <array_size>
    endif
endif
if ( <icon> = #8CEF0FBA )
    <icon> = #0BED82CC
endif
SongList_detail : SE_SetProps {
    ghwor_song_line_text = <line>
    ghwor_rating_1_text = <guitar>
    ghwor_rating_2_text = <bass>
    ghwor_rating_3_text = <drums>
    ghwor_rating_4_text = <vocals>
    ghwor_song_picture_texture = <icon>
}
endscript

script ghwor_rating_text struct{rating=0}
if ( <rating> < 1 )
    return struct{rating_text=qs"-"}
endif
if ( <rating> > 10 )
    return struct{rating_text=qs"-"}
endif
FormatText textname = rating_text ( ( $ghwor_song_detail_texts ) . rating ) r = <rating>
return rating_text = <rating_text>
endscript

// The stars under the meters: all of the song's, its challenges' and the best run's. A locked song and the other modes
// have none.
script ghwor_song_stars_clear
<details> : SE_SetProps struct{ghwor_stars_1_text=qs"",ghwor_stars_2_text=qs"",ghwor_stars_3_text=qs""}
endscript

script ghwor_song_stars
if ( <total> = 1 )
    <first> = ( ( $ghwor_song_detail_texts ) . star )
else
    FormatText textname = first ( ( $ghwor_song_detail_texts ) . stars ) t = <total>
endif
FormatText textname = second ( ( $ghwor_song_detail_texts ) . challenges ) a = <got> b = <all>
FormatText textname = third ( ( $ghwor_song_detail_texts ) . best ) c = <best>
<details> : SE_SetProps {
    ghwor_stars_1_text = <first>
    ghwor_stars_2_text = <second>
    ghwor_stars_3_text = <third>
}
endscript

// The queued songs stand where the stars do in that layout, so the stars go while there are any. Not a part of what
// queues a song: the song list, the phone page and the game itself all do.
script ghwor_song_queue_watch
SetSpawnInstanceLimits struct{max=1,management=ignore_spawn_request}
<missing> = 0
wait struct{30,gameframe}
begin
    if ScreenElementExists struct{id=songlist}
        <missing> = 0
        if ScreenElementExists struct{id=SongList_detail}
            <shown> = 1.0
            GetArraySize ( $current_playlist )
            if ( <array_size> > 0 )
                <shown> = 0.0
            endif
            SongList_detail : SE_SetProps {
                ghwor_stars_alpha = <shown>
                ghwor_stars_1_alpha = <shown>
                ghwor_stars_2_alpha = <shown>
                ghwor_stars_3_alpha = <shown>
            }
        endif
    else
        <missing> = ( <missing> + 1 )
        if ( <missing> > 20 )
            break
        endif
    endif
    wait struct{6,gameframe}
repeat
endscript

// The phone page (src/phone_page.cpp), while the song list exists: its address and PIN on the TV, and the song asked for on
// the phone started as songlist_play_song_shortcut does. $ghwor_phone_song is read only when the list can start a song:
// each read tells the phone that it can.
script ghwor_phone_watch
SetSpawnInstanceLimits struct{max=1,management=ignore_spawn_request}
<missing> = 0
wait struct{30,gameframe}
begin
    if ScreenElementExists struct{id=songlist}
        <missing> = 0
        // The panel stands where the tips do.
        if ScreenElementExists struct{id=ghwor_phone_panel}
            if ScreenElementExists struct{id=friends_feed_desc_id}
                friends_feed_desc_id : SE_SetProps struct{alpha=0.0}
            endif
        endif
        <ready> = 1
        gamemode_gettype
        if NOT ( <type> = quickplay )
            <ready> = 0
        endif
        if ( $is_network_game = 1 )
            <ready> = 0
        endif
        if ScreenElementExists struct{id=songlist_options}
            <ready> = 0
        endif
        if ScriptIsRunning struct{songlist_item_focus}
            <ready> = 0
        endif
        if NOT ScreenElementExists struct{id=current_menu}
            <ready> = 0
        endif
        if ( <ready> = 1 )
            songlist_component : MembFunc_Songlist_UIStack_GetMode
            if NOT ( ( <mode> = play_song ) OR ( <mode> = playlist ) )
                <ready> = 0
            endif
        endif
        if ( <ready> = 1 )
            if NOT ScreenElementExists struct{id=ghwor_phone_panel}
                ghwor_phone_panel_make
            endif
            <song> = ( $ghwor_phone_song )
            if NOT ( <song> = none )
                songlist_component : GetSingleTag struct{savegame_device}
                get_savegame_from_controller controller = <savegame_device>
                // One song or a playlist: the songs that cannot be played are left out, and the list on the TV stays as
                // it was when none can.
                <chosen> = 0
                begin
                    // A song downloaded while the game runs has no tags yet; without them its end would crash the game.
                    <playable> = 1
                    if ( $ghwor_phone_fresh = 1 )
                        SetGlobalTags savegame = <savegame> <song> params = ( $ghwor_song_tags )
                        if ( $ghwor_phone_fresh = 1 )
                            <playable> = 0
                        endif
                    endif
                    if ( <playable> = 1 )
                    if IsSongSelectable song = <song> savegame = <savegame>
                        if ( <chosen> = 0 )
                            songlist_clear
                        endif
                        <chosen> = ( <chosen> + 1 )
                        AddArrayElement array = ( $current_playlist ) element = <song>
                        Change current_playlist = <array>
                    endif
                    endif
                    <song> = ( $ghwor_phone_next )
                    if ( <song> = none )
                        break
                    endif
                repeat
                if ( <chosen> > 0 )
                    play_band_lobby_complete_sfx
                    SpawnScriptNow songlist_continue
                    wait struct{60,gameframe}
                else
                    UI_SFX struct{menustate=setlist,uitype=negativeselect}
                endif
            endif
        endif
    else
        <missing> = ( <missing> + 1 )
        if ScreenElementExists struct{id=ghwor_phone_panel}
            DestroyScreenElement struct{id=ghwor_phone_panel}
            if ScreenElementExists struct{id=friends_feed_desc_id}
                friends_feed_desc_id : SE_SetProps struct{alpha=1.0}
            endif
        endif
        if ( <missing> > 60 )
            break
        endif
    endif
    wait struct{1,gameframe}
repeat
endscript

// A new stage for each start from the song list (songlist_continue, after songlist_deinit_music_store): the game picks one
// at its start and keeps it for the whole session. A stage chosen in the band lobby is kept: it is not the last one that
// was picked here ($ghwor_stage_auto) or at the start. Only the lobby's venue changes, as its own menu does it:
// quickplay_start_song sets $current_level from it.
script ghwor_stage_shuffle
if NOT ( $ghwor_stage_each_song = 1 )
    return
endif
gamemode_gettype
if NOT ( <type> = quickplay )
    return
endif
if ( $is_network_game = 1 )
    return
endif
<now> = ( $g_band_lobby_current_level )
<before> = ( $current_level )
<picked> = ( $ghwor_stage_auto )
if ( <picked> = none )
    <picked> = <before>
endif
if NOT ( <now> = <picked> )
    return
endif
quickplay_choose_random_venue struct{allow_current_venue=false}
<picked> = ( $current_level )
Change current_level = <before>
Change g_band_lobby_current_level = <picked>
Change ghwor_stage_auto = <picked>
endscript

// The live queue: a song of Quickplay started: the first line of quickplay_song_started (only the first song of a
// playlist gets there), and quickplay_set_new_song_in_gig_list after the switch to the next song.
script ghwor_phone_song_started
if ( $ghwor_phone_on = 1 )
    if ( $is_network_game = 0 )
        Playlist_GetCurrentSong
        Change ghwor_phone_current = <current_song>
        <told> = ( $ghwor_phone_started )
    endif
endif
endscript

// The songs after the one playing as the phone has them now, before the game asks for the next: the first line of
// GuitarEvent_SongWon_Spawned, GuitarEvent_SongFailed_Spawned and quickplay_skip_song. As the game itself makes a playlist:
// the song playing is its first and its current one. $current_playlist is the song list's copy.
script ghwor_phone_queue_sync
if NOT ( $ghwor_phone_on = 1 )
    return
endif
if ( $is_network_game = 1 )
    return
endif
if ( $g_songlist_infinite_playlist = 1 )
    return
endif
gamemode_gettype
if NOT ( <type> = quickplay )
    return
endif
if ( $ghwor_phone_queue = 1 )
    get_savegame_from_controller controller = ( $primary_controller )
    Playlist_GetCurrentSong
    <array> = [ ]
    AddArrayElement array = <array> element = <current_song>
    Playlist_Clear
    Playlist_AddSong song = <current_song>
    begin
        <song> = ( $ghwor_phone_next )
        if ( <song> = none )
            break
        endif
        // A song downloaded while the game runs has no tags yet; without them its end would crash the game.
        <playable> = 1
        if ( $ghwor_phone_fresh = 1 )
            SetGlobalTags savegame = <savegame> <song> params = ( $ghwor_song_tags )
            if ( $ghwor_phone_fresh = 1 )
                <playable> = 0
            endif
        endif
        if ( <playable> = 1 )
        if IsSongSelectable song = <song> savegame = <savegame>
            Playlist_AddSong song = <song>
            AddArrayElement array = <array> element = <song>
        endif
        endif
    repeat
    Change current_playlist = <array>
endif
endscript

// A new song list (its first opening, and after a song): no search. The list's component keeps its filterspec
// between them (with GH Tracks shown, songlist_create sets none), so our condition is taken out of it.
script ghwor_song_search_reset
ghwor_song_search_strip
if ( <found> = 1 )
    songlist_change_filterspec filterspec = <kept>
endif
Change ghwor_song_search_on = 0
endscript

script ghwor_song_search_clear
ghwor_song_search_strip
songlist_change_filterspec filterspec = <kept>
Change ghwor_song_search_on = 0
UI_SFX struct{menustate=setlist,uitype=back}
songlist_refresh_menus struct{no_pivot=1}
endscript

script ghwor_song_search_panel
texts = ( $ghwor_song_search_texts )
songlist_options : SE_SetProps songlist_options_text_text = ( <texts> . title )
songlist_options_add_item { text = ( <texts> . song ) text_focus_color = ( $g_songlist_options_item_focus_rgba ) text_unfocus_color = ( $g_songlist_options_item_unfocus_rgba ) pad_choose_script = ghwor_song_search_keyboard pad_choose_params = { field = title name = ( <texts> . song ) } }
songlist_options_add_item { text = ( <texts> . artist ) text_focus_color = ( $g_songlist_options_item_focus_rgba ) text_unfocus_color = ( $g_songlist_options_item_unfocus_rgba ) pad_choose_script = ghwor_song_search_keyboard pad_choose_params = { field = artist name = ( <texts> . artist ) } }
songlist_options_add_item { text = ( <texts> . album ) text_focus_color = ( $g_songlist_options_item_focus_rgba ) text_unfocus_color = ( $g_songlist_options_item_unfocus_rgba ) pad_choose_script = ghwor_song_search_keyboard pad_choose_params = { field = album name = ( <texts> . album ) } }
songlist_options_add_item { text = ( <texts> . charter ) text_focus_color = ( $g_songlist_options_item_focus_rgba ) text_unfocus_color = ( $g_songlist_options_item_unfocus_rgba ) pad_choose_script = ghwor_song_search_keyboard pad_choose_params = { field = charter name = ( <texts> . charter ) } }
songlist_options_add_item { text = ( <texts> . genre ) text_focus_color = ( $g_songlist_options_item_focus_rgba ) text_unfocus_color = ( $g_songlist_options_item_unfocus_rgba ) pad_choose_script = ghwor_song_search_keyboard pad_choose_params = { field = genre name = ( <texts> . genre ) } }
generic_scrollbar_wgt_set_resolution id = songlist_options_scrollbar_wgt num_elements = 5
endscript

script ghwor_song_search_keyboard
RequireParams struct{[n:field,name],all}
SpawnScriptNow os_keyboard_spawned_script params = {
    controller = ( $g_gbm_exclusive_device )
    max_length = 40
    dialog_text = <name>
    accept_script = ghwor_song_search_accept
    accept_params = { field = <field> }
    cancel_script = nullscript
    os_kb_flags = { xenon_highlight_text }
    valid_characters = [ ]
}
endscript

script ghwor_song_search_accept
RequireParams struct{[n:text,field],all}
Change ghwor_song_search_field = <field>
Change ghwor_song_search_text = <text>
if ( $ghwor_song_search_count = 0 )
    songlist_options : SE_SetProps songlist_options_text_text = ( ( $ghwor_song_search_texts ) . no_results )
    return
endif
songlist_component : membfunc_songlist_uistack_getfilterspec
if NOT GotParam struct{filterspec}
    filterspec = [ ]
endif
AddArrayElement array = <filterspec> element = { key = ghwor_song_search union_list = [ 1 ] comparator = equal }
songlist_change_filterspec filterspec = <array>
Change ghwor_song_search_on = 1
Change struct{g_songlist_refresh_menus=1}
Change struct{g_songlist_requires_unblock=1}
generic_event_back struct{data={no_pivot}}
endscript

script ghwor_song_lists_up
stack = ( $ghwor_jump_stack )
GetArraySize <stack>
size = <array_size>
if ( <size> > 0 )
    last = ( <stack> [ ( <size> - 1 ) ] )
    kept = [ ]
    if ( <size> > 1 )
        i = 0
        begin
            AddArrayElement array = <kept> element = ( <stack> [ <i> ] )
            kept = <array>
            i = ( <i> + 1 )
        repeat ( <size> - 1 )
    endif
    Change ghwor_jump_stack = <kept>
    Change ghwor_jump_from = ( <last> . from )
    Change ghwor_jump_to = ( <last> . to )
    Change ghwor_jump_depth = ( <last> . depth )
    Change ghwor_jump_page = ( <last> . page )
else
    Change ghwor_jump_page = -1
    Change ghwor_jump_source = -1
endif
songlist_options_go_to_menu type = #584CF9E9 use_back_index = 1
if ( $ghwor_jump_source >= 0 )
    songlist_options_vmenu : SE_SetProps event_handlers = [ { pad_back ghwor_song_lists_up } ] replace_handlers
endif
endscript
)qb";

// The random venue's fair draw (our quickplay_choose_random_venue, PatchVenueDraw; local_docs/191). Loaded with or
// without anything imported: the imported venues' globals are only read when the menu of them has a game.
constexpr std::string_view kVenueDrawScripts = R"qb(
// The candidates: the game's (levels: unlocked, switched on, not in its rotation's exceptions, the current one out
// when it asks so), the imported venues switched on (not online with someone else: the other side needs the venue),
// a venue with an encore entry once; then those not drawn this round (ghwor_venue_bag), or all of them again when each
// has had its turn.
script ghwor_venue_draw_candidates
RequireParams struct{[n:levels,allow_current_venue],all}
all = <levels>
if GlobalExists struct{name=imported_venue_menu}
    games = ( ( $imported_venue_menu ) . games )
    GetArraySize <games>
    if ( <array_size> > 0 )
        num_games = <array_size>
        if NOT imported_online_with_others
            current_venue = ( $current_level )
            if StructureContains structure = $imported_venue_base_of <current_venue>
                current_venue = ( ( $imported_venue_base_of ) . <current_venue> )
            endif
            g = 0
            begin
                venues = ( ( <games> [ <g> ] ) . venues )
                GetArraySize <venues>
                if ( <array_size> > 0 )
                    num_venues = <array_size>
                    i = 0
                    begin
                        venue = ( <venues> [ <i> ] )
                        if NOT StructureContains structure = <venue> encore
                            venue_id = ( <venue> . id )
                            add = 1
                            if ( <allow_current_venue> = false )
                                if ( <venue_id> = <current_venue> )
                                    add = 0
                                endif
                            endif
                            if ( <add> = 1 )
                                AddArrayElement array = <all> element = <venue_id>
                                all = <array>
                            endif
                        endif
                        i = ( <i> + 1 )
                    repeat <num_venues>
                endif
                g = ( <g> + 1 )
            repeat <num_games>
        endif
    endif
endif
fresh = [ ]
GetArraySize <all>
if ( <array_size> > 0 )
    num_all = <array_size>
    i = 0
    begin
        level = ( <all> [ <i> ] )
        if NOT StructureContains structure = $ghwor_venue_bag <level>
            AddArrayElement array = <fresh> element = <level>
            fresh = <array>
        endif
        i = ( <i> + 1 )
    repeat <num_all>
endif
GetArraySize <fresh>
if ( <array_size> = 0 )
    // A new round.
    Change ghwor_venue_bag = { }
    fresh = <all>
endif
return levels = <fresh>
endscript

// The venue drawn (current_level) into this round's bag; an imported venue with an encore entry plays it half the time.
script ghwor_venue_draw_chosen
chosen = ( $current_level )
bag = ( $ghwor_venue_bag )
AddParam structure_name = bag name = <chosen> value = 1
Change ghwor_venue_bag = <bag>
if GlobalExists struct{name=imported_venue_encore_of}
    if StructureContains structure = $imported_venue_encore_of <chosen>
        GetRandomValue a = 0 b = 1 integer name = coin
        if ( <coin> = 1 )
            Change current_level = ( ( $imported_venue_encore_of ) . <chosen> )
        endif
    endif
endif
endscript
)qb";

// The calibration's step (local_docs/179 step 1): 10 ms while the orange fret is held on the device calibrating
// (GetHeldPattern's bit 1: green 65536, red 4096, yellow 256, blue 16, orange 1; a controller's LB, the keyboard's
// orange key), else the game's 1 ms.
constexpr std::string_view kCalibrationScripts = R"qb(
script ghwor_calibration_step
RequireParams struct{[n:change_val],all}
if GotParam struct{device_num}
    GetHeldPattern controller = <device_num>
    if ( <hold_pattern> AND 1 )
        return change_val = ( <change_val> * 10 )
    endif
endif
return change_val = <change_val>
endscript
)qb";

// What My Stuff, Options and Saves open of ours (src/own_menus.cpp answers the globals it reads).
constexpr std::string_view kOwnMenuScripts = R"qb(
// The chosen item loses the focus until the box closes (ui_options_setlist_warning_cancel gives it back).
script ghwor_own_menu_leave
if ScreenElementExists id = <focus_id>
    LaunchEvent type = unfocus target = <focus_id>
endif
endscript

// A box of ours with one button.
script ghwor_own_menu_tell
destroy_dialog_box
create_dialog_box {
    template = extended
    heading_text = <title>
    body_text = <body>
    player_device = ( $primary_controller )
    options = [
        {
            func = ui_options_setlist_warning_cancel
            func_params = { focus_id = <focus_id> }
            text = ( $ghwor_t_ok )
        }
    ]
    back_button_script = ui_options_setlist_warning_cancel
    back_button_params = { focus_id = <focus_id> }
}
endscript

script ghwor_open_get_songs
SE_GetParentID
ghwor_own_menu_leave focus_id = <parent_id>
ghwor_own_menu_tell title = ( $ghwor_t_get_songs ) body = ( $ghwor_get_songs_text ) focus_id = <parent_id>
endscript

// The save's own counts, song by song: how often it was finished and its best stars.
script ghwor_open_statistics
SE_GetParentID
<focus_id> = <parent_id>
ghwor_own_menu_leave focus_id = <focus_id>
get_savegame_from_controller controller = ( $primary_controller )
songs = 0
times = 0
stars_sum = 0
full = 0
most = none
most_times = 0
song = ( $ghwor_stat_first )
begin
    if ( <song> = none )
        break
    endif
    num_times_played = 0
    qp_performance_stars = 0
    GetGlobalTags <song> savegame = <savegame> param = num_times_played noassert = 1
    GetGlobalTags <song> savegame = <savegame> param = qp_performance_stars noassert = 1
    if ( ( <num_times_played> > 0 ) OR ( <qp_performance_stars> > 0 ) )
        <songs> = ( <songs> + 1 )
        <times> = ( <times> + <num_times_played> )
        <stars_sum> = ( <stars_sum> + <qp_performance_stars> )
        if ( <qp_performance_stars> > 5 )
            <full> = ( <full> + 1 )
        endif
        if ( <num_times_played> > <most_times> )
            <most> = <song>
            <most_times> = <num_times_played>
        endif
    endif
    <song> = ( $ghwor_stat_next )
repeat
Change ghwor_stat_songs = <songs>
Change ghwor_stat_times = <times>
Change ghwor_stat_stars = <stars_sum>
Change ghwor_stat_full = <full>
Change ghwor_stat_most = <most>
Change ghwor_stat_most_times = <most_times>
ghwor_own_menu_tell title = ( $ghwor_t_statistics ) body = ( $ghwor_stat_text ) focus_id = <focus_id>
endscript

script ghwor_open_backups
SE_GetParentID
ghwor_own_menu_leave focus_id = <parent_id>
ghwor_backups_list focus_id = <parent_id>
endscript

// The newest five, and a way back from a restore asked for.
script ghwor_backups_list
count = ( $ghwor_backup_count )
if ( <count> = 0 )
    ghwor_own_menu_tell title = ( $ghwor_t_backups ) body = ( $ghwor_t_backups_none ) focus_id = <focus_id>
else
    array = [ { func = ui_options_setlist_warning_cancel func_params = { focus_id = <focus_id> } text = ( $ghwor_t_cancel ) } ]
    if ( $ghwor_backup_waiting = 1 )
        AddArrayElement array = <array> element = { func = ghwor_backup_dont func_params = { focus_id = <focus_id> } text = ( $ghwor_t_restore_stop ) }
    endif
    if ( <count> > 0 )
        AddArrayElement array = <array> element = { func = ghwor_backup_ask func_params = { pick = 1 focus_id = <focus_id> } text = ( $ghwor_backup_1 ) }
    endif
    if ( <count> > 1 )
        AddArrayElement array = <array> element = { func = ghwor_backup_ask func_params = { pick = 2 focus_id = <focus_id> } text = ( $ghwor_backup_2 ) }
    endif
    if ( <count> > 2 )
        AddArrayElement array = <array> element = { func = ghwor_backup_ask func_params = { pick = 3 focus_id = <focus_id> } text = ( $ghwor_backup_3 ) }
    endif
    if ( <count> > 3 )
        AddArrayElement array = <array> element = { func = ghwor_backup_ask func_params = { pick = 4 focus_id = <focus_id> } text = ( $ghwor_backup_4 ) }
    endif
    if ( <count> > 4 )
        AddArrayElement array = <array> element = { func = ghwor_backup_ask func_params = { pick = 5 focus_id = <focus_id> } text = ( $ghwor_backup_5 ) }
    endif
    destroy_dialog_box
    create_dialog_box {
        template = extended
        heading_text = ( $ghwor_t_backups )
        body_text = ( $ghwor_t_backups_body )
        player_device = ( $primary_controller )
        options = <array>
        back_button_script = ui_options_setlist_warning_cancel
        back_button_params = { focus_id = <focus_id> }
    }
endif
endscript

script ghwor_backup_ask
Change ghwor_backup_pick = <pick>
destroy_dialog_box
create_dialog_box {
    template = extended
    heading_text = ( $ghwor_t_backups )
    body_text = ( $ghwor_backup_ask_text )
    player_device = ( $primary_controller )
    options = [
        {
            func = ghwor_backups_list
            func_params = { focus_id = <focus_id> }
            text = ( $ghwor_t_cancel )
        }
        {
            func = ghwor_backup_put
            func_params = { focus_id = <focus_id> }
            text = ( $ghwor_t_restore )
        }
    ]
    back_button_script = ghwor_backups_list
    back_button_params = { focus_id = <focus_id> }
}
endscript

script ghwor_backup_put
body = ( $ghwor_t_restore_failed )
if ( $ghwor_backup_put_back = 1 )
    <body> = ( $ghwor_t_restore_done )
endif
ghwor_own_menu_tell title = ( $ghwor_t_backups ) body = <body> focus_id = <focus_id>
endscript

script ghwor_backup_dont
body = ( $ghwor_t_restore_failed )
if ( $ghwor_backup_stop = 1 )
    <body> = ( $ghwor_t_restore_stopped )
endif
ghwor_own_menu_tell title = ( $ghwor_t_backups ) body = <body> focus_id = <focus_id>
endscript
)qb";

// The players who joined on the main menu (src/player_slots.cpp, docs/technical/player-slots.md): $ghwor_slot_1..3 are 1
// for the controllers (the game's numbers, 0 the first) that come along with the one who opened the lobby or Party Play.
constexpr std::string_view kPlayerSlotScripts = R"qb(
// The launcher's settings, chosen in the game's Options (src/settings_menu.cpp opens them at the next frame).
script ghwor_open_settings
Change ghwor_settings_open = 1
endscript

// Calibrate Lag from Options' Controls: ui_options_choose_calibrate_lag with that screen's id.
script ghwor_options_calibrate_lag
if ScreenElementExists id = current_menu
    LaunchEvent type = unfocus target = current_menu
    current_menu : SE_SetProps block_events
endif
mainmenu_animate id = options_gameplay_menu_id
choose_calibrate_lag
endscript

// From ui_init_band_lobby, once the controller that opened the lobby is in: the others join as it did, each in its own
// column (submenu_index is the controller), before the lobby's menus are made.
script ghwor_slots_join_lobby
RequireParams struct{[n:device_num],all}
ghwor_slot_join_lobby controller = 1 plays = ( $ghwor_slot_1 ) first = <device_num>
ghwor_slot_join_lobby controller = 2 plays = ( $ghwor_slot_2 ) first = <device_num>
ghwor_slot_join_lobby controller = 3 plays = ( $ghwor_slot_3 ) first = <device_num>
endscript

script ghwor_slot_join_lobby
RequireParams struct{[n:controller,plays,first],all}
if ( <plays> = 0 )
    return
endif
if ( <controller> = <first> )
    return
endif
band_lobby_attempt_to_join submenu_index = <controller> device_num = <controller> from_main_menu
endscript

// From ui_deinit_band_lobby, before the lobby forgets its players: which controllers of this machine were in it.
script ghwor_slots_from_lobby
Change ghwor_slot_lobby_1 = 0
Change ghwor_slot_lobby_2 = 0
Change ghwor_slot_lobby_3 = 0
GetMaxPlayers
player = 1
begin
    if PlayerInfoEquals <player> in_game = 1
        if PlayerInfoEquals <player> is_local_client = 1
            GetPlayerInfo <player> controller
            if ( <controller> = 1 )
                Change ghwor_slot_lobby_1 = 1
            endif
            if ( <controller> = 2 )
                Change ghwor_slot_lobby_2 = 1
            endif
            if ( <controller> = 3 )
                Change ghwor_slot_lobby_3 = 1
            endif
        endif
    endif
    player = ( <player> + 1 )
repeat <max_players>
Change ghwor_slot_lobby_ended = 1
endscript

// From create_freeplay_jump_in_event_handler: Party Play's own button for each of the others, one after another once
// the first is in (the game blocks the handler while a player comes in), as if they had pressed it.
script ghwor_slots_join_freeplay
RequireParams struct{[n:first],all}
ghwor_slot_join_freeplay controller = 1 plays = ( $ghwor_slot_1 ) first = <first>
ghwor_slot_join_freeplay controller = 2 plays = ( $ghwor_slot_2 ) first = <first>
ghwor_slot_join_freeplay controller = 3 plays = ( $ghwor_slot_3 ) first = <first>
endscript

script ghwor_slot_join_freeplay
RequireParams struct{[n:controller,plays,first],all}
if ( <plays> = 0 )
    return
endif
if ( <controller> = <first> )
    return
endif
i = 0
begin
    wait struct{10,gameframes}
    if NOT ScreenElementExists struct{id=freeplay_join_event_handler}
        return
    endif
    if NOT PlayerInfoEquals ( <controller> + 1 ) freeplay_state = dropped
        return
    endif
    LaunchEvent type = pad_btn_top target = freeplay_join_event_handler data = { device_num = <controller> auto_join = true }
    i = ( <i> + 1 )
repeat 30
endscript
)qb";

// "Custom Settings" (src/custom_settings.cpp, local_docs/174): the song's options' second item and its pages, types of
// the options panel (songlist_options_go_to_menu) as the search's. Each page sets its own title and its own Back
// (after songlist_options_setup_menu's). A row's value is changed by green in turn, its text set again in place (the
// panel's selected child). The modifiers are the game's cheats (guitar_hero_cheats, their own texts), set where the
// game keeps them (cheat_set_playerinfo_or_global, as its lobby), so the song plays them; All Strums is ours
// (ghwor_cs_all_strums, one value per player, read by src/custom_settings.cpp's hooks). The page's first row chooses
// whose modifiers the rows below it show and change: the whole band (ghwor_cs_player 0; a row shows the first player's
// value and sets everyone's it applies to) or one player; a row only for the instruments it applies to. Then the
// band's own modifiers (the game keeps them in globals). The speed is kept in ghwor_cs_speed.
constexpr std::string_view kCustomSettingsScripts = R"qb(
// The song's options: the game's main_songlist_options with ours after Play Song, without Download Similar Songs.
script ghwor_cs_main_array
out = [ ]
GetArraySize ( $main_songlist_options )
n = <array_size>
i = 0
begin
    item = ( ( $main_songlist_options ) [ <i> ] )
    if NOT ( ( <item> . pad_choose_script ) = songlist_main_options_download_similar )
        AddArrayElement array = <out> element = <item>
        out = <array>
    endif
    if ( <i> = 0 )
        AddArrayElement array = <out> element = { text = ( ( $ghwor_cs_texts ) . entry ) pad_choose_script = ghwor_cs_open option_boolean_script = ghwor_cs_allowed }
        out = <array>
    endif
    i = ( <i> + 1 )
repeat <n>
Change ghwor_cs_main_options = <out>
endscript

// Not online with someone else (each machine would play its own modifiers).
script ghwor_cs_allowed
if NOT InInternetMode
    return struct{true}
endif
GetNumPlayersInGame struct{remote}
if ( <num_players> > 0 )
    return struct{false}
endif
if bl_does_have_remote_party_connections
    return struct{false}
endif
return struct{true}
endscript

script ghwor_cs_open
songlist_options_go_to_menu type = ghwor_custom
endscript

// The song's speed (local_docs/174 step 4) at each song's start (our guitar_support_init_players, before
// SongAudioInit and start_gem_scroller's setslomo read it): Custom Settings' in Quickplay+ and Party Play with nobody
// else, 1 in the other modes; practice sets its own.
script ghwor_cs_speed_apply
if ( $game_mode = practice )
    return
endif
speed = 1.0
if ( ( $game_mode = quickplay ) OR ( $game_mode = freeplay ) )
    if ( $ghwor_cs_on = 1 )
        if ghwor_cs_allowed
            speed = ( ( $ghwor_cs_speed ) / 100.0 )
        endif
    endif
endif
Change current_speedfactor = <speed>
endscript

// The song left (our ui_destroy_gameplay): speed 1 again, the scene too (a song quit in the middle left it at the song's
// speed; the song's end sets its own).
script ghwor_cs_speed_reset
if ( $game_mode = practice )
    return
endif
if NOT ( $current_speedfactor = 1.0 )
    Change current_speedfactor = 1.0
    setslomo struct{1.0}
endif
endscript

// At each song's start (our guitar_support_init_players): nobody else in the game, Custom Settings on.
script ghwor_cs_local_check
local = 0
if ( $ghwor_cs_on = 1 )
    if ghwor_cs_allowed
        local = 1
    endif
endif
Change ghwor_cs_local = <local>
endscript

// A row of the panel (not_focusable: a group's title).
script ghwor_cs_add
if NOT GotParam struct{params}
    params = { }
endif
if GotParam struct{not_focusable}
    songlist_options_add_item { text = <text> text_focus_color = ( $g_songlist_options_item_focus_rgba ) text_unfocus_color = ( $g_songlist_options_item_invalid_rgba ) pad_choose_script = nullscript pad_choose_params = <params> not_focusable }
elseif GotParam struct{icon}
    songlist_options_add_item { text = <text> text_focus_color = ( $g_songlist_options_item_focus_rgba ) text_unfocus_color = ( $g_songlist_options_item_unfocus_rgba ) pad_choose_script = <choose> pad_choose_params = <params> icon = <icon> icon_first = 0 }
else
    songlist_options_add_item { text = <text> text_focus_color = ( $g_songlist_options_item_focus_rgba ) text_unfocus_color = ( $g_songlist_options_item_unfocus_rgba ) pad_choose_script = <choose> pad_choose_params = <params> }
endif
endscript

// The selected row's text set again.
script ghwor_cs_set_row_text
songlist_options_vmenu : GetSingleTag struct{tag_selected_index}
GetScreenElementChildren struct{id=songlist_options_vmenu}
if GotParam struct{children}
    ( <children> [ <tag_selected_index> ] ) : SE_SetProps menurow_txt_item_text = <text>
endif
endscript

// A page drawn again with the row `index` focused (songlist_options_go_to_menu's way back, without its sound).
script ghwor_cs_refresh
DestroyScreenElement struct{id=songlist_options_vmenu,preserve_parent}
SetScreenElementLock struct{id=songlist_options_vmenu,off}
SetScreenElementLock struct{id=songlist_options_vmenu,on}
songlist_options_setup_menu type = <type>
songlist_options_create_default_user_control_helpers struct{no_green_button=0}
LaunchEvent struct{type=focus,target=songlist_options_vmenu,data={child_index=0}}
wait struct{3,gameframes}
LaunchEvent struct{type=unfocus,target=songlist_options_vmenu}
LaunchEvent type = focus target = songlist_options_vmenu data = { child_index = <index> }
endscript

// The modifiers' rows: a player's (the instruments they apply to), then the band's.
script ghwor_cs_rows
rows = [ ]
AddArrayElement array = <rows> element = { name = "allHOPOs" parts = [ guitar bass ] }
rows = <array>
AddArrayElement array = <rows> element = { name = "AlwaysSlide" parts = [ guitar bass ] }
rows = <array>
AddArrayElement array = <rows> element = { name = "ghwor_all_strums" parts = [ guitar bass ] }
rows = <array>
AddArrayElement array = <rows> element = { name = "MirrorGems" parts = [ guitar bass drum ] }
rows = <array>
AddArrayElement array = <rows> element = { name = "RandomGems" parts = [ guitar bass drum ] }
rows = <array>
AddArrayElement array = <rows> element = { name = "ColorShuffle" parts = [ guitar bass drum ] }
rows = <array>
AddArrayElement array = <rows> element = { name = "Hyperspeed" parts = [ guitar bass drum vocals ] }
rows = <array>
AddArrayElement array = <rows> element = { name = "AutoKick" parts = [ drum ] }
rows = <array>
AddArrayElement array = <rows> element = { name = "FreeDrum" parts = [ drum ] }
rows = <array>
return rows = <rows> band = [ "Invincible" "PerformanceMode" "FocusMode" "HUDFreeMode" "AirInstruments" "InvisibleCharacters" ]
endscript

// The local players in the game.
script ghwor_cs_players
players = [ ]
GetNumPlayersInGame struct{local}
if ( <num_players> > 0 )
    GetFirstPlayer struct{local}
    begin
        AddArrayElement array = <players> element = <player>
        players = <array>
        GetNextPlayer player = <player> local
    repeat <num_players>
endif
return players = <players>
endscript

// Whether `part` is among `parts`.
script ghwor_cs_has
GetArraySize <parts>
i = 0
begin
    if ( ( <parts> [ <i> ] ) = <part> )
        return has = 1
    endif
    i = ( <i> + 1 )
repeat <array_size>
return has = 0
endscript

// The players a row changes: the one chosen, or the whole band's, whose instrument is among `parts`.
script ghwor_cs_targets
ghwor_cs_players
targets = [ ]
GetArraySize <players>
n = <array_size>
if ( <n> > 0 )
    i = 0
    begin
        p = ( <players> [ <i> ] )
        if ( ( $ghwor_cs_player = 0 ) OR ( $ghwor_cs_player = <p> ) )
            GetPlayerInfo <p> part
            ghwor_cs_has parts = <parts> part = <part>
            if ( <has> = 1 )
                AddArrayElement array = <targets> element = <p>
                targets = <array>
            endif
        endif
        i = ( <i> + 1 )
    repeat <n>
endif
return targets = <targets>
endscript

// The first row's text: the whole band, or "Player N (instrument)".
script ghwor_cs_target_text
texts = ( $ghwor_cs_texts )
p = ( $ghwor_cs_player )
if ( <p> = 0 )
    return text = ( <texts> . band )
endif
GetPlayerInfo <p> part
if ( <part> = guitar )
    instrument = ( <texts> . guitar )
elseif ( <part> = bass )
    instrument = ( <texts> . bass )
elseif ( <part> = drum )
    instrument = ( <texts> . drum )
else
    instrument = ( <texts> . vocals )
endif
FormatText textname = text ( <texts> . player ) a = <p> b = <instrument>
return text = <text>
endscript

// The first row chosen: the next player, after the last the whole band.
script ghwor_cs_next_player
ghwor_cs_players
GetArraySize <players>
n = <array_size>
next = 0
if ( <n> > 0 )
    if ( $ghwor_cs_player = 0 )
        next = ( <players> [ 0 ] )
    else
        i = 0
        begin
            if ( ( <players> [ <i> ] ) = ( $ghwor_cs_player ) )
                if ( ( <i> + 1 ) < <n> )
                    next = ( <players> [ ( <i> + 1 ) ] )
                endif
                break
            endif
            i = ( <i> + 1 )
        repeat <n>
    endif
endif
Change ghwor_cs_player = <next>
UI_SFX struct{menustate=setlist,uitype=ScrollDown}
ghwor_cs_refresh type = ghwor_custom_modifiers index = 0
endscript

// guitar_hero_cheats' entry named `name` (-1 none).
script ghwor_cs_cheat_index
GetArraySize ( $guitar_hero_cheats )
i = 0
begin
    if ( ( $guitar_hero_cheats [ <i> ] . name ) = <name> )
        return index = <i>
    endif
    i = ( <i> + 1 )
repeat <array_size>
return index = -1
endscript

// A modifier's state for a player (the option's index), and how many states it has (0: the game has no such cheat).
script ghwor_cs_state
if ( <name> = "ghwor_all_strums" )
    return state = ( ( $ghwor_cs_all_strums ) [ ( <player> - 1 ) ] ) states = 2
endif
ghwor_cs_cheat_index name = <name>
if ( <index> < 0 )
    return state = 0 states = 0
endif
options = ( ( $guitar_hero_cheats [ <index> ] ) . options )
global = ( ( <options> [ 0 ] ) . globals )
location = ( ( <global> [ 0 ] ) . location )
variable = ( ( <global> [ 0 ] ) . set )
if ( <location> = playerinfo )
    GetPlayerInfo <player> <variable>
    state = ( <...> . <variable> )
else
    state = ( $ <variable> )
endif
GetArraySize <options>
if NOT ( ( <state> >= 0 ) AND ( <state> < <array_size> ) )
    state = 0
endif
return state = <state> states = <array_size>
endscript

script ghwor_cs_set_state
if ( <name> = "ghwor_all_strums" )
    SetArrayElement ArrayName = ghwor_cs_all_strums GlobalArray index = ( <player> - 1 ) newvalue = <state>
    return
endif
ghwor_cs_cheat_index name = <name>
if ( <index> >= 0 )
    cheat_set_playerinfo_or_global cheat_index = <index> state_index = <state> player = <player>
endif
endscript

// A row's text: the game's own text of the state (All Strums': ours).
script ghwor_cs_row_text
if ( <name> = "ghwor_all_strums" )
    if ( <state> = 1 )
        return text = ( ( $ghwor_cs_texts ) . all_strums_on )
    endif
    return text = ( ( $ghwor_cs_texts ) . all_strums_off )
endif
ghwor_cs_cheat_index name = <name>
return text = ( ( ( ( $guitar_hero_cheats [ <index> ] ) . options ) [ <state> ] ) . text )
endscript

// A modifier's next state, for its players (the band's: player 1, the game's own global). All HOPOs, All Taps and
// All Strums exclude each other: one turned on turns the others off for the same players, and the page is drawn again.
script ghwor_cs_row_next
if GotParam struct{band}
    targets = [ 1 ]
else
    ghwor_cs_targets parts = <parts>
endif
GetArraySize <targets>
n = <array_size>
if ( <n> = 0 )
    return
endif
ghwor_cs_state name = <name> player = ( <targets> [ 0 ] )
if ( <states> = 0 )
    return
endif
new_state = ( <state> + 1 )
if ( <new_state> >= <states> )
    new_state = 0
endif
others = 0
i = 0
begin
    target = ( <targets> [ <i> ] )
    ghwor_cs_set_state name = <name> player = <target> state = <new_state>
    if ( ( <new_state> = 1 ) AND ( ( <name> = "allHOPOs" ) OR ( <name> = "AlwaysSlide" ) OR ( <name> = "ghwor_all_strums" ) ) )
        group = [ "allHOPOs" "AlwaysSlide" "ghwor_all_strums" ]
        j = 0
        begin
            other = ( <group> [ <j> ] )
            if NOT ( <other> = <name> )
                ghwor_cs_state name = <other> player = <target>
                if ( <state> = 1 )
                    ghwor_cs_set_state name = <other> player = <target> state = 0
                    others = 1
                endif
            endif
            j = ( <j> + 1 )
        repeat 3
    endif
    i = ( <i> + 1 )
repeat <n>
if ( <new_state> = 0 )
    UI_SFX struct{menustate=setlist,uitype=ToggleOff}
else
    UI_SFX struct{menustate=setlist,uitype=ToggleOn}
endif
if ( <others> = 1 )
    songlist_options_vmenu : GetSingleTag struct{tag_selected_index}
    ghwor_cs_refresh type = ghwor_custom_modifiers index = <tag_selected_index>
else
    ghwor_cs_row_text name = <name> state = <new_state>
    ghwor_cs_set_row_text text = <text>
endif
endscript

// Every modifier off, every player's and the band's.
script ghwor_cs_modifiers_off
ghwor_cs_rows
ghwor_cs_players
GetArraySize <rows>
num_rows = <array_size>
GetArraySize <players>
num_players = <array_size>
if ( <num_players> > 0 )
    i = 0
    begin
        p = ( <players> [ <i> ] )
        r = 0
        begin
            ghwor_cs_set_state name = ( ( <rows> [ <r> ] ) . name ) player = <p> state = 0
            r = ( <r> + 1 )
        repeat <num_rows>
        i = ( <i> + 1 )
    repeat <num_players>
endif
GetArraySize <band>
num_band = <array_size>
r = 0
begin
    ghwor_cs_set_state name = ( <band> [ <r> ] ) player = 1 state = 0
    r = ( <r> + 1 )
repeat <num_band>
UI_SFX struct{menustate=setlist,uitype=ToggleOff}
songlist_options_vmenu : GetSingleTag struct{tag_selected_index}
ghwor_cs_refresh type = ghwor_custom_modifiers index = <tag_selected_index>
endscript

// The modifiers' page.
script ghwor_cs_modifiers_page
texts = ( $ghwor_cs_texts )
ghwor_cs_players
// a player no longer in the game: the whole band
if NOT ( $ghwor_cs_player = 0 )
    keep = 0
    GetArraySize <players>
    if ( <array_size> > 0 )
        i = 0
        begin
            if ( ( <players> [ <i> ] ) = ( $ghwor_cs_player ) )
                keep = 1
            endif
            i = ( <i> + 1 )
        repeat <array_size>
    endif
    if ( <keep> = 0 )
        Change ghwor_cs_player = 0
    endif
endif
ghwor_cs_target_text
ghwor_cs_add text = <text> choose = ghwor_cs_next_player
count = 1
ghwor_cs_rows
GetArraySize <rows>
num_rows = <array_size>
r = 0
begin
    row = ( <rows> [ <r> ] )
    ghwor_cs_targets parts = ( <row> . parts )
    GetArraySize <targets>
    if ( <array_size> > 0 )
        ghwor_cs_state name = ( <row> . name ) player = ( <targets> [ 0 ] )
        if ( <states> > 0 )
            ghwor_cs_row_text name = ( <row> . name ) state = <state>
            ghwor_cs_add text = <text> choose = ghwor_cs_row_next params = { name = ( <row> . name ) parts = ( <row> . parts ) }
            count = ( <count> + 1 )
        endif
    endif
    r = ( <r> + 1 )
repeat <num_rows>
ghwor_cs_add text = ( <texts> . band_rows ) not_focusable
count = ( <count> + 1 )
GetArraySize <band>
num_band = <array_size>
r = 0
begin
    name = ( <band> [ <r> ] )
    ghwor_cs_state name = <name> player = 1
    if ( <states> > 0 )
        ghwor_cs_row_text name = <name> state = <state>
        ghwor_cs_add text = <text> choose = ghwor_cs_row_next params = { name = <name> band = 1 }
        count = ( <count> + 1 )
    endif
    r = ( <r> + 1 )
repeat <num_band>
ghwor_cs_add text = ( <texts> . reset ) choose = ghwor_cs_modifiers_off
count = ( <count> + 1 )
return count = <count>
endscript

// Special Characters (local_docs/174 step 3): who gets a song's band ($imported_auto_assign), each game's band look,
// its guests and Alex's kit ($ghwor_cs_character_rows, the C++'s). They play from the next song on
// (imported_band_apply, imported_kit_apply) and are written into the launcher's options file ($ghwor_cs_save,
// src/custom_settings.cpp).
script ghwor_cs_who_text
texts = ( $ghwor_cs_texts )
who = ( $imported_auto_assign )
if ( <who> = bots )
    value = ( <texts> . who_bots )
elseif ( <who> = off )
    value = ( <texts> . who_off )
else
    value = ( <texts> . who_all )
endif
FormatText textname = text ( <texts> . who ) a = <value>
return text = <text>
endscript

script ghwor_cs_who_next
who = ( $imported_auto_assign )
if ( <who> = all )
    next = bots
elseif ( <who> = bots )
    next = off
else
    next = all
endif
Change imported_auto_assign = <next>
Change ghwor_cs_save = 1
UI_SFX struct{menustate=setlist,uitype=ScrollDown}
ghwor_cs_who_text
ghwor_cs_set_row_text text = <text>
endscript

script ghwor_cs_character_text
texts = ( $ghwor_cs_texts )
game = ( <row> . game )
kind = ( <row> . kind )
if ( <kind> = band )
    FormatText checksumname = look_now "imported_band_look_now_%s" s = <game>
    look = ( $ <look_now> )
    if ( <look> = normal )
        value = ( <texts> . v_normal )
    elseif ( <look> = alternate )
        if ( <game> = "ghm" )
            value = ( <texts> . v_80s )
        else
            value = ( <texts> . v_young )
        endif
    elseif ( <look> = zombie )
        value = ( <texts> . v_zombie )
    else
        value = ( <texts> . v_off )
    endif
    FormatText textname = text ( <texts> . band_row ) a = ( <row> . name ) b = <value>
elseif ( <kind> = guests )
    FormatText checksumname = guests_now "imported_guests_now_%s" s = <game>
    if ( ( $ <guests_now> ) = 1 )
        value = ( <texts> . v_on )
    else
        value = ( <texts> . v_off )
    endif
    FormatText textname = text ( <texts> . guests_row ) a = ( <row> . name ) b = <value>
else
    FormatText textname = text ( <texts> . kit_row ) a = ( $imported_kit_now_ghvh )
endif
return text = <text>
endscript

script ghwor_cs_character_next
game = ( <row> . game )
kind = ( <row> . kind )
if ( <kind> = band )
    FormatText checksumname = look_now "imported_band_look_now_%s" s = <game>
    look = ( $ <look_now> )
    if ( <look> = off )
        next = normal
    elseif ( <look> = normal )
        next = alternate
    elseif ( ( <look> = alternate ) AND ( <game> = "ghm" ) )
        next = zombie
    else
        next = off
    endif
    Change globalname = <look_now> newvalue = <next>
elseif ( <kind> = guests )
    FormatText checksumname = guests_now "imported_guests_now_%s" s = <game>
    Change globalname = <guests_now> newvalue = ( 1 - ( $ <guests_now> ) )
else
    kit = ( ( $imported_kit_now_ghvh ) + 1 )
    if ( <kit> > 5 )
        kit = 1
    endif
    Change imported_kit_now_ghvh = <kit>
endif
Change ghwor_cs_save = 1
UI_SFX struct{menustate=setlist,uitype=ScrollDown}
ghwor_cs_character_text row = <row>
ghwor_cs_set_row_text text = <text>
endscript

script ghwor_cs_characters_page
ghwor_cs_who_text
ghwor_cs_add text = <text> choose = ghwor_cs_who_next
count = 1
rows = ( $ghwor_cs_character_rows )
GetArraySize <rows>
n = <array_size>
if ( <n> > 0 )
    i = 0
    begin
        row = ( <rows> [ <i> ] )
        ghwor_cs_character_text row = <row>
        ghwor_cs_add text = <text> choose = ghwor_cs_character_next params = { row = <row> }
        count = ( <count> + 1 )
        i = ( <i> + 1 )
    repeat <n>
endif
return count = <count>
endscript

// The page of a type.
script ghwor_cs_panel
texts = ( $ghwor_cs_texts )
count = 0
if ( <type> = ghwor_custom )
    songlist_options : SE_SetProps songlist_options_text_text = ( <texts> . title )
    songlist_options_vmenu : SE_SetProps event_handlers = [ { pad_back songlist_options_go_to_menu params = { type = main use_back_index = 1 back_index = 1 } } ] replace_handlers
    ghwor_cs_add text = ( <texts> . modifiers ) choose = songlist_options_go_to_menu params = { type = ghwor_custom_modifiers }
    FormatText textname = speed_text ( <texts> . speed ) a = ( $ghwor_cs_speed ) b = "%"
    ghwor_cs_add text = <speed_text> choose = ghwor_cs_open_speed
    count = 2
    // the songs' bands and guests, with imported characters that have them (src/imported_characters.cpp)
    if GlobalExists name = ghwor_cs_character_rows
        GetArraySize ( $ghwor_cs_character_rows )
        if ( <array_size> > 0 )
            ghwor_cs_add text = ( <texts> . chars ) choose = songlist_options_go_to_menu params = { type = ghwor_custom_characters }
            count = 3
        endif
    endif
elseif ( <type> = ghwor_custom_modifiers )
    songlist_options : SE_SetProps songlist_options_text_text = ( <texts> . modifiers_title )
    songlist_options_vmenu : SE_SetProps event_handlers = [ { pad_back songlist_options_go_to_menu params = { type = ghwor_custom use_back_index = 1 back_index = 0 } } ] replace_handlers
    ghwor_cs_modifiers_page
elseif ( <type> = ghwor_custom_characters )
    songlist_options : SE_SetProps songlist_options_text_text = ( <texts> . chars_title )
    songlist_options_vmenu : SE_SetProps event_handlers = [ { pad_back songlist_options_go_to_menu params = { type = ghwor_custom use_back_index = 1 back_index = 2 } } ] replace_handlers
    ghwor_cs_characters_page
elseif ( <type> = ghwor_custom_speed )
    songlist_options : SE_SetProps songlist_options_text_text = ( <texts> . speed_title )
    songlist_options_vmenu : SE_SetProps event_handlers = [ { pad_back songlist_options_go_to_menu params = { type = ghwor_custom use_back_index = 1 back_index = 1 } } ] replace_handlers
    percent = 50
    begin
        FormatText textname = text ( <texts> . percent ) a = <percent> b = "%"
        if ( <percent> = ( $ghwor_cs_speed ) )
            ghwor_cs_add text = <text> choose = ghwor_cs_set_speed params = { percent = <percent> } icon = Options_Controller_Check
        else
            ghwor_cs_add text = <text> choose = ghwor_cs_set_speed params = { percent = <percent> }
        endif
        if ( <percent> < 200 )
            percent = ( <percent> + 5 )
        else
            percent = ( <percent> + 25 )
        endif
        count = ( <count> + 1 )
    repeat 43
endif
generic_scrollbar_wgt_set_resolution id = songlist_options_scrollbar_wgt num_elements = <count>
endscript

// The speed's page with the speed chosen focused.
script ghwor_cs_open_speed
songlist_options_go_to_menu type = ghwor_custom_speed
index = 0
percent = 50
begin
    if ( <percent> = ( $ghwor_cs_speed ) )
        break
    endif
    if ( <percent> < 200 )
        percent = ( <percent> + 5 )
    else
        percent = ( <percent> + 25 )
    endif
    index = ( <index> + 1 )
repeat 43
if ( <index> > 42 )
    index = 10
endif
wait struct{3,gameframes}
LaunchEvent struct{type=unfocus,target=songlist_options_vmenu}
LaunchEvent type = focus target = songlist_options_vmenu data = { child_index = <index> }
endscript

script ghwor_cs_set_speed
Change ghwor_cs_speed = <percent>
songlist_options_go_to_menu type = ghwor_custom use_back_index = 1 back_index = 1
endscript
)qb";

constexpr std::string_view kSongScripts = R"qb(
// BandManager_UnhideInstrument by a name no game has: a community song calls it to give a member back the instrument
// BandManager_HideInstrument took (El Noa Noa's bassist after his verse; local_docs/159). Without it the instrument
// stayed hidden for the rest of the song. LoadScripts (src/imported_characters.cpp) adds the name to
// g_valid_script_events: the game drops a song's event that is not there.
script BandManager_ShowInstrument
BandManager_UnhideInstrument <...>
endscript

// Here and not with the bands' scripts: hold_drumkit_piece is patched with or without anything imported, and the
// imported songs' scriptevents need no imported character or venue. A missing one crashed the first drum hit.
// A change of GH Metallica's in-the-round stage (a scriptevent of an imported GH Metallica song: its performance's
// ChangeNodeFlag of ls_perf_round_m1..m8, a mic stand or a set piece the band walks to; local_docs/115): only while the
// round stage is up (our Progression_SetProgressionNodeFlags), never on a standard stage.
script imported_round_node_flag
if NOT ( $imported_round_now = 1 )
    return
endif
ChangeNodeFlag <flag> <value>
endscript

// A kit note of GH Metallica's (a scriptevent of an imported GH Metallica song: what Lars hits in the capture, its
// <song>_drums_notes 78-85; local_docs/114) on every drummer's kit.
script imported_kit_note
if NOT ( $imported_kit_notes_now = 1 )
    return
endif
if NOT check_for_drummers
    return
endif
i = 0
begin
    ( <drummer_ids> [ <i> ] ) : imported_kit_hit note = <note>
    i = ( <i> + 1 )
repeat <num_drummers>
endscript

// On the drummer (hold_drumkit_piece's call): WoR's own hit, but during a drummer's clip in a song with GH Metallica's
// kit notes the kit follows those (imported_kit_hit) instead.
script imported_kit_wor_hit
if ( $imported_kit_notes_now = 1 )
    GetSingleTag imported_drummer_clip
    if GotParam imported_drummer_clip
        if ( <imported_drummer_clip> = 1 )
            return
        endif
    endif
endif
hit_drumkit_piece strength = <strength> pieces_hit = <pieces_hit>
endscript

// On the drummer: a kit note moves its cymbal or hi-hat while the drummer plays a clip (the tag of
// handle_drummer_moment_anim_blending); outside a clip WoR's own hits (hit_drumkit_piece) move the kit. The notes as
// GH Metallica's Drumkit_anim_iterator plays them: 78 the hi-hat closed, 79 and 84 open, 80 cymbal 3, 81 cymbal 1,
// 82 cymbal 2, 85 cymbal 4 (Lars's kit only: on WoR's kit its bone is a tom's).
script imported_kit_hit
GetSingleTag imported_drummer_clip
if NOT GotParam imported_drummer_clip
    return
endif
if NOT ( <imported_drummer_clip> = 1 )
    return
endif
if ( <note> = 78 )
    anim_command target = db_drum_hh command = degenerateblend_addbranch params = { blendduration = 0.2 tree = $gh_drum_cymbal_3_branch params = { strength = 1.0 anim = GH_Drum_Cymbal_HH_Closed } }
elseif ( <note> = 79 OR <note> = 84 )
    anim_command target = db_drum_hh command = degenerateblend_addbranch params = { blendduration = 0.2 tree = $gh_drum_cymbal_3_branch params = { strength = 1.0 anim = GH_Drum_Cymbal_HH_Open } }
elseif ( <note> = 80 )
    anim_command target = db_drum_cymbal_3 command = degenerateblend_addbranch params = { blendduration = 0.25 tree = $gh_drum_cymbal_3_branch params = { strength = 1.0 anim = random @1 gh_drum_cymbal_3_1 @1 GH_Drum_Cymbal_3_2 @1 GH_Drum_Cymbal_3_3 endrandom } }
elseif ( <note> = 81 )
    anim_command target = db_drum_cymbal_1 command = degenerateblend_addbranch params = { blendduration = 0.25 tree = $gh_drum_cymbal_1_branch params = { strength = 1.0 } }
elseif ( <note> = 82 )
    anim_command target = db_drum_cymbal_2 command = degenerateblend_addbranch params = { blendduration = 0.25 tree = $gh_drum_cymbal_2_branch params = { strength = 1.0 } }
elseif ( <note> = 85 )
    if ( $imported_kit_cymbal_4_now = 1 AND $imported_kit_cymbal_4_blend = 1 )
        anim_command target = db_drum_cymbal_4 command = degenerateblend_addbranch params = { blendduration = 0.25 tree = $gh_drum_cymbal_3_branch params = { strength = 1.0 anim = GH_Drum_Cymbal_4 } }
    endif
endif
endscript

script imported_resolve_song_folders
GetArraySize ( $imported_song_manifests )
manifest_count = <array_size>
if ( <manifest_count> > 0 )
    ContentFolderManager struct{func=add_manifest_pak_files_for_unresolved_folders}
    manifest_i = 0
    begin
        pak_name = ( $imported_song_manifests [ <manifest_i> ] )
        ContentFolderManager func = get_content_folder_index_from_file file = <pak_name>
        if ( <device> = content )
            if LoadPakAsync pak_name = <pak_name> heap = heap_downloads async = 1
                if GlobalExists struct{name=dlc_manifest}
                    ContentFolderManager struct{func=resolve_folders_using_manifest,manifest_array_name=dlc_manifest}
                endif
                UnloadPakAsync pak_name = <pak_name>
            endif
        endif
        manifest_i = ( <manifest_i> + 1 )
    repeat <manifest_count>
endif
endscript

script imported_clip_from_old
RequireParams struct{[n:element],all}
characters = [ ]
members = [ guitarist bassist vocalist ]
// The drummer's capture too ($imported_drummer_mocap, ghwor_imported_song_drummer_mocap; its anims made for WoR's
// drummer skeleton by the converter, local_docs/108 section 15). WoR's own songs never give the drummer a clip.
if ( $imported_drummer_mocap = 1 )
    members = [ guitarist bassist vocalist drummer ]
endif
GetArraySize <members>
member_count = <array_size>
member_i = 0
begin
    member = ( <members> [ <member_i> ] )
    anim = none
    if StructureContains structure = ( <element> . anims ) <member>
        anim = ( <element> . anims . <member> )
    endif
    if NOT ( <anim> = none )
        SetSearchAllAssetContexts
        if anim_animexists anim = <anim>
            anim_getanimlength anim = <anim>
            endframe = ( <Length> * 30.0 )
            CastToInteger struct{endframe}
            FormatText checksumname = startnode "%s_start" s = <member>
            if StructureContains struct{structure=element,startnodes}
                if StructureContains structure = ( <element> . startnodes ) <member>
                    startnode = ( <element> . startnodes . <member> )
                endif
            endif
            // Without arms for the member GH Metallica's Band_PlayClip_CFunc (its sub_8219ED08) left its arms as its
            // loop had them: a guitarist or a bassist went on playing (its generic solos and looks, G_Solo10,
            // B_Look02, ...: with slave hands they reached for targets the anim does not move; local_docs/118).
            ik_targetl = slave
            ik_targetr = slave
            strum = false
            fret = false
            chord = false
            if ( ( <member> = guitarist ) OR ( <member> = bassist ) )
                ik_targetl = guitar
                ik_targetr = guitar
                strum = true
                fret = true
                chord = true
            endif
            if StructureContains struct{structure=element,arms}
                if StructureContains structure = ( <element> . arms ) <member>
                    arms = ( <element> . arms . <member> )
                    ik_targetl = ( <arms> . ik_targetl )
                    ik_targetr = ( <arms> . ik_targetr )
                    // As GH Van Halen's and GH Metallica's Band_PlayClip read them: each of strum, fret and chord
                    // as the clip says, off too (local_docs/164: both hands of a clip on the capture's targets missed
                    // the instrument). The song's
                    // Band_SetIKChainTarget / Band_Enable|DisableAutoFret|AutoChords events change them during the clip.
                    strum = false
                    fret = false
                    chord = false
                    if ( ( <arms> . strum ) = on )
                        strum = true
                    endif
                    if ( ( <arms> . fret ) = on )
                        fret = true
                    endif
                    if ( ( <arms> . chord ) = on )
                        chord = true
                    endif
                endif
            endif
            AddArrayElement {
                array = <characters>
                element = { name = <member> startnode = <startnode> anim = <anim> endframe = <endframe> timefactor = 1 ik_targetl = <ik_targetl> ik_targetr = <ik_targetr> strum = <strum> fret = <fret> chord = <chord> }
            }
            characters = <array>
        endif
    endif
    member_i = ( <member_i> + 1 )
repeat <member_count>
GetArraySize <characters>
if ( <array_size> = 0 )
    return
endif
// The moment cameras' slots as GH Metallica's Band_PlayClip_CFunc gave them (local_docs/108 section 16): cameras and
// vocalist_cameras from 0, bassist_cameras from 3, guitarist_cameras from 6, secondary_cameras 9 (the camera notes 3-6
// and 90-99 are slots 0-3 and 0-9, Moment01-10).
cameras = [ ]
if StructureContains struct{structure=element,cameras}
    imported_clip_cameras_add cameras = <cameras> camera_list = ( <element> . cameras ) offset = 0
endif
if StructureContains struct{structure=element,vocalist_cameras}
    imported_clip_cameras_add cameras = <cameras> camera_list = ( <element> . vocalist_cameras ) offset = 0
endif
if StructureContains struct{structure=element,bassist_cameras}
    imported_clip_cameras_add cameras = <cameras> camera_list = ( <element> . bassist_cameras ) offset = 3
endif
if StructureContains struct{structure=element,guitarist_cameras}
    imported_clip_cameras_add cameras = <cameras> camera_list = ( <element> . guitarist_cameras ) offset = 6
endif
if StructureContains struct{structure=element,secondary_cameras}
    imported_clip_cameras_add cameras = <cameras> camera_list = ( <element> . secondary_cameras ) offset = 9
endif
// The drummer's own cameras (drummercameras: an anim each), played on his mocap cameras once the clip plays (our
// Band_PlayClip's kDrummerCameras).
drummer_cameras = [ ]
if ( $imported_drummer_mocap = 1 )
    if StructureContains struct{structure=element,drummercameras}
        GetArraySize ( <element> . drummercameras )
        camera_count = <array_size>
        if ( <camera_count> > 0 )
            camera_i = 0
            begin
                AddArrayElement {
                    array = <drummer_cameras>
                    element = ( <element> . drummercameras [ <camera_i> ] . anim )
                }
                drummer_cameras = <array>
                camera_i = ( <camera_i> + 1 )
            repeat <camera_count>
        endif
    endif
endif
return imported_converted = { characters = <characters> cameras = <cameras> Commands = [ ] imported_drummer_cameras = <drummer_cameras> }
endscript

// A camera list of an old-format clip added to <cameras> from slot <offset> (slots past 9 left out).
script imported_clip_cameras_add
RequireParams struct{[n:cameras,camera_list,offset],all}
GetArraySize <camera_list>
camera_count = <array_size>
if ( <camera_count> > 0 )
    camera_i = 0
    begin
        camera = ( <camera_list> [ <camera_i> ] )
        slot = ( <camera_i> + <offset> )
        if ( <slot> < 10 )
            AddArrayElement {
                array = <cameras>
                element = { slot = <slot> name = ( <camera> . name ) anim = ( <camera> . anim ) }
            }
            cameras = <array>
        endif
        camera_i = ( <camera_i> + 1 )
    repeat <camera_count>
endif
return cameras = <cameras>
endscript

// The drummer's capture cameras on his own mocap cameras (Drummer_Mocap01 / 02, the camera notes 25 / 26: the drummer's
// musicianN_mocap_lock_target_01 / 02), from his start node, as WoR's start_drummer_cameras puts its looping ones and
// GH Metallica's ClipPlayDrummerCamera put these (WoR's own ClipPlayDrummerCamera names lock targets it never makes).
script imported_play_drummer_cameras
RequireParams struct{[n:anims],all}
GetArraySize <anims>
camera_count = <array_size>
if ( <camera_count> = 0 )
    return
endif
GetPakManCurrent struct{map=zones}
found = 0
if ( $g_band_use_alt_positions = 1 )
    ExtendCrc <pak> "_TRG_Waypoint_Drummer_Alt_Start" out = start_node_crc
    if DoesWaypointExists waypoint = <start_node_crc>
        found = 1
    endif
endif
if ( <found> = 0 )
    ExtendCrc <pak> "_TRG_Waypoint_Drummer_Start" out = start_node_crc
endif
// The drummer's camera <i> on his mocap camera <i> as GH Metallica's C gave it (ClipPlayDrummerCamera's index counted
// from 0: its camera 0 named drummer_mocap_lock_target_00, which no game makes, so a drummer clip's first camera was
// never seen, its second was Drummer_Mocap01, and Drummer_Mocap02 kept the loop's; local_docs/108 section 18).
camera_i = 1
begin
    if ( <camera_i> < <camera_count> )
        if ( <camera_i> < 3 )
            get_musician_mocap_lock_target name = drummer camera = <camera_i>
            momentcamera_playanim anim = ( <anims> [ <camera_i> ] ) start_node_crc = <start_node_crc> lock_target = <lock_target>
        endif
    endif
    camera_i = ( <camera_i> + 1 )
repeat <camera_count>
endscript

// The singer with a guitar (local_docs/108 section 14; the patches' notes above PatchSingerGuitarBuild). In Quickplay,
// an imported song of $imported_vocalist_guitar_songs (its capture's singer plays a guitar): chosen at
// persistent_band_prepare_for_song's start, until its end.
script imported_vocalist_guitar_prepare
Change imported_vocalist_guitar_now = 0
gamemode_gettype
if NOT ( <type> = quickplay )
    return
endif
if NOT GotParam struct{song}
    return
endif
// 1 a guitar, 2 a bass (the converter's vocalist_bass).
if StructureContains structure = $imported_vocalist_guitar_songs <song>
    Change imported_vocalist_guitar_now = ( $imported_vocalist_guitar_songs . <song> )
endif
// a [song] block's singer with a guitar while its game's band or guests are on (local_docs/174 step 3)
if ScriptExists struct{imported_band_song_on}
    imported_band_song_on song = <song>
    if ( ( <on> = 1 ) AND ( <singer> > 0 ) )
        Change imported_vocalist_guitar_now = <singer>
    endif
endif
endscript

// A vocalist's part while the song's singer plays a guitar: GH5's vocals_and_guitar with a mic, or (built) what
// create_band_member stores for it, a guitar with a mic.
script imported_vocalist_guitar_part
if ( $imported_vocalist_guitar_now = 0 )
    return
endif
if NOT GotParam struct{part}
    return
endif
if NOT ( <part> = vocals )
    return
endif
if GotParam struct{built}
    if ( $imported_vocalist_guitar_now = 2 )
        return struct{part=bass,has_mic=1}
    endif
    return struct{part=guitar,has_mic=1}
endif
return struct{part=vocals_and_guitar,has_mic=1}
endscript

// setup_character_anims' member for band member <name>: rhythm when it is the singer with a guitar and a rhythm member
// exists for the song (PatchSingerAnimMember).
script imported_singer_anim_member
persistent_band_get_index_from_object_id object = <name>
if NOT GotParam struct{index}
    return
endif
if NOT imported_singer_with_guitar index = <index>
    return
endif
if get_anim_struct_member anim_struct = <anim_struct> loading_into_song = <loading_into_song> member = rhythm
    return imported_anim_member = rhythm
endif
endscript

// Band member <index> is the singer with a guitar: stored as a guitar while its player sings.
script imported_singer_with_guitar
RequireParams struct{[n:index],all}
data = ( $g_persistent_band_data [ <index> ] )
if NOT ( ( ( <data> . instrument ) = guitar ) OR ( ( <data> . instrument ) = bass ) )
    return struct{false}
endif
player = ( <data> . player )
if ( <player> < 1 )
    player = ( <index> + 1 )
endif
GetPlayerInfo <player> part
if ( <part> = vocals )
    return struct{true}
endif
return struct{false}
endscript

// A song's clip that is played (our Band_PlayClip, after its drop checks; local_docs/107 section 5): its members with
// an animation marked as an imported song's motion capture (capture 1) or not (0). A capture: a
// clip in the old format (converted = 1, imported_clip_from_old: our importer's GH Metallica / GH Van Halen songs) or a
// song whose props name a mocap_anim_pak (GH Van Halen's and GH Metallica's songs with a capture, the community's GH
// Van Halen export among them; none of WoR's own). The marks are the song's: another song starts them again.
script imported_mark_capture_clip
RequireParams struct{[n:element],all}
// The song as the game's own scripts take it in a song (a bare $current_song, which they never read, crashed the next
// parameter lookup: 2026-12-04, ghwor_1123 / 1124).
Playlist_GetCurrentSong
imported_song = <current_song>
if NOT ( $imported_capture_song = <imported_song> )
    Change imported_capture_song = <imported_song>
    imported_i = 0
    begin
        SetArrayElement ArrayName = imported_capture_members GlobalArray index = <imported_i> newvalue = 0
        imported_i = ( <imported_i> + 1 )
    repeat 4
endif
capture = 0
if ( <converted> = 1 )
    capture = 1
elseif FastStructureContains structure = $gh_songlist_props name = <imported_song>
    if StructureContains structure = ( $gh_songlist_props . <imported_song> ) mocap_anim_pak
        capture = 1
    endif
endif
if StructureContains struct{structure=element,characters}
    GetArraySize ( <element> . characters )
    imported_count = <array_size>
    if ( <imported_count> > 0 )
        imported_i = 0
        begin
            if StructureContains structure = ( <element> . characters [ <imported_i> ] ) anim
                imported_member = ( <element> . characters [ <imported_i> ] . name )
                member_index = 4
                if ( <imported_member> = guitarist )
                    member_index = 0
                elseif ( <imported_member> = bassist )
                    member_index = 1
                elseif ( <imported_member> = vocalist )
                    member_index = 2
                elseif ( <imported_member> = drummer )
                    member_index = 3
                endif
                if ( <member_index> < 4 )
                    imported_mark = <capture>
                    if ( <capture> = 1 )
                        if ( <member_index> < 3 )
                            imported_capture_cameras anim = ( <element> . characters [ <imported_i> ] . anim )
                        endif
                    endif
                    SetArrayElement ArrayName = imported_capture_members GlobalArray index = <member_index> newvalue = <imported_mark>
                endif
            endif
            imported_i = ( <imported_i> + 1 )
        repeat <imported_count>
    endif
endif
endscript

// A capture member's mark by the cameras its clip's anim has (local_docs/164): 4 none, 5 its _c01, 6 its _c02, 7 both.
// GH Van Halen's clips have no member cameras (Pretty Woman: GBSD_G_pretty01 without _c01 / _c02): a mocap camera
// locked to a lock target nothing animated showed the stage from under the drum kit.
script imported_capture_cameras
SetSearchAllAssetContexts
imported_mark = 4
ExtendCrc <anim> "_c01" out = imported_cam
if anim_animexists anim = <imported_cam>
    imported_mark = ( <imported_mark> + 1 )
endif
ExtendCrc <anim> "_c02" out = imported_cam
if anim_animexists anim = <imported_cam>
    imported_mark = ( <imported_mark> + 2 )
endif
return imported_mark = <imported_mark>
endscript

)qb";

}  // namespace

void SetSongMocap(bool on) {
  g_song_mocap = on;
}

void SetSkipIntro(bool on) {
  g_skip_intro = on;
}

void SetOnlineMenus(bool on) {
  g_online_menus = on;
}

std::vector<std::string_view> PatchedScripts(bool with_imports) {
  g_with_imports = with_imports;  // create_band_member's imported characters' part (PatchCreateBandMember)
  std::vector<std::string_view> names;
  for (const Patcher& p : kPatchers) {
    if (with_imports || p.always) names.push_back(p.name);
  }
  return names;
}

bool Patch(std::string_view name, std::span<const uint8_t> body, qb::Script& out, std::string* error) {
  const Patcher* patcher = nullptr;
  for (const Patcher& p : kPatchers) {
    if (p.name == name) patcher = &p;
  }
  if (!patcher) {
    if (error) *error = "not a script we change";
    return false;
  }
  std::string source, e;
  std::vector<uint8_t> again;
  if (!qb::Source(body, source, &e) || !qb::Compile(source, again, &e)) {
    if (error) *error = "its bytecode not read: " + e;
    return false;
  }
  if (!std::equal(again.begin(), again.end(), body.begin(), body.end())) {
    if (error) *error = "its bytecode not read back as it is";
    return false;
  }
  Text text(source);
  try {
    patcher->patch(text);
  } catch (const Missing& m) {
    if (error) *error = "a line not found: " + m.line;
    return false;
  }
  const std::string joined = text.Joined();
  out = {};
  if (!qb::Compile(joined, out.body, &e)) {
    if (error) *error = "not compiled with our lines: " + e;
    return false;
  }
  out.name = std::string(name);
  out.key = qb::Key(name);
  out.checksum = qb::Crc(std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(joined.data()), joined.size()));
  return true;
}

// Each player's own notes' colours (src/player_gem_colors.cpp, docs/technical/gem-colors.md): a player's copies of the
// materials its lanes are drawn with, each made as the game's create_multipass_materials makes the original. $ghwor_gem_ask
// says whether there is anything to make (2: and the copies' heap first), $ghwor_gem_done takes them in; both are
// answered by the host.
constexpr std::string_view kGemColorScripts = R"qb(
script ghwor_gem_copies
RequireParams struct{[n:player],all}
Change ghwor_gem_player = <player>
Change ghwor_gem_drums = 0
if PlayerInfoEquals <player> part = drum
    Change ghwor_gem_drums = 1
endif
ask = $ghwor_gem_ask
if ( <ask> = 2 )
    MemPushContext struct{bottomupheap}
    MemInitHeap name = "heap_ghwor_colors" size = 2097152
    MemPopContext
endif
if NOT ( <ask> = 0 )
    count = $ghwor_gem_count
    i = 0
    begin
        made = ( $ghwor_gem_copy [ <i> ] )
        first = ( $ghwor_gem_first [ <i> ] )
        create_materials_from_list materials = ingame_materials material_to_clone = ( $ghwor_gem_from [ <i> ] ) cloned_material_name = <made> async = 0
        if NOT ( <made> = <first> )
            SetMaterialPass base = <first> pass = <made>
        endif
        i = ( <i> + 1 )
    repeat <count>
endif
done = $ghwor_gem_done
endscript
)qb";

bool CompileOwn(std::vector<qb::Script>& out, std::string* error, bool with_imports) {
  if (!qb::CompileFile(kMenuScripts, out, error)) return false;
  if (!qb::CompileFile(kOnlineScripts, out, error)) return false;
  if (!qb::CompileFile(kSongScripts, out, error)) return false;
  if (!qb::CompileFile(kSongListScripts, out, error)) return false;
  if (!qb::CompileFile(kCustomSettingsScripts, out, error)) return false;
  if (!qb::CompileFile(kCalibrationScripts, out, error)) return false;
  if (!qb::CompileFile(kVenueDrawScripts, out, error)) return false;
  if (!qb::CompileFile(kPlayerSlotScripts, out, error)) return false;
  if (!qb::CompileFile(kGemColorScripts, out, error)) return false;
  if (!qb::CompileFile(kOwnMenuScripts, out, error)) return false;
  if (!with_imports) return true;
  return qb::CompileFile(kOwnScripts, out, error) && qb::CompileFile(kBandScripts, out, error) &&
         qb::CompileFile(kVenueScripts, out, error);
}

}  // namespace imported_scripts
