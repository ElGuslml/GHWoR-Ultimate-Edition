// ghwor - "Custom Settings" in the song list's options (local_docs/174, docs/technical/custom-settings.md).
//
// The song's options (main_songlist_options) get an item of ours after "Play Song", in place of "Download Similar
// Songs" (the store is not here). It opens pages of the options panel of our own types, as the search's
// (src/song_search.cpp): ghwor_custom (the list of pages), ghwor_custom_modifiers (the game's cheats and All Strums,
// for the whole band or one player), ghwor_custom_speed (the song's speed, 50-200 % by 5, then to 500 % by 25). The
// scripts are src/imported_scripts.cpp's ghwor_cs_*; their data are the globals made here; All Strums's hooks are in
// the .cpp.
#pragma once

#include <cstdint>
#include <map>
#include <string>

namespace guest_qb {
class Arena;
}

namespace custom_settings {

// The guest memory SetGlobals needs.
uint32_t GlobalsBytes();

// The scripts' globals: ghwor_cs_on (the item shown), ghwor_cs_texts (in the game's language), ghwor_cs_all_strums
// (one value per player, 1-8: 0), ghwor_cs_player (whose modifiers the page shows: 0 the whole band), ghwor_cs_speed
// (100), ghwor_cs_main_options (the item list the panel shows, made again at each opening).
bool SetGlobals(uint8_t* base, guest_qb::Arena& arena);

// The scripts' texts by their names, in the game's language: the settings menu has Special Characters too
// (src/settings_menu.cpp).
std::map<std::string, std::string> MenuTexts();

// Once a frame on the game's main thread (GHWoRMainFrameHook): Special Characters' choices written into the launcher's
// options file once the scripts ask ($ghwor_cs_save).
void OnMainFrame();

}  // namespace custom_settings
