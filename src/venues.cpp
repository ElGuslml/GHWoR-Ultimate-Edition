// ghwor - the game's own venues switched off in the launcher (venues.h; local_docs/179 step 2,
// docs/technical/venues-off.md).
//
// The game asks is_venue_unlocked (venuelist.qb's LevelZones entry, the save's unlock tag) wherever it lists or picks a
// venue in Quickplay+ and Party Play: the band lobby's venue list (band_lobby_build_select_venue_submenu), its default
// (band_lobby_pick_default_venue: the current venue if unlocked, else the first unlocked one), Party Play's pause menu
// (freeplay_pause_generate_entries_venue) and its start (ui_create_freeplay draws again when the current venue is
// not unlocked), and the random draw (quickplay_choose_random_venue: the game's start, Party Play's changes, an online
// host's song). Our is_venue_unlocked (src/imported_scripts.cpp) answers false for a venue in ghwor_venues_off, so a
// switched-off venue is gone from all of them. The Quest loads its venues itself; an online friend's venue is played
// (net_songlist_continue_msg only checks that it exists).
//
// The thirteen venues are LevelZoneArray's entries without debug_only (viewer, load_z_Screenshot and load_z_GH6Intro
// have it); their names are the same in every language.

#include "venues.h"

#include "guest_qb.h"
#include "imported_venues.h"
#include "settings.h"
#include "web_settings.h"

#include <rex/logging/log_category.h>

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace guest_qb;

struct Venue {
  const char* key;  // LevelZones'
  const char* title;
};

constexpr Venue kVenues[] = {
    {"load_z_punkstage", "CBGB's"},
    {"load_z_riothouse", "Metallic Lab"},
    {"load_z_houseband", "Infernal Hall"},
    {"load_z_mansionstudio", "Paramourn Manor"},
    {"load_z_modular", "Rush - 2112"},
    {"load_z_epicstage", "Thorn Fortress"},
    {"load_z_festival", "Razorback Forest"},
    {"load_z_barbarian", "Serpent's Stronghold"},
    {"load_z_egypt", "The Stage of Kings"},
    {"load_z_finalbattle", "The Monument"},
    {"load_z_credits", "Beast Dethroned"},
    {"load_z_visualizer", "Wormhole"},
    {"load_z_cube", "Hypersphere"},
};

std::string Lower(std::string s) {
  std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return char(std::tolower(c)); });
  return s;
}

// The switched-off ids of the setting, in lower case.
std::vector<std::string> Off() {
  std::vector<std::string> out;
  const std::string list = ghwor::GetSettings().venues_off.Get();
  for (size_t a = 0; a <= list.size();) {
    size_t b = list.find('|', a);
    if (b == std::string::npos) b = list.size();
    if (b > a) out.push_back(Lower(Trim(list.substr(a, b - a))));
    a = b + 1;
  }
  return out;
}

}  // namespace

namespace wor_venues {

std::string NameOf(uint32_t level) {
  for (const Venue& v : kVenues) {
    if (QbKey(v.key) == level) return v.title;
  }
  return "";
}

uint32_t GlobalsBytes() { return 20 + 8 + 16 * uint32_t(std::size(kVenues)); }

bool SetGlobals(uint8_t* base, Arena& arena) {
  const std::vector<std::string> off = Off();
  std::vector<ghwor::web_settings::Item> all;
  for (const Venue& v : kVenues) all.push_back({v.key, v.title, ""});
  ghwor::web_settings::SetItems("ghwor.venues_off", std::move(all));
  std::vector<const Venue*> left_out;
  for (const Venue& v : kVenues) {
    if (std::find(off.begin(), off.end(), v.key) != off.end()) left_out.push_back(&v);
  }
  if (left_out.size() == std::size(kVenues) && imported_venues::Added() == 0) {
    REXLOG_WARN("[venues] every venue of the game switched off and no imported venue on: all of them kept");
    left_out.clear();
  }
  StructBuilder venues(base, arena);
  std::string names;
  for (const Venue* v : left_out) {
    venues.Add(QbKey(v->key), kTypeInteger, 1);
    names += (names.empty() ? "" : ", ") + std::string(v->title);
  }
  if (arena.failed() || !SetGlobal(base, arena, QbKey("ghwor_venues_off"), kTypeStruct, venues.address())) {
    REXLOG_WARN("[venues] ghwor_venues_off not made: every venue of the game kept");
    return false;
  }
  if (!left_out.empty()) {
    REXLOG_INFO("[venues] switched off in the launcher (out of the lobby, Party Play and the random venues): {}", names);
  }
  return true;
}

}  // namespace wor_venues
