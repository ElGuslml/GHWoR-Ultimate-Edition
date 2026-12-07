// Venues imported from other Guitar Hero games (local_docs/95; work in progress on feat/imported-venues).
//
// The launcher converts a venue's zone pak from the player's own files of the other game into WoR's layout (scenes'
// mesh records, Havok collision as WoR's stub; local_docs/95) and writes it into that game's mod pack, with the
// definitions beside it:
//   files\data\zones\<zone>.pak.xen                 the venue (Z_Vegas.pak.xen), not compressed: the zone loader
//                                                   opens data\zones\<zone>.pak.xen first, and the game's own zones
//                                                   only through compress.toc's entries (data\compressed\ZONES)
//   files\data\zones\imported_venues_<game>.txt      "[venue]" blocks of key=value lines:
//     id     the venue's key in LevelZones, the source game's own (load_z_vegas); a key WoR has is left out
//     zone   the zone, its pak's name (Z_Vegas)
//     name   the menus' text (UTF-8); title_qs: WoR's localized string of it, its key in hex (GH5's venue names are
//            in WoR's strings in its five languages: Neon Oasis = EAB93C80), shown instead when given
//     game   the source game (gh5, bh, ...): where the menu lists it
//     crowd_config  the impostor crowd's layout its billboards were made for, a config WoR holds
//            (crowd_config_nojiggle_2x_1536_xenon for GH5's and Band Hero's: 8 peds; WoR's own is 4)
//     visualizer  1: its screens show the visualizer in its own game (that game's venues_requiring_visualizer)
//     tone_map    its own game's tone map LUT ("tex\LUTs\lut_desat_gritty_warmHi_coolLo_dnc.dds"), in WoR's z_in_game or in
//            the zone's pak (a .tex of the converter's when WoR lacks it); "none": its game has no LUT (GH Metallica),
//            the tone map is turned off there (WoR's lut_default, an S-curve, darkened its dark scenes; local_docs/104
//            "The beams, the fog and the darkness")
//     encore_stream  1: its game's encore sound, the 5.1 stream "<zone>_encore", is in the pack's
//            files\data\streams\imported_encores_<game>.fsb.xen (with its index, .dat.xen)
//     encore  1 (or absent: GH5's and Band Hero's packs before it): the encore changes the stage (nodes made or killed on
//            the encore's progress flags), so the venue is listed twice: <name> and <name> (Encore), the second with the
//            id <id>_encore (local_docs/110 "Normal and encore"); 0: listed once
//     saturation  its own game's screen saturation (GH Metallica's MetallicaFX, Default_TOD_Manager's bright_sat: 0.6),
//            our Venue_ScreenFX puts on WoR's Brightness___Saturation with it (WoR's is off: 1.0)
// The launcher's Mods > Stage gives each game's imported venues a brightness (imported_venue_brightness_<game>, 80-200
// %, 100 = as converted): the same Brightness___Saturation's brightness, a multiplier of the 3D scene's colors (the
// highway and the HUD are drawn after it). GH Metallica's venues are dark in WoR (Gustavo, local_docs/104 "The
// brightness").
// The pak has the zone's 2D crowd as WoR names it, <zone>_2D_crowd_models (GH5's <zone>_crowd_models), in a QB file of
// its own. At the start, from the imported characters' hook at LoadArchive (src/imported_characters.cpp; before
// memory_create_zone_maps makes the zones' map from GHZones), each venue whose pak is there gets:
//   LevelZones.<id>      {zone = <zone>, name = "<zone>", title = <name>}: Load_Venue loads "<zone>.pak" by it
//   LevelZones.<id>_encore  the same for its encore stage (encore=1): another entry loading the same zone
//                        (both with an unnamed in_the_round with in_the_round=1, as GH Metallica's round venues)
//   GHZones.<zone>       a copy of GHZones.Z_PunkStage with its name: the zone's budgets (Common_GH_Zone_Params)
// and our scripts read (src/imported_scripts.cpp):
//   imported_venue_ids   {<id> = 1, ...}: is_venue_unlocked says unlocked (no tag of theirs in the save)
//   imported_venue_menu  {wor_text = "GH WoR", games = [{id, text, venues = [{id, text}]}]}: the venue menu by game
//   imported_venue_crowd_configs  {<zone> = <crowd_config>, ...}: create_crowd_models' layout for the zone
//   imported_venue_encore_zones  {<id>_encore = 1, ...}: the entries (LevelZones keys, $current_level) that play their
//                        encore transition at their first song, then their encore stage (restartencore), as GH5 after
//                        an encore; the venue's normal entry plays its normal stage (as its own game's Quickplay)
//   imported_venue_encore_post2  {<id>_encore = 1, ...}: the encore entries whose stage is made on LS_ENCORE_POST2,
//                        not LS_ENCORE_POST (encore_flag=LS_ENCORE_POST2: GH Metallica's Tushino, its S&M orchestra;
//                        local_docs/110 "The orchestra")
//   imported_common_encore_transition  GH5's Common_Encore_Transition, its encore's common steps (WoR's ends the song)
//   imported_venue_visualizer_zones  {<zone> = 1, ...}: create_visualizer keeps the visualizer for it (WoR's own list,
//                        venues_requiring_visualizer, names WoR's zones only), drawn into the zone's
//                        OG_visualizer.dds as in its own game
//   imported_venue_zones  {<zone> = 1, ...}: every imported venue's zone; our Venue_ScreenFX leaves WoR's godray off
//                        for them (GH5 and Band Hero never turn it on)
//   imported_venue_jumbotrons  {<zone> = <texture>, ...}: the screens' texture the jumbotron (create_jumbotron: the
//                        band's close-up cameras on the venue's screens) draws into, the venue's own game's
//                        (GH Van Halen's tex\JumboTronScreen_D.dds; WoR's and GH5's tex\zones\Metalfest\
//                        JG_MF_TVScreen_D.dds, the definitions' jumbotron=). Without it GH Van Halen's screens showed
//                        their bars (local_docs/102)
//   imported_venue_colors  {<zone> = {saturation = <float>, brightness = <float>}, ...}: our Venue_ScreenFX puts WoR's
//                        Brightness___Saturation on with them (a zone is there when either is not 1);
//                        imported_color_applied: 1 while it is on, so the next venue without one gets WoR's (off) back.
//                        The saturation softens GH Metallica's lightshow's colored lights as its own game does
//                        (Gustavo, local_docs/104 "The colors")
//   imported_venue_tone_maps  {<zone> = "<LUT>", ...}: our Venue_ScreenFX applies it (WoR's gives lut_default), run
//                        also from enable_bg_viewport_properties as GH5 does (imported_screen_fx_applied: 1 after an
//                        imported venue's, so the next WoR venue gets WoR's own back)
//   imported_venue_no_tone_map  {<zone> = 1, ...}: our Venue_ScreenFX turns the tone map off (Tone_Map on = 0: no LUT);
//                        imported_tone_map_off: 1 while it is off, so the next venue with a LUT turns it on again (WoR's
//                        own scripts never pass `on`, and the effect keeps what it was given last)
//   imported_venue_encore_streams  {<zone> = 1, ...}: our Preload_Encore_Event_Stream preloads "<zone>_encore" (GH5's
//                        and Band Hero's name) for it; WoR's preloads its rocker's transformation
//   imported_encore_banks  ["streams/imported_encores_<game>", ...]: the banks there are, loaded (LoadFSB) the first
//                        time one is needed (imported_encore_banks_loaded: 0, then 1)
//   imported_venue_own_cameras  1 (ghwor_imported_venue_own_cameras): our CameraCuts_SetArrayPrefix gives the songs'
//                        animated cameras (mocap, moments) the venue's own shots too; a camera the venue lacks is
//                        its nearest own shot either way, never WoR's default_cameras_* (local_docs/107)
//   imported_crowd_peds  {crowd1 = 1 .. crowd16 = 1}: our create_crowd_models makes g_crowd_members the config's
//                        2D peds (crowd1..crowdN) and the 3D crowd's members (crowd_control animates that list; WoR's
//                        lists 4 2D peds, and GH5's config's peds 5-8 stood in their bind pose)
// They are not put into LevelZoneArray: setup_generalvenuetags adds every venue there to the save's
// globaltag_checksum (the imported characters' damaged-save trap, local_docs/87), so the saves stay as they are with
// or without them, and the game's own lists (the random venue, Party Play's pause menu) never name them.
//
// ghwor_imported_venues = false: nothing of theirs is added (the game as it ships).

#include "imported_venues.h"

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/filesystem/vfs.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/ppc/context.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xmemory.h>

#include <algorithm>
#include <bit>
#include <cstdlib>
#include <cstring>
#include <atomic>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "guest_qb.h"

REXCVAR_DEFINE_BOOL(ghwor_imported_venues, true, "GHWoR",
                    "Load the venues the launcher imported from other Guitar Hero games (data\\zones\\"
                    "imported_venues_<game>.txt and their zone paks): the band lobby's venue menu lists them by game. "
                    "false = not loaded");

REXCVAR_DEFINE_BOOL(ghwor_imported_encore_intro, true, "GHWoR",
                    "An imported venue plays its encore transition (its own game's animation) at its first song; "
                    "false = it starts with its stage as after the encore (restartencore, the transition GH5 plays "
                    "for a song after the encore)");

REXCVAR_DEFINE_BOOL(ghwor_imported_venue_own_cameras, true, "GHWoR",
                    "In an imported venue the songs' own animated cameras (the mocap and band moment cameras, "
                    "made for their own game's stage) become the venue's own shots of the same band member (or its "
                    "stage shots for a moment): only the venue's cameras are used. The transitions' cameras stay "
                    "(the song outro's celebration). false = the songs' animated cameras as in WoR's venues (a "
                    "camera the venue lacks is the venue's nearest shot either way)");

REXCVAR_DEFINE_STRING(imported_venues_off, "", "GHWoR",
                      "The imported venues left out of the game (the launcher's switches): their ids in the "
                      "definitions (load_z_vegas, ...), separated by |");

REXCVAR_DEFINE_INT32(ghwor_zone_heap_extra_mb, 4, "GHWoR",
                     "MiB added to heap_zones (31.88 MiB, the heap the venue's zone pak is loaded into) when the game "
                     "creates it, taken from its other memory (the bottom-up heap): room for an imported venue larger "
                     "than WoR's own largest zone (GH Metallica's Ice Cave with its crowd's sounds); 0-16, 0 = the "
                     "console's size. The engine's Windows build has 36 MB");

// Each game's imported venues' brightness (the launcher's Mods > Stage, a row under each game's venues).
#define IMPORTED_VENUE_BRIGHTNESS(game, name)                                                                      REXCVAR_DEFINE_INT32(imported_venue_brightness_##game, 100, "GHWoR",                                                                 "The brightness of the venues imported from " name ", in percent (80-200; 100 = as "                           "converted): a multiplier of the 3D scene's colors (the screen effect Brightness___"                              "Saturation), not of the highway or the HUD")
IMPORTED_VENUE_BRIGHTNESS(ghm, "GH Metallica");
IMPORTED_VENUE_BRIGHTNESS(gh5, "GH5");
IMPORTED_VENUE_BRIGHTNESS(bh, "Band Hero");
IMPORTED_VENUE_BRIGHTNESS(ghvh, "GH Van Halen");
#undef IMPORTED_VENUE_BRIGHTNESS

namespace imported_venues {
namespace {

using namespace guest_qb;

// The source games, in release order (the menu's order; src/imported_characters.cpp's kGames).
constexpr std::pair<const char*, const char*> kGames[] = {
    {"gh3", "GH III"}, {"gha", "GH Aerosmith"}, {"ghwt", "GH World Tour"}, {"ghm", "GH Metallica"},
    {"ghsh", "GH Smash Hits"}, {"gh5", "GH5"}, {"bh", "Band Hero"}, {"ghvh", "GH Van Halen"},
};

constexpr char kZonesFolder[] = "game:\\data\\zones\\";
constexpr char kStreamsFolder[] = "game:\\data\\streams\\";

// heap_zones' size: memory_get_heap_sizes' (31 MB + 900 KB) and what GHWoRZoneHeapRoomHook adds.
uint64_t ZoneHeapBytes() {
  return 31ull * 1024 * 1024 + 900 * 1024 +
         (uint64_t(std::clamp<int32_t>(REXCVAR_GET(ghwor_zone_heap_extra_mb), 0, 16)) << 20);
}
// The WoR zone whose GHZones entry ours copy (Common_GH_Zone_Params: every stage of the game's has those budgets).
constexpr char kLikeZone[] = "Z_PunkStage";

struct Venue {
  std::map<std::string, std::string> fields;
  std::string Get(const char* key) const {
    auto it = fields.find(key);
    return it == fields.end() ? std::string() : it->second;
  }
};

// A game's definitions (imported_venues_<game>.txt) appended to `out`.
void ReadDefinitions(rex::filesystem::VirtualFileSystem* fs, const std::string& game, std::vector<Venue>& out) {
  const std::string text =
      ReadGameFile(fs, (std::string(kZonesFolder) + "imported_venues_" + game + ".txt").c_str(), 1u << 20);
  size_t at = 0;
  bool in_block = false;
  while (at < text.size()) {
    size_t end = text.find('\n', at);
    if (end == std::string::npos) end = text.size();
    std::string line = Trim(text.substr(at, end - at));
    at = end + 1;
    if (line.empty() || line[0] == '#') continue;
    if (line.front() == '[') {
      in_block = line == "[venue]";
      if (in_block) {
        out.push_back({});
        out.back().fields["game"] = game;
      }
      continue;
    }
    const size_t eq = line.find('=');
    if (eq == std::string::npos || !in_block) continue;
    out.back().fields[Trim(line.substr(0, eq))] = Trim(line.substr(eq + 1));
  }
}

// A component appended to a struct already in memory (its last component's next set once the node is whole).
bool AppendComponent(uint8_t* base, Arena& arena, uint32_t s, uint32_t key, uint8_t type, uint32_t value) {
  uint32_t link = s + 4;
  for (int guard = 0; L32(base, link) && guard < 100000; ++guard) link = L32(base, link) + 12;
  if (L32(base, link)) return false;
  const uint32_t node = arena.Alloc(16);
  if (!node) return false;
  S32(base, node, 0x00010000 | (uint32_t(type) << 8));
  S32(base, node + 4, key);
  S32(base, node + 8, value);
  std::atomic_thread_fence(std::memory_order_release);
  S32(base, link, node);
  return true;
}

// A struct global's struct (0 when there is none of that name).
uint32_t GlobalStruct(const uint8_t* base, std::string_view name) {
  const uint32_t node = GlobalNode(base, QbKey(name));
  return node && base[node + 2] == kTypeStruct ? L32(base, node + 12) : 0;
}

// A venue's text: the localized string WoR has for it (title_qs, its key in hex: the game's text in the player's
// language), else its name (UTF-8), else its zone.
void AddTitle(uint8_t* base, Arena& arena, StructBuilder& s, uint32_t key, const Venue& v) {
  const std::string qs = v.Get("title_qs");
  char* end = nullptr;
  const unsigned long qs_key = qs.empty() ? 0 : std::strtoul(qs.c_str(), &end, 16);
  if (qs_key && end && *end == '\0') {
    s.Add(key, kTypeLocalized, uint32_t(qs_key));
    return;
  }
  s.Add(key, kTypeWideString, GuestWideString(base, arena, v.Get("name").empty() ? v.Get("zone") : v.Get("name")));
}

// A game's brightness (imported_venue_brightness_<game>) as a factor, 0.8-2.0; 1 for a game without the setting.
float Brightness(const std::string& game) {
  int32_t percent = 100;
  if (game == "ghm") percent = REXCVAR_GET(imported_venue_brightness_ghm);
  if (game == "gh5") percent = REXCVAR_GET(imported_venue_brightness_gh5);
  if (game == "bh") percent = REXCVAR_GET(imported_venue_brightness_bh);
  if (game == "ghvh") percent = REXCVAR_GET(imported_venue_brightness_ghvh);
  return float(std::clamp(percent, 80, 200)) / 100.0f;
}

std::vector<std::string> SwitchedOff() {
  std::vector<std::string> ids;
  const std::string off = REXCVAR_GET(imported_venues_off);
  for (size_t a = 0; a <= off.size();) {
    size_t b = off.find('|', a);
    if (b == std::string::npos) b = off.size();
    if (b > a) ids.push_back(off.substr(a, b - a));
    a = b + 1;
  }
  return ids;
}

}  // namespace

bool Present(rex::filesystem::VirtualFileSystem* fs) {
  if (!fs || !REXCVAR_GET(ghwor_imported_venues)) return false;
  for (const auto& [game, text] : kGames) {
    if (fs->ResolvePath(std::string(kZonesFolder) + "imported_venues_" + game + ".txt")) return true;
  }
  return false;
}

int Register(rex::filesystem::VirtualFileSystem* fs, uint8_t* base, rex::memory::Memory* memory) {
  std::vector<Venue> venues;
  if (fs && REXCVAR_GET(ghwor_imported_venues)) {
    for (const auto& [game, text] : kGames) ReadDefinitions(fs, game, venues);
  }
  const uint32_t size = 4096 + 1536 * uint32_t(venues.size());
  const uint32_t block = memory->SystemHeapAlloc(size);
  if (!block) return -1;
  Arena arena(base, block, size);
  const uint32_t level_zones = GlobalStruct(base, "LevelZones");
  const uint32_t gh_zones = GlobalStruct(base, "GHZones");
  const uint32_t like = gh_zones ? Component(base, gh_zones, QbKey(kLikeZone)) : 0;
  const uint32_t like_struct = like && base[like + 2] == kTypeStruct ? L32(base, like + 8) : 0;
  if (!venues.empty() && (!level_zones || !like_struct)) {
    REXLOG_WARN("[imported venues] the game's LevelZones / GHZones.{} not found: no venue added", kLikeZone);
    venues.clear();
  }
  const std::vector<std::string> off = SwitchedOff();
  // The venues added, by game in kGames' order, each game's in the definitions' order.
  std::map<std::string, std::vector<const Venue*>> by_game;
  StructBuilder ids(base, arena);
  StructBuilder crowd_configs(base, arena);
  // The entries that play with their encore stage (our Transition_SelectTransition / Progression_SetProgressionNodeFlags,
  // src/imported_scripts.cpp), keyed by the LevelZones entry ($current_level): each venue whose encore changes its stage
  // is listed twice, normal and "(Encore)" (Gustavo, 2026-12-05; local_docs/110 "Normal and encore").
  StructBuilder encore_zones(base, arena);
  StructBuilder encore_post2(base, arena);
  StructBuilder visualizer_zones(base, arena);
  StructBuilder zones(base, arena);
  StructBuilder tone_maps(base, arena);
  StructBuilder no_tone_map(base, arena);
  StructBuilder colors(base, arena);
  StructBuilder jumbotrons(base, arena);
  StructBuilder encore_streams(base, arena);
  // The 2D crowd's peds by name (crowd1 .. crowd16) for our create_crowd_models' rebuild of g_crowd_members
  // (imported_crowd_members_update): crowd_control animates the members of that list, WoR's 4 2D peds (crowd1..crowd4)
  // and its 3D crowd's; a config of 8 (GH5's) left crowd5..crowd8 in their bind pose. (g_crowd_members itself is not
  // loaded yet here: guitar_crowd_animation.qb comes later.)
  StructBuilder crowd_peds(base, arena);
  for (int k = 1; k <= 16; ++k) crowd_peds.Add(QbKey("crowd" + std::to_string(k)), kTypeInteger, 1);
  const uint32_t locked = GlobalArray(base, "Preset_Musician_Profiles_Locked");
  const uint32_t empty_word = locked && L32(base, locked + 4) == 0 ? L32(base, locked) : 0x00010000;
  int added = 0, switched_off = 0;
  std::set<const Venue*> with_encore;
  for (const Venue& v : venues) {
    const std::string id = v.Get("id"), zone = v.Get("zone");
    if (id.empty() || zone.empty()) {
      REXLOG_WARN("[imported venues] a [venue] of {} without id or zone left out", v.Get("game"));
      continue;
    }
    if (std::find(off.begin(), off.end(), id) != off.end()) {
      ++switched_off;
      continue;
    }
    if (Component(base, level_zones, QbKey(id)) || Component(base, gh_zones, QbKey(zone))) {
      REXLOG_INFO("[imported venues] {} ({}) left out: the game has a venue of that key", id, zone);
      continue;
    }
    const rex::filesystem::Entry* pak = fs->ResolvePath(std::string(kZonesFolder) + zone + ".pak.xen");
    if (!pak) {
      REXLOG_WARN("[imported venues] {} left out: its pak ZONES\\{}.pak.xen is not there", id, zone);
      continue;
    }
    // heap_zones holds one slot the size of the largest zone pak (rounded up to 4 KB) and must keep 50 KB free
    // (memory_create_zone_maps); a larger pak crashed the boot (local_docs/110 "The zone slot").
    if ((pak->size() + 4095) / 4096 * 4096 > ZoneHeapBytes() - 50 * 1024) {
      REXLOG_WARN("[imported venues] {} left out: its pak ({} bytes) does not fit heap_zones ({} bytes, "
                  "ghwor_zone_heap_extra_mb {})", id, pak->size(), ZoneHeapBytes(),
                  REXCVAR_GET(ghwor_zone_heap_extra_mb));
      continue;
    }
    const std::string title = v.Get("name").empty() ? zone : v.Get("name");
    StructBuilder entry(base, arena);
    entry.Add(QbKey("zone"), kTypeName, QbKey(zone));
    entry.Add(QbKey("name"), kTypeString, GuestString(base, arena, zone));
    AddTitle(base, arena, entry, QbKey("title"), v);
    // GH Metallica's in-the-round venues (Meadowlands, The Forum): its LevelZones' flag, read by our
    // Progression_SetProgressionNodeFlags for a round song (local_docs/115).
    if (v.Get("in_the_round") == "1") entry.Add(0, kTypeName, QbKey("in_the_round"));
    const uint32_t params = CloneStruct(base, arena, like_struct, {},
                                        {{QbKey("name"), kTypeString, GuestString(base, arena, zone)}});
    if (arena.failed() || !params || !AppendComponent(base, arena, level_zones, QbKey(id), kTypeStruct,
                                                      entry.address()) ||
        !AppendComponent(base, arena, gh_zones, QbKey(zone), kTypeStruct, params)) {
      REXLOG_WARN("[imported venues] no guest memory: {} and the venues after it not added", id);
      break;
    }
    ids.Add(QbKey(id), kTypeInteger, 1);
    // Its encore stage: a second entry loading the same zone (Load_Venue keeps a zone already loaded, so going from
    // one to the other loads nothing; the encore's progress flags are set at every song).
    if (v.Get("encore") != "0") {
      const std::string encore_id = id + "_encore";
      StructBuilder encore_entry(base, arena);
      encore_entry.Add(QbKey("zone"), kTypeName, QbKey(zone));
      encore_entry.Add(QbKey("name"), kTypeString, GuestString(base, arena, zone));
      AddTitle(base, arena, encore_entry, QbKey("title"), v);
      if (v.Get("in_the_round") == "1") encore_entry.Add(0, kTypeName, QbKey("in_the_round"));
      if (Component(base, level_zones, QbKey(encore_id))) {
        REXLOG_INFO("[imported venues] {} has no encore entry: the game has a venue {}", id, encore_id);
      } else if (arena.failed() || !AppendComponent(base, arena, level_zones, QbKey(encore_id), kTypeStruct,
                                                    encore_entry.address())) {
        REXLOG_WARN("[imported venues] no guest memory for {}'s encore entry", id);
      } else {
        ids.Add(QbKey(encore_id), kTypeInteger, 1);
        encore_zones.Add(QbKey(encore_id), kTypeInteger, 1);
        if (v.Get("encore_flag") == "LS_ENCORE_POST2") encore_post2.Add(QbKey(encore_id), kTypeInteger, 1);
        with_encore.insert(&v);
      }
    }
    if (v.Get("visualizer") == "1") visualizer_zones.Add(QbKey(zone), kTypeInteger, 1);
    zones.Add(QbKey(zone), kTypeInteger, 1);
    if (v.Get("encore_stream") == "1") encore_streams.Add(QbKey(zone), kTypeInteger, 1);
    if (v.Get("tone_map") == "none") {
      no_tone_map.Add(QbKey(zone), kTypeInteger, 1);
    } else if (!v.Get("tone_map").empty()) {
      tone_maps.Add(QbKey(zone), kTypeString, GuestString(base, arena, v.Get("tone_map")));
    }
    {
      float saturation = v.Get("saturation").empty() ? 1.0f : std::strtof(v.Get("saturation").c_str(), nullptr);
      if (!(saturation > 0.0f && saturation < 1.0f)) saturation = 1.0f;
      const float brightness = Brightness(v.Get("game"));
      if (saturation != 1.0f || brightness != 1.0f) {
        StructBuilder color(base, arena);
        color.Add(QbKey("saturation"), kTypeFloat, std::bit_cast<uint32_t>(saturation));
        color.Add(QbKey("brightness"), kTypeFloat, std::bit_cast<uint32_t>(brightness));
        colors.Add(QbKey(zone), kTypeStruct, color.address());
      }
    }
    if (!v.Get("jumbotron").empty()) {
      jumbotrons.Add(QbKey(zone), kTypeName, QbKey(v.Get("jumbotron")));
    }
    if (!v.Get("crowd_config").empty()) {
      crowd_configs.Add(QbKey(zone), kTypeName, QbKey(v.Get("crowd_config")));
    }
    by_game[v.Get("game")].push_back(&v);
    ++added;
    REXLOG_INFO("[imported venues] {} ({}, \"{}\") added to LevelZones and GHZones{}", id, zone, title,
                with_encore.count(&v) ? ", with its encore entry" : "");
  }
  // The encores' sounds' banks there are (the converter's files\data\streams\imported_encores_<game>), for our
  // Preload_Encore_Event_Stream's LoadFSB (as guitar_startup_spawned loads the game's own: "streams/sixchannelfiles").
  std::vector<uint32_t> banks;
  for (const auto& [game, text] : kGames) {
    const std::string bank = std::string("imported_encores_") + game;
    if (by_game.count(game) && fs->ResolvePath(std::string(kStreamsFolder) + bank + ".fsb.xen") &&
        fs->ResolvePath(std::string(kStreamsFolder) + bank + ".dat.xen")) {
      banks.push_back(GuestString(base, arena, "streams/" + bank));
      REXLOG_INFO("[imported venues] the encores' sounds of {}: streams\\{}", text, bank);
    }
  }
  // The menu's data: games in kGames' order.
  std::vector<uint32_t> game_structs;
  for (const auto& [game, text] : kGames) {
    auto it = by_game.find(game);
    if (it == by_game.end()) continue;
    std::vector<uint32_t> venue_structs;
    for (const Venue* v : it->second) {
      StructBuilder e(base, arena);
      e.Add(QbKey("id"), kTypeName, QbKey(v->Get("id")));
      AddTitle(base, arena, e, QbKey("text"), *v);
      venue_structs.push_back(e.address());
      if (with_encore.count(v)) {
        // "(Encore)" added by the menu's script (FormatText qs"%a %b": the title may be a localized string)
        StructBuilder enc(base, arena);
        enc.Add(QbKey("id"), kTypeName, QbKey(v->Get("id") + "_encore"));
        AddTitle(base, arena, enc, QbKey("text"), *v);
        enc.Add(QbKey("encore"), kTypeInteger, 1);
        venue_structs.push_back(enc.address());
      }
    }
    StructBuilder g(base, arena);
    g.Add(QbKey("id"), kTypeName, QbKey(std::string("imported_venues_") + game));
    g.Add(QbKey("text"), kTypeWideString, GuestWideString(base, arena, text));
    g.Add(QbKey("venues"), kTypeArray, MakeStructArray(base, arena, venue_structs, empty_word));
    game_structs.push_back(g.address());
  }
  StructBuilder menu(base, arena);
  menu.Add(QbKey("wor_text"), kTypeWideString, GuestWideString(base, arena, "GH WoR"));
  menu.Add(QbKey("games"), kTypeArray, MakeStructArray(base, arena, game_structs, empty_word));
  // GH5's Common_Encore_Transition, the encore transition's common steps (the encore cameras, play_intro, which brings
  // the highway in, the encore's crowd stream), for our Transition_GetProps in an imported venue with its encore
  // stage: WoR's own is its career transformations' (a moments camera, no play_intro, and EndWithScript =
  // end_song_after_transformation, which ends the song).
  auto step = [&](uint32_t time, const char* scr, uint32_t params) {
    StructBuilder e(base, arena);
    e.Add(QbKey("time"), kTypeInteger, time);
    e.Add(QbKey("scr"), kTypeName, QbKey(scr));
    if (params) e.Add(QbKey("params"), kTypeStruct, params);
    return e.address();
  };
  StructBuilder idle(base, arena);
  idle.Add(QbKey("anim"), kTypeName, QbKey("idle"));
  StructBuilder cut(base, arena);
  cut.Add(QbKey("prefix"), kTypeString, GuestString(base, arena, "cameras_encore"));
  cut.Add(0, kTypeName, QbKey("changenow"));
  StructBuilder no_params(base, arena);
  const std::vector<uint32_t> encore_steps = {
      step(0, "Crowd_AllPlayAnim", idle.address()), step(0, "Transition_StopRendering", 0),
      step(0, "Transition_CameraCut", cut.address()), step(0, "play_intro", no_params.address()),
      step(100, "Start_Preloaded_Encore_Event_Stream", 0), step(100, "Transition_StartRendering", 0)};
  StructBuilder common_encore(base, arena);
  common_encore.Add(QbKey("ScriptTable"), kTypeArray, MakeStructArray(base, arena, encore_steps, empty_word));
  common_encore.Add(0, kTypeName, QbKey("EndWithDefaultCamera"));
  common_encore.Add(0, kTypeName, QbKey("SyncWithNoteCameras"));
  if (arena.failed() || !SetGlobal(base, arena, QbKey("imported_venue_menu"), kTypeStruct, menu.address()) ||
      !SetGlobal(base, arena, QbKey("imported_common_encore_transition"), kTypeStruct, common_encore.address()) ||
      !SetGlobal(base, arena, QbKey("imported_venue_ids"), kTypeStruct, ids.address()) ||
      !SetGlobal(base, arena, QbKey("imported_venue_crowd_configs"), kTypeStruct, crowd_configs.address()) ||
      !SetGlobal(base, arena, QbKey("imported_venue_encore_zones"), kTypeStruct, encore_zones.address()) ||
      !SetGlobal(base, arena, QbKey("imported_venue_encore_post2"), kTypeStruct, encore_post2.address()) ||
      // the entry Load_Venue last loaded (our Load_Venue, src/imported_scripts.cpp: another entry of the same zone
      // loads it again)
      !SetGlobal(base, arena, QbKey("imported_loaded_level"), kTypeName, QbKey("none")) ||
      !SetGlobal(base, arena, QbKey("imported_venue_visualizer_zones"), kTypeStruct, visualizer_zones.address()) ||
      !SetGlobal(base, arena, QbKey("imported_venue_zones"), kTypeStruct, zones.address()) ||
      !SetGlobal(base, arena, QbKey("imported_venue_tone_maps"), kTypeStruct, tone_maps.address()) ||
      !SetGlobal(base, arena, QbKey("imported_venue_no_tone_map"), kTypeStruct, no_tone_map.address()) ||
      !SetGlobal(base, arena, QbKey("imported_tone_map_off"), kTypeInteger, 0) ||
      !SetGlobal(base, arena, QbKey("imported_venue_colors"), kTypeStruct, colors.address()) ||
      !SetGlobal(base, arena, QbKey("imported_color_applied"), kTypeInteger, 0) ||
      !SetGlobal(base, arena, QbKey("imported_venue_jumbotrons"), kTypeStruct, jumbotrons.address()) ||
      !SetGlobal(base, arena, QbKey("imported_screen_fx_applied"), kTypeInteger, 0) ||
      !SetGlobal(base, arena, QbKey("imported_venue_encore_streams"), kTypeStruct, encore_streams.address()) ||
      !SetGlobal(base, arena, QbKey("imported_encore_banks"), kTypeArray,
                 MakeArray(base, arena, kTypeString, banks, empty_word)) ||
      !SetGlobal(base, arena, QbKey("imported_encore_banks_loaded"), kTypeInteger, 0) ||
      !SetGlobal(base, arena, QbKey("imported_venue_encore_intro"), kTypeInteger,
                 REXCVAR_GET(ghwor_imported_encore_intro) ? 1 : 0) ||
      !SetGlobal(base, arena, QbKey("imported_venue_own_cameras"), kTypeInteger,
                 REXCVAR_GET(ghwor_imported_venue_own_cameras) ? 1 : 0) ||
      !SetGlobal(base, arena, QbKey("imported_crowd_peds"), kTypeStruct, crowd_peds.address())) {
    REXLOG_WARN("[imported venues] the data for our scripts not made");
    return -1;
  }
  if (!venues.empty()) {
    REXLOG_INFO("[imported venues] {} of {} venues added{}", added, venues.size(),
                switched_off ? " (" + std::to_string(switched_off) + " switched off in the launcher)" : "");
  }
  return added;
}

}  // namespace imported_venues

// --- the depth sort's room (hooks/imported_venues.toml) -------------------------------------------------------------
// sub_82646340 sorts a mesh's primitives by their distance (ToggleIntraMeshSorting: create_crowd_models' billboards)
// in an array of (index, distance) entries on its stack: 7996 bytes at r1 + 96, 999 entries, in a frame of 8192
// (GH5's own, sub_826589A8, has 12796 bytes, 1599). GH5's billboard meshes hold more: Cairo's wrote past its frame
// and the caller's to the job thread's stack top and the game crashed at a song's load (ghwor_731). For a mesh of more
// than 999 indices the function runs on a guest stack of the thread's own (kSortStack bytes, allocated at its first
// use), its frame placed so that the entries past 999 go into room above it; the exits put the thread's r1 back.
namespace {
constexpr uint32_t kSortEntries = 999;
constexpr uint32_t kSortStack = 128 * 1024;
constexpr uint32_t kSortFrame = 8192;
thread_local uint32_t t_sort_stack = 0;
thread_local uint32_t t_sort_saved_r1 = 0;
std::atomic<int> g_sort_logged{0};
}  // namespace

// [[midasm_hook]] 0x82646340 (sub_82646340's entry): r6 = the mesh's index count (the entries are at most that many).
void GHWoRMeshSortRoomHook(PPCRegister& r1, PPCRegister& r6) {
  if (r6.u32 <= kSortEntries || t_sort_saved_r1) {
    return;
  }
  if (!t_sort_stack) {
    rex::system::KernelState* kernel = rex::system::kernel_state();
    t_sort_stack = kernel && kernel->memory() ? kernel->memory()->SystemHeapAlloc(kSortStack) : 0;
    if (!t_sort_stack) {
      return;
    }
  }
  // Room above the frame for every entry (8 bytes each, from r1 + 96), at most most of the stack.
  const uint32_t need = (r6.u32 * 8 + 96 + 4095) & ~4095u;
  const uint32_t room = need > kSortFrame ? need - kSortFrame : 0;
  if (room + kSortFrame + 16 * 1024 > kSortStack) {
    return;   // more than the stack holds: left as the game has it
  }
  if (g_sort_logged.fetch_add(1, std::memory_order_relaxed) < 4) {
    REXLOG_INFO("[imported venues] a depth sort of {} indices (past the game's 999 entries) on a stack of its own",
                r6.u32);
  }
  t_sort_saved_r1 = r1.u32;
  r1.u64 = t_sort_stack + kSortStack - room;
}

// [[midasm_hook]] 0x826466C4 and 0x82646990 (sub_82646340, after its addi r1,r1,8192): the thread's r1 back.
void GHWoRMeshSortRoomExitHook(PPCRegister& r1) {
  if (t_sort_saved_r1) {
    r1.u64 = t_sort_saved_r1;
    t_sort_saved_r1 = 0;
  }
}

// The scene's culling job (sub_82648338, from sub_82649148 on the job workers) tests each object of type 4 or 512 on a
// render list whose mask (+60) meets the view's (r27) through its bounds at +76 (sub_825852A8 reads the sphere at
// [+76] + 16), and the draw submission (sub_82553208) reads [+76] + 0 for the visible ones. A GH5 / Band Hero
// LevelObject with a render method (Neon Oasis' Z_Vegas_Stage2, rendermethod stage2; 38 such nodes in 15 venues:
// godray, godrayonly, stage, stage2, spotlightreceiver) gets a render object of type 4 with +76 null in WoR, whose own
// venues put a render method on level geometry only. Its mask meets none of a song's usual views; Gustavo's Star Power
// in Neon Oasis brought one that does (ghwor_764: a read of guest 0x10). Such an object is taken as culled (the loop's
// count of culled objects, 0x82648448): not drawn in that view, as in every other (local_docs/95).
namespace {
std::atomic<uint32_t> g_no_bounds{0};
}  // namespace

// [[midasm_hook]] 0x826483D4 (sub_82648338, loc_826483D4: lwz r11,60(r31)): r31 = the object, type 4 or 512; r27 =
// the view's mask.
// A flexible particle system's emission (sub_826728C0, FlexibleParticleUpdate_module's job) takes each new particle
// from its system's own pool (sub_82671BF0) and writes it without checking the result; the pool gives none when it is
// full or its free list is out of range. GH Van Halen's venues' denser effects (up to ~1,560 particles alive against
// WoR's and GH5's 750 at most, created in loops through a whole song) reached that: a job thread wrote to guest 0x20
// in the middle of a song, once in a few runs (Dallas, New York City; ghwor_905, 910; local_docs/102). Without a
// particle the emission stops for that update, as when the system is full.
namespace {
std::atomic<uint32_t> g_no_particle{0};
}  // namespace

// [[midasm_hook]] 0x82672B98 (sub_826728C0, after bl sub_82671BF0: lbz r10,2707(r30)): r3 = the new particle or 0;
// true jumps to the emission loop's exit (0x826732BC).
bool GHWoRParticleSlotHook(PPCRegister& r3) {
  if (r3.u32 != 0) {
    return false;
  }
  const uint32_t n = g_no_particle.fetch_add(1) + 1;
  if (n <= 4 || n % 10000 == 0) {
    REXLOG_WARN("[imported venues] particles: a flexible system's pool gave no particle; its emission stops for this "
                "update ({} so far)", n);
  }
  return true;
}

bool GHWoRCullNoBoundsHook(PPCRegister& r27, PPCRegister& r31) {
  uint8_t* base = guest_qb::GuestBase();
  const uint32_t obj = r31.u32;
  if (!base || !obj || !(guest_qb::L32(base, obj + 60) & r27.u32) || guest_qb::L32(base, obj + 76)) {
    return false;
  }
  const uint32_t n = g_no_bounds.fetch_add(1) + 1;
  if (n <= 4 || n % 10000 == 0) {
    const uint32_t material = guest_qb::L32(base, obj + 48);
    REXLOG_WARN("[imported venues] culling: an object of type {} without bounds (material {:08X}, mask {:08X}) in a "
                "view of mask {:08X} taken as culled ({} so far)",
                (base[obj] << 8) | base[obj + 1],
                material && material < 0xF0000000u ? guest_qb::L32(base, material + 4) : 0,
                guest_qb::L32(base, obj + 60), r27.u32, n);
  }
  return true;
}

// [[midasm_hook]] 0x824EDE78 (MemInitHeap, sub_824EDDA8, at its call of sub_82392C68 with the heap's description at
// r1+96: +12 the name, a string (MemInitHeap name = "heap_zones"), +20 the size): heap_zones gets
// ghwor_zone_heap_extra_mb more (local_docs/110).
void GHWoRZoneHeapRoomHook(PPCRegister& r1) {
  const int32_t mb = std::clamp<int32_t>(REXCVAR_GET(ghwor_zone_heap_extra_mb), 0, 16);
  uint8_t* base = guest_qb::GuestBase();
  if (mb <= 0 || !base) {
    return;
  }
  const uint32_t name = guest_qb::L32(base, r1.u32 + 108);
  static constexpr char kHeap[] = "heap_zones";
  if (!name || std::memcmp(base + name, kHeap, sizeof(kHeap)) != 0) {
    return;
  }
  const uint32_t size = guest_qb::L32(base, r1.u32 + 116);
  guest_qb::S32(base, r1.u32 + 116, size + (uint32_t(mb) << 20));
  REXLOG_INFO("[imported venues] heap_zones: {} + {} MiB = {} bytes", size, mb, size + (uint32_t(mb) << 20));
}
