// Characters imported from other Guitar Hero games (local_docs/87; work in progress on feat/imported-characters).
//
// The launcher converts them from the player's own files into WoR's formats (RecompLauncher's character_import.cpp)
// and writes their pieces (skins, textures, skeletons) into an archive of our own per source game,
// pak\archive\cas_imported_<game>.pak and its .pab, with their definitions in cas_imported_<game>.txt, a mod pack of
// its own each (Mods\imported-<game>). guitar_startup_critical_loads loads the game's archives with the script
// function LoadArchive (sub_82508470); for 'pak\archive\cas_pieces.pak' (no cache) that only registers the archive
// with the archive manager (sub_82507B48, which appends the archive's 44-byte record to the manager's vector at +12).
// Just before that call (0x825084CC), when the path is cas_pieces', each of our archives there is registered the same
// way, first, and its definitions' characters go into the game's lists (below). The manager's vector has the room
// its script function asks for (4) and never grows, so GHWoRImportedArchiveRoomHook adds a record for each of ours
// when the manager is made. Two more hooks keep the game whole with them: the save's checksum
// (GHWoRImportedChecksumHook) and the `_default` animation of their skeletons (GHWoRImportedDefaultAnimHook). The
// instruments a player chooses for them in the Rocker Creator are kept outside the save by src/imported_edits.cpp
// (GHWoRImportedProfileSetHook) and given here as each character is made.
//
// ghwor_imported_characters = false: our archives are not registered (the game as it ships).

#include "settings.h"
#include <rex/filesystem/file_system.h>
#include <rex/ppc/hook.h>
#include <rex/logging/log_category.h>
#include <rex/ppc/context.h>
#include <rex/ppc/call.h>
#include <rex/kernel/heap.h>
#include <rex/kernel/thread_state.h>
#include <rex/kernel/title_runtime.h>
#include <rex/path_settings.h>
#include <rex/string/text.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <format>
#include <fstream>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "broken_songs.h"
#include "clonehero_songs.h"
#include "gem_colors.h"
#include "guest_qb.h"
#include "imported_edits.h"
#include "imported_scripts.h"
#include "player_gem_colors.h"
#include "imported_venues.h"
#include "player_slots.h"
#include "settings_menu.h"
#include "qb_script.h"
#include "song_sources.h"
#include "custom_settings.h"
#include "venues.h"











// The archive manager's registration (LoadArchive's call): r3 = the manager, r4 = the archive's path (a C string,
// without ".xen"), r5 = 1 to check the files' names against their descriptions (LoadArchive's
// verify_filenames_match_descs, 1 unless a script says 0). Returns 0 when the archive cannot be used.
REX_IMPORT(__imp__sub_82507B48, RegisterArchive, uint32_t(uint32_t, uint32_t, uint32_t));

namespace {

using namespace guest_qb;

// Our archives: one per source game (the launcher's character_import.h SourceGames, the menu's kGames order), and
// cas_imported, a development pack's (local_docs/87's prototype).
constexpr const char* kOurArchives[] = {"cas_imported_gh3", "cas_imported_gha", "cas_imported_ghwt",
                                        "cas_imported_ghm", "cas_imported_ghsh", "cas_imported_gh5",
                                        "cas_imported_bh", "cas_imported_ghvh", "cas_imported_ghwtde",
                                        "cas_imported"};
constexpr char kCasPieces[] = "pak\\archive\\cas_pieces.pak";
// The body loops of each game whose songs were imported, with names of their own (the launcher's song_import.cpp,
// GameLoops): the archives of the songs' folders (<folder>\\loops, put over the game's files by ConfigureModPacks,
// src/startup.cpp), registered whatever ghwor_imported_characters says.
constexpr const char* kLoopArchives[] = {"anim_loops_ghwt", "anim_loops_ghm", "anim_loops_ghsh",
                                         "anim_loops_gh5",  "anim_loops_bh",  "anim_loops_ghvh"};
// The frame the call's stack starts below the live r1 at (as src/star_power_reverb.cpp's GuestCall).
constexpr uint32_t kCallFrame = 0x80;

// The thread's own context, when the hook's r1 is it (src/star_power_reverb.cpp's LiveContext).
PPCContext* LiveContext(PPCRegister& r1) {
  rex::kernel::ThreadState* thread = rex::kernel::ThreadState::Get();
  PPCContext* ctx = thread ? thread->GetContext() : nullptr;
  // SDK 0.13: the hook call moves the context's r1 under the red zone (rex::ppc::kRedZone) and the hook gets r1 as
  // it was (the SDK fork's change 144), a copy: the live context is the one whose r1 is that much lower. The guest
  // calls then take their frames below the red zone too.
  return ctx && ctx->r1.u32 + rex::ppc::kRedZone == r1.u32 && r1.u32 > kCallFrame ? ctx : nullptr;
}

// The title's file system (with the overlays); null before the title runs.
rex::filesystem::IFileSystem* FileSystem() {
  rex::kernel::TitleRuntime* runtime = REX_RUNTIME();
  return runtime ? &runtime->GetFileSystem() : nullptr;
}

// The guest's system heap; null before the title runs.
rex::kernel::ISystemHeap* SystemHeap() {
  rex::kernel::TitleRuntime* runtime = REX_RUNTIME();
  return runtime ? &runtime->GetGuestHeap() : nullptr;
}

// A call of the game's code from a hook (src/star_power_reverb.cpp's GuestCall): on the thread's own context, its
// frames kCallFrame below the live r1, the whole context handed back as it was once the call object is gone (so the
// game's own call that follows gets its registers unchanged).
class GuestCall {
 public:
  explicit GuestCall(PPCContext& live) : live_(live), saved_(live) {}
  ~GuestCall() {
    live_ = saved_;
    live_.fpscr.RestoreGuestBits(saved_.fpscr.csr);
  }
  GuestCall(const GuestCall&) = delete;
  GuestCall& operator=(const GuestCall&) = delete;

  template <typename Function, typename... Args>
  uint32_t operator()(const Function& function, uint8_t* base, Args... args) {
    live_.r1.u64 = saved_.r1.u32 - kCallFrame;
    return function(live_, base, args...);
  }

 private:
  PPCContext& live_;
  PPCContext saved_;
};


std::atomic<bool> g_done{false};
// The archive manager's records added for ours (GHWoRImportedArchiveRoomHook): 0 when it was made without them.
std::atomic<uint32_t> g_archive_room{0};

// What our profiles add to globaltag_checksum, taken back out of it (GHWoRImportedChecksumHook); set from
// g_pending_checksum_offset only when our profiles will be registered (our register_initial_character_profiles).
std::atomic<uint32_t> g_checksum_offset{0};
uint32_t g_pending_checksum_offset = 0;

// --- the characters' definitions ------------------------------------------------------------------------------------
//
// pak\archive\cas_imported.txt, next to the archive (UTF-8, written by the launcher): a "[character]" line starts one,
// then key=value lines:
//   id             the profile's name and the full body's desc_id (a QBKey of it), unique
//   name           the name the menus show
//   mesh           the full body's model, an archive path without extension (models\GH3\Axel\Axel_1)
//   body_skeleton  its guitar / bass / vocals skeleton, body_skeleton2 its drummer skeleton (skeletons\...)
//   skeleton_id    the skeleton's name for the band member object (unique: the engine names its skeleton by it)
//   like           a WoR profile to take the rest from (instruments, icon, the full body's common settings), e.g.
//                  GH_Rocker_Axel
//   stick_left, stick_right  the drum sticks' bake offsets "x,y,z" (the converter's: the drummer skeleton's
//                  Bone_Guitar_Body / Bone_Guitar_Fret_Pos bind positions minus GH_Drummer_Male's, z negated, the
//                  rule of the game's own <Who>_Drumstick_Offset); without them the like body's are used
//   scale          its size, 1.0 its model's (0.1 to 4.0; GHWT:DE's Scale=): the appearance's Model_Scale
//   game, group, variant  where the menus list it (read later; the rocker menu by game, local_docs/87)
//   cloth          the model whose .clt (an archive file, the path + ".clt") moves its hair and clothes
//                  (local_docs/93); cloth_coll_skeleton the capsule list they collide with (cloth_coll_data_male),
//                  cloth_coll_bones the bones of it each piece takes,
//                  "Control_Hair:Bone_Head,Bone_Neck;Control_Torso:Bone_Chest" (12 at most a piece). Without them the
//                  character has no cloth.
//
// Each becomes an entry of CAS_Full_Body (the like profile's full body cloned, its cloth ours or left out, desc_id /
// mesh / skeleton_id / body_skeleton / body_skeleton2 ours) and a profile in one of our arrays imported_profiles_1 .. 8
// (the like profile cloned: name and fullname ours, its appearance's CAS_Full_Body ours, its `locked` field left
// out). Our version of register_initial_character_profiles registers those as the game does its empty
// Preset_Musician_Profiles_Locked, constant and locked: shown unless a profile has a `locked` field
// (is_profile_unlocked), and nothing of it goes into the save.
//
// A save's first word, globaltag_checksum, is a running sum that CharacterProfileInitGlobalTags (sub_821CDC18) adds
// QBKey(name) + QBKey(type) of every registered profile to (the debug category's left out): with a profile more the
// game reads every existing save as damaged ("El contenido de tu progreso está dañado"; its first option, Borrar,
// deletes it), and a save made with them would be damaged for the game without them. Seen on 2026-11-30 (a copy of a
// real save: the full bodies alone load, the profiles alone do not), as Panchovix's GH5 pack had found
// (local_docs/panchovix_gh5_bh_characters/reply_importer_2026-11-30.md). GHWoRImportedChecksumHook takes our
// profiles' QBKey(id) + QBKey("constant") back out of the sum before the script stores it. The full bodies do not
// count: added alone they left the save as it was. They have to be in CAS_Full_Body before BuildCasLookupTables
// (guitar_startup_async_init): added after it, ForEachInCAS (sub_824E0AB0) found no entry for them and the lobby
// crashed on a null struct when the rocker choice was reached.


// A block of the definitions: a [character], an [instrument] or an [instrument_preset] (`section`), its key=value
// lines.
struct Character {
  std::string section;
  std::map<std::string, std::string> fields;
  std::string Get(const char* key) const {
    auto it = fields.find(key);
    return it == fields.end() ? std::string() : it->second;
  }
};


// Each character's `<skeleton_id>_default` animation key and its like body's, which the game has in perm_anims
// (GHWoRImportedDefaultAnimHook). Written once at LoadArchive, before any band member exists.
constexpr size_t kMaxDefaultAnims = 1024;
std::pair<uint32_t, uint32_t> g_default_anims[kMaxDefaultAnims];
std::atomic<size_t> g_default_anim_count{0};


// An archive's definitions (pak\archive\<archive>.txt) appended to `out`.
void ReadDefinitions(rex::filesystem::IFileSystem* fs, const std::string& archive, std::vector<Character>& out) {
  const std::string text = ReadGameFile(fs, ("game:\\data\\pak\\archive\\" + archive + ".txt").c_str(), 4u << 20);
  size_t at = 0;
  bool in_block = false;
  while (at < text.size()) {
    size_t end = text.find('\n', at);
    if (end == std::string::npos) end = text.size();
    std::string line = Trim(text.substr(at, end - at));
    at = end + 1;
    if (line.empty() || line[0] == '#') continue;
    if (line.front() == '[') {
      const std::string section = line.size() > 2 && line.back() == ']' ? line.substr(1, line.size() - 2) : "";
      in_block = section == "character" || section == "instrument" || section == "instrument_preset" ||
                 section == "instrument_parent" || section == "global" || section == "song" ||
                 section == "song_prop";
      if (in_block) out.push_back({section, {}});
      continue;
    }
    const size_t eq = line.find('=');
    if (eq == std::string::npos || !in_block) continue;
    out.back().fields[Trim(line.substr(0, eq))] = Trim(line.substr(eq + 1));
  }
}



// An imported character's place in "Elige un rockero" (SetRockerMenu), from the definitions.
struct MenuEntry {
  uint32_t id = 0;
  std::string name, game, group, group_name, variant;
  bool hidden = false;   // a song's variant (body=) or a kit's (kit_of=): a profile of its own, in no menu
};

// An imported character's data for our scripts (SetScriptData).
struct ScriptAlias {
  uint32_t skeleton = 0, like_skeleton = 0;
  bool has_sticks = false;
  float stick_left[3] = {}, stick_right[3] = {};
};

// "x,y,z" into three floats.
bool ParseVector(const std::string& s, float (&v)[3]) {
  const char* p = s.c_str();
  for (int i = 0; i < 3; ++i) {
    char* end = nullptr;
    v[i] = std::strtof(p, &end);
    if (end == p) return false;
    p = end;
    while (*p == ' ' || *p == '\t') ++p;
    if (i < 2 && *p++ != ',') return false;
  }
  return true;
}


// cloth_coll_bones from "Control_Hair:Bone_Head,Bone_Neck;Control_Torso:Bone_Chest": [[the controls], [the first
// control's bones], ...] (the game's form, e.g. Lars_1's [[Control_Hair, Control_Leg], [Bone_Head, ...], [...]]).
// 0 when the text holds no control with bones.
uint32_t MakeClothBones(uint8_t* base, Arena& arena, const std::string& text, const std::string& id) {
  std::vector<uint32_t> controls, lists;
  for (size_t a = 0; a <= text.size();) {
    size_t b = text.find(';', a);
    if (b == std::string::npos) b = text.size();
    const std::string group = text.substr(a, b - a);
    a = b + 1;
    const size_t colon = group.find(':');
    if (colon == std::string::npos || colon == 0) continue;
    std::vector<uint32_t> bones;
    for (size_t c = colon + 1; c <= group.size();) {
      size_t d = group.find(',', c);
      if (d == std::string::npos) d = group.size();
      if (d > c) bones.push_back(QbKey(group.substr(c, d - c)));
      c = d + 1;
    }
    if (bones.size() > 12) {   // a piece's collision list holds 12 (sub_82459508's 0x40 records, local_docs/90)
      REXLOG_WARN("[imported characters] '{}': {} collision bones for {}, the first 12 kept", id, bones.size(),
                  group.substr(0, colon));
      bones.resize(12);
    }
    if (bones.empty()) continue;
    const uint32_t list = MakeArray(base, arena, kTypeName, bones, 0);
    if (!list) return 0;
    controls.push_back(QbKey(group.substr(0, colon)));
    lists.push_back(list);
  }
  if (controls.empty()) return 0;
  const uint32_t first = MakeArray(base, arena, kTypeName, controls, 0);
  if (!first) return 0;
  lists.insert(lists.begin(), first);
  return MakeArray(base, arena, kTypeArray, lists, 0);
}


std::string LowerText(std::string s) {
  for (char& c : s) c = char(std::tolower(uint8_t(c)));
  return s;
}

// `text` cut at each `separator`, empty pieces left out.
std::vector<std::string> SplitText(const std::string& text, char separator) {
  std::vector<std::string> out;
  for (size_t a = 0; a <= text.size();) {
    size_t b = text.find(separator, a);
    if (b == std::string::npos) b = text.size();
    if (b > a) out.push_back(text.substr(a, b - a));
    a = b + 1;
  }
  return out;
}

// The player's lists of GHWT:DE characters (imported_character_lists, the launcher's Custom > Characters, Gustavo
// 2026-12-10): "name=group,group|name=..." in the player's order. A character of one goes in the menu under the list
// ("ghwtde_list_<n>", its name as the group's text), after the games; one in none stays under GHWT:DE.
struct CustomLists {
  std::vector<std::string> names;
  std::map<std::string, size_t> list_of;   // a character's group -> its list
};
const CustomLists& Lists() {
  static const CustomLists lists = [] {
    CustomLists out;
    const std::string text = ghwor::GetSettings().imported_character_lists.Get();
    for (const std::string& entry : SplitText(text, '|')) {
      const size_t eq = entry.find('=');
      const std::string name = Trim(entry.substr(0, eq));
      if (name.empty()) continue;
      const size_t index = out.names.size();
      out.names.push_back(name);
      if (eq == std::string::npos) continue;
      for (const std::string& group : SplitText(entry.substr(eq + 1), ',')) {
        if (!Trim(group).empty()) out.list_of.emplace(Trim(group), index);
      }
    }
    if (!out.names.empty()) {
      REXLOG_INFO("[imported characters] {} lists of the player's (imported_character_lists), {} characters in them",
                  out.names.size(), out.list_of.size());
    }
    return out;
  }();
  return lists;
}
std::string ListGame(size_t index) { return "ghwtde_list_" + std::to_string(index); }

// --- the instruments -----------------------------------------------------------------------------------------------
//
// GH Van Halen's guitars and basses (local_docs/94): each is a set of part models, rigid on Bone_Guitar_Body, in the
// game's own CAS part arrays, as the game's fixed-part guitars are (GTR66_ESP_Shini: a body whose Inclusion names its
// own parts, disallow_customize). The definitions (same .txt as the characters'):
//   [instrument]  array (CAS_Guitar_Body, cas_bass_bridges, ...), id (its desc_id: a part the game has already is
//                 left out), mesh (an archive path without extension), game; a body's include
//                 "CAS_Guitar_Neck:GTR_Neck_VH1;CAS_Guitar_Pickguards:none" (its Inclusion: part = the array, valid =
//                 the ids); a bridge's guitar_string_start / guitar_string_end / bass_string_start / bass_string_end
//                 "<global>:<field>=<number>,..." (the strings' placement: a global struct of that name made from the
//                 numbers, a number with a point a float, else an integer; the component names the global, as the
//                 game's bridges do, read by set_guitar_string_properties); hidden=1: in no list of the rocker
//                 editor (the game's own flag, read by cas_item_is_visible; Lars Ulrich's kit, local_docs/114)
//   [instrument_preset]  id, instrument (guitar or bass), name (the menus'), parts "CAS_Guitar_Body:Guitar_Body_VH1;..."
// Each part becomes an entry of its array {desc_id, frontend_desc (its id, '_' as spaces), mesh, pak_num = 0,
// random_weight = 0 (no random rocker gets it), ...}; each preset whose parts are all in the game one of
// cag_factory_presets / cab_factory_presets (the rocker editor's instrument list), and the instrument a character's
// guitar= / bass= names (AddCharacters). All before BuildCasLookupTables, as the full bodies.

// A preset's part beyond its desc_id, as the game's own factory presets have it (GH Metallica's, local_docs/121): its
// colours (chosen_materials {material1 = grey_4guitar ...}) and its create-a-part layers (cap [{base_tex, pre_layer
// [{texture, flags, color ...}]}], the images by their names: the composer reads <name>.img from the archives).
struct CapLayer {
  uint32_t texture = 0;
  int32_t flags = 0;
  bool has_flags = true;   // a layer without flags (Band Hero's Taylor bodies: "texture,,color")
  std::vector<uint32_t> colors;
};
struct CapEntry {
  uint32_t base_tex = 0;
  std::vector<CapLayer> layers;
};
struct PartLook {
  std::vector<std::pair<uint32_t, uint32_t>> colors;   // material key, colour name
  std::vector<CapEntry> cap;
};
// A preset in the game: its parts (the array's key, the desc_id) and what each part has beyond its desc_id.
struct InstrumentPreset {
  bool bass = false;
  std::vector<std::pair<uint32_t, uint32_t>> parts;
  std::map<uint32_t, PartLook> looks;   // by the array's key
};

// The definitions' colors= and cap= of a preset (the launcher's: "array:material1=grey_4guitar,...;..." and
// "array>base|texture,flags,color[,color];..."), by the array's key.
std::map<uint32_t, PartLook> ParsePartLooks(const std::string& colors, const std::string& cap) {
  std::map<uint32_t, PartLook> out;
  for (const std::string& item : SplitText(colors, ';')) {
    const size_t colon = item.find(':');
    if (colon == std::string::npos || colon == 0) continue;
    PartLook& look = out[QbKey(item.substr(0, colon))];
    for (const std::string& pair : SplitText(item.substr(colon + 1), ',')) {
      const size_t eq = pair.find('=');
      if (eq == std::string::npos || eq == 0) continue;
      look.colors.emplace_back(QbKey(Trim(pair.substr(0, eq))), QbKey(Trim(pair.substr(eq + 1))));
    }
  }
  for (const std::string& item : SplitText(cap, ';')) {
    const size_t gt = item.find('>');
    if (gt == std::string::npos || gt == 0) continue;
    const std::vector<std::string> names = SplitText(item.substr(gt + 1), '|');
    if (names.empty()) continue;
    CapEntry entry;
    entry.base_tex = QbKey(names[0]);
    for (size_t i = 1; i < names.size(); ++i) {
      const std::vector<std::string> f = SplitText(names[i], ',');
      if (f.size() < 2) continue;
      CapLayer layer;
      layer.texture = QbKey(f[0]);
      layer.has_flags = !Trim(f[1]).empty();
      layer.flags = int32_t(std::strtol(f[1].c_str(), nullptr, 10));
      for (size_t k = 2; k < f.size(); ++k) layer.colors.push_back(QbKey(f[k]));
      entry.layers.push_back(std::move(layer));
    }
    out[QbKey(item.substr(0, gt))].cap.push_back(std::move(entry));
  }
  return out;
}

// A part's struct {desc_id, cap, chosen_materials} as the game's factory presets write it.
uint32_t PartStruct(uint8_t* base, Arena& arena, uint32_t desc, const PartLook* look) {
  StructBuilder d(base, arena);
  d.Add(QbKey("desc_id"), kTypeName, desc);
  if (look && !look->cap.empty()) {
    std::vector<uint32_t> entries;
    for (const CapEntry& c : look->cap) {
      std::vector<uint32_t> layers;
      for (const CapLayer& l : c.layers) {
        StructBuilder ls(base, arena);
        ls.Add(QbKey("texture"), kTypeName, l.texture);
        if (l.has_flags) ls.Add(QbKey("flags"), kTypeInteger, uint32_t(l.flags));
        for (uint32_t color : l.colors) ls.Add(QbKey("color"), kTypeName, color);
        layers.push_back(ls.address());
      }
      StructBuilder e(base, arena);
      e.Add(QbKey("base_tex"), kTypeName, c.base_tex);
      e.Add(QbKey("pre_layer"), kTypeArray, MakeStructArray(base, arena, layers, 0));
      entries.push_back(e.address());
    }
    d.Add(QbKey("cap"), kTypeArray, MakeStructArray(base, arena, entries, 0));
  }
  if (look && !look->colors.empty()) {
    StructBuilder m(base, arena);
    for (const auto& [material, color] : look->colors) m.Add(material, kTypeName, color);
    d.Add(QbKey("chosen_materials"), kTypeStruct, m.address());
  }
  return d.address();
}

// An appearance's guitar and bass parts (the game's instrument_part_sets.guitar / .bass): what a preset replaces.
constexpr const char* kGuitarParts[] = {"CAS_Guitar_Body",    "CAS_Guitar_Neck",    "CAS_Guitar_Head",
                                        "CAS_Guitar_Pickguards", "CAS_Guitar_Bridges", "CAS_Guitar_Knobs",
                                        "CAS_Guitar_Pickups", "CAS_Guitar_Misc",    "CAS_Guitar_Strings",
                                        "cas_full_guitar"};
constexpr const char* kBassParts[] = {"CAS_Bass_Body",    "CAS_Bass_Neck",    "CAS_Bass_Head",
                                      "CAS_Bass_Pickguards", "CAS_Bass_Bridges", "CAS_Bass_Knobs",
                                      "CAS_Bass_Pickups", "CAS_Bass_Misc",    "CAS_Bass_Strings",
                                      "cas_full_bass"};

// {field = number, ...} from "field=0.021,num_strings=6"; 0 for a malformed text.
uint32_t MakeNumbers(uint8_t* base, Arena& arena, const std::string& text) {
  StructBuilder s(base, arena);
  int fields = 0;
  for (const std::string& item : SplitText(text, ',')) {
    const size_t eq = item.find('=');
    if (eq == std::string::npos || eq == 0) return 0;
    const std::string value = Trim(item.substr(eq + 1));
    char* end = nullptr;
    if (value.find_first_of(".eE") != std::string::npos) {
      const float f = std::strtof(value.c_str(), &end);
      uint32_t bits;
      std::memcpy(&bits, &f, 4);
      s.Add(QbKey(Trim(item.substr(0, eq))), kTypeFloat, bits);
    } else {
      s.Add(QbKey(Trim(item.substr(0, eq))), kTypeInteger, uint32_t(std::strtol(value.c_str(), &end, 10)));
    }
    if (end == value.c_str() || *end) return 0;
    ++fields;
  }
  return fields ? s.address() : 0;
}

// The definitions' parts into the game's CAS arrays and their presets into the rocker editor's lists; the presets in
// the game (their ids in lower case) for AddCharacters.
// GH5's and Band Hero's parts (local_docs/126 "C") come with their whole descriptor (desc=, the definitions' value
// text: materials, cap_textures, node_meshes, Inclusion, strings ...), a name (name=, the source game's) and a mesh only
// when they have one (a bridge or a pickup is drawn by its placements on its body's node array); [global] gives a
// string struct WoR lacks; [instrument_parent] adds a new body to a part WoR has (to its placement with the same
// meshes, else a placement of its own).
std::map<std::string, InstrumentPreset> AddInstruments(uint8_t* base, rex::kernel::ISystemHeap* memory,
                                                       const std::vector<Character>& parts,
                                                       const std::vector<Character>& presets,
                                                       const std::vector<Character>& parents,
                                                       const std::vector<Character>& globals) {
  std::map<std::string, InstrumentPreset> out;
  if (parts.empty() && presets.empty()) return out;
  size_t text_bytes = 0;
  for (const auto* list : {&parts, &parents, &globals}) {
    for (const Character& c : *list) text_bytes += c.Get("desc").size() + c.Get("placement").size() + c.Get("value").size();
  }
  const uint32_t block_size = 0x10000 + 0x400 * uint32_t(parts.size() + presets.size() + parents.size()) +
                              4 * uint32_t(text_bytes);
  const uint32_t block = memory->SystemHeapAlloc(block_size);
  if (!block) return out;
  Arena arena(base, block, block_size);
  const uint32_t k_desc = QbKey("desc_id");
  // Each array's desc_ids (by the array's key: cas_guitar_bridges and CAS_Guitar_Bridges are one), the game's and ours.
  std::map<uint32_t, std::set<uint32_t>> ids;
  auto ids_of = [&](uint32_t key, uint32_t array) -> std::set<uint32_t>& {
    auto [it, fresh] = ids.try_emplace(key);
    if (fresh) {
      for (uint32_t e : ArrayStructs(base, array)) {
        const uint32_t c = Component(base, e, k_desc);
        if (c) it->second.insert(L32(base, c + 8));
      }
    }
    return it->second;
  };
  std::vector<std::pair<uint32_t, std::vector<uint32_t>>> added;   // an array, its new entries
  int part_count = 0, string_count = 0, global_count = 0, parent_count = 0;
  for (const Character& g : globals) {
    const uint32_t key = QbKey(g.Get("name"));
    uint8_t type = 0;
    uint32_t value = 0;
    if (GlobalNode(base, key)) continue;   // the game's own wins
    if (!TextValue(base, arena, g.Get("value"), type, value) || !SetGlobal(base, arena, key, type, value)) {
      REXLOG_WARN("[imported instruments] the global '{}' not made", g.Get("name"));
      continue;
    }
    ++global_count;
  }
  for (const Character& p : parts) {
    const std::string array_name = p.Get("array"), id = p.Get("id"), mesh = p.Get("mesh"), desc = p.Get("desc");
    const uint32_t array = GlobalArray(base, array_name);
    if (!array || id.empty() || (mesh.empty() && desc.empty())) {
      REXLOG_WARN("[imported instruments] '{}' left out: no array '{}' in the game, or no id or mesh", id, array_name);
      continue;
    }
    std::set<uint32_t>& have = ids_of(QbKey(array_name), array);
    if (have.count(QbKey(id))) {
      REXLOG_WARN("[imported instruments] '{}' left out: {} has a part of that id already", id, array_name);
      continue;
    }
    StructBuilder e(base, arena);
    e.Add(k_desc, kTypeName, QbKey(id));
    std::string text = p.Get("name").empty() ? id : p.Get("name");
    if (p.Get("name").empty()) std::replace(text.begin(), text.end(), '_', ' ');
    e.Add(QbKey("frontend_desc"), kTypeWideString, GuestWideString(base, arena, text));
    if (!mesh.empty()) e.Add(QbKey("mesh"), kTypeName, QbKey(mesh));
    e.Add(QbKey("pak_num"), kTypeInteger, 0);
    e.Add(QbKey("random_weight"), kTypeInteger, 0);
    if (!desc.empty() && !TextStructInto(base, arena, desc, e)) {
      REXLOG_WARN("[imported instruments] '{}' left out: its desc= does not read", id);
      continue;
    }
    if (p.Get("hidden") == "1") e.Add(0, kTypeName, QbKey("hidden"));
    for (const char* key : {"guitar_string_start", "guitar_string_end", "bass_string_start", "bass_string_end"}) {
      const std::string value = p.Get(key);
      if (value.empty()) continue;
      const size_t colon = value.find(':');
      const uint32_t numbers = colon == std::string::npos ? 0 : MakeNumbers(base, arena, value.substr(colon + 1));
      if (!numbers || !SetGlobal(base, arena, QbKey(value.substr(0, colon)), kTypeStruct, numbers)) {
        REXLOG_WARN("[imported instruments] '{}': its {} not made (\"{}\"): the game's default strings", id, key, value);
        continue;
      }
      e.Add(QbKey(key), kTypeName, QbKey(value.substr(0, colon)));
      ++string_count;
    }
    const std::string include = p.Get("include");
    if (!include.empty()) {
      std::vector<uint32_t> rules;
      for (const std::string& rule : SplitText(include, ';')) {
        const size_t colon = rule.find(':');
        if (colon == std::string::npos || colon == 0) continue;
        std::vector<uint32_t> valid;
        for (const std::string& v : SplitText(rule.substr(colon + 1), ',')) valid.push_back(QbKey(v));
        if (valid.empty()) continue;
        StructBuilder r(base, arena);
        r.Add(QbKey("part"), kTypeName, QbKey(rule.substr(0, colon)));
        r.Add(QbKey("valid"), kTypeArray, MakeArray(base, arena, kTypeName, valid, 0));
        rules.push_back(r.address());
      }
      if (!rules.empty()) {
        e.Add(QbKey("Inclusion"), kTypeArray, MakeStructArray(base, arena, rules, 0));
        e.Add(0, kTypeName, QbKey("disallow_customize"));
      }
    }
    if (arena.failed()) {
      REXLOG_WARN("[imported instruments] '{}' and the parts after it left out: no guest memory", id);
      break;
    }
    have.insert(QbKey(id));
    auto it = std::find_if(added.begin(), added.end(), [&](const auto& a) { return a.first == array; });
    if (it == added.end()) it = added.insert(added.end(), {array, {}});
    it->second.push_back(e.address());
    ++part_count;
  }
  for (const auto& [array, entries] : added) {
    if (!AppendToArray(base, arena, array, entries)) {
      REXLOG_WARN("[imported instruments] {} parts not added: their array is not a list of structs", entries.size());
    }
  }
  // [instrument_parent]: a part the game has, placed on one of our bodies too.
  const uint32_t k_node_meshes = QbKey("node_meshes"), k_placements = QbKey("placements"),
                 k_parents = QbKey("parents"), k_meshes = QbKey("meshes"), k_mesh = QbKey("mesh"),
                 k_node_set = QbKey("node_set");
  auto meshes_of = [&](uint32_t placement) {
    std::vector<uint32_t> out;
    const uint32_t m = Component(base, placement, k_meshes);
    if (m && base[m + 2] == kTypeArray) {
      for (uint32_t s : ArrayStructs(base, L32(base, m + 8))) {
        const uint32_t c = Component(base, s, k_mesh);
        out.push_back(c ? L32(base, c + 8) : 0);
      }
    }
    return out;
  };
  auto node_set_of = [&](uint32_t placement) {
    const uint32_t c = Component(base, placement, k_node_set);
    return c ? L32(base, c + 8) : 0xFFFFFFFFu;
  };
  for (const Character& p : parents) {
    const std::string array_name = p.Get("array"), id = p.Get("id");
    const uint32_t array = GlobalArray(base, array_name), body = QbKey(p.Get("parent"));
    uint32_t part = 0;
    for (uint32_t e : array ? ArrayStructs(base, array) : std::vector<uint32_t>()) {
      const uint32_t c = Component(base, e, k_desc);
      if (c && L32(base, c + 8) == QbKey(id)) part = e;
    }
    const uint32_t nm = part ? Component(base, part, k_node_meshes) : 0;
    const uint32_t pl = nm && base[nm + 2] == kTypeStruct ? Component(base, L32(base, nm + 8), k_placements) : 0;
    StructBuilder wanted(base, arena);
    if (!pl || base[pl + 2] != kTypeArray || !TextStructInto(base, arena, p.Get("placement"), wanted)) {
      REXLOG_WARN("[imported instruments] '{}' not placed on '{}': no such part with placements, or its placement= "
                  "does not read", id, p.Get("parent"));
      continue;
    }
    const uint32_t list = L32(base, pl + 8);
    bool placed = false;
    for (uint32_t existing : ArrayStructs(base, list)) {
      if (node_set_of(existing) != node_set_of(wanted.address()) || meshes_of(existing) != meshes_of(wanted.address())) {
        continue;
      }
      const uint32_t par = Component(base, existing, k_parents);
      placed = par && base[par + 2] == kTypeArray && AppendWordsToArray(base, arena, L32(base, par + 8), kTypeName, {body});
      break;
    }
    if (!placed) {
      wanted.Add(k_parents, kTypeArray, MakeArray(base, arena, kTypeName, {body}, 0x00010000));
      placed = AppendToArray(base, arena, list, {wanted.address()});
    }
    if (!placed || arena.failed()) {
      REXLOG_WARN("[imported instruments] '{}' not placed on '{}'", id, p.Get("parent"));
      continue;
    }
    ++parent_count;
  }
  std::vector<uint32_t> guitars, basses;
  for (const Character& p : presets) {
    const std::string id = p.Get("id");
    InstrumentPreset preset;
    preset.bass = p.Get("instrument") == "bass";
    StructBuilder s(base, arena);
    s.Add(QbKey("frontend_desc"), kTypeWideString, GuestWideString(base, arena, p.Get("name").empty() ? id : p.Get("name")));
    std::string missing;
    preset.looks = ParsePartLooks(p.Get("colors"), p.Get("cap"));
    for (const std::string& part : SplitText(p.Get("parts"), ';')) {
      const size_t colon = part.find(':');
      const std::string array_name = colon == std::string::npos ? part : part.substr(0, colon);
      const std::string desc = colon == std::string::npos ? "" : part.substr(colon + 1);
      const uint32_t array = GlobalArray(base, array_name);
      if (!array || desc.empty() || (LowerText(desc) != "none" && !ids_of(QbKey(array_name), array).count(QbKey(desc)))) {
        missing = part;
        break;
      }
      auto look = preset.looks.find(QbKey(array_name));
      s.Add(QbKey(array_name), kTypeStruct,
            PartStruct(base, arena, QbKey(desc), look == preset.looks.end() ? nullptr : &look->second));
      preset.parts.emplace_back(QbKey(array_name), QbKey(desc));
    }
    if (id.empty() || preset.parts.empty() || !missing.empty() || arena.failed()) {
      REXLOG_WARN("[imported instruments] preset '{}' left out: {}", id,
                  missing.empty() ? std::string("no parts or no guest memory") : "its part " + missing + " not in the game");
      continue;
    }
    (preset.bass ? basses : guitars).push_back(s.address());
    out[LowerText(id)] = std::move(preset);
  }
  const uint32_t cag = GlobalArray(base, "cag_factory_presets"), cab = GlobalArray(base, "cab_factory_presets");
  if (!guitars.empty() && (!cag || !AppendToArray(base, arena, cag, guitars))) {
    REXLOG_WARN("[imported instruments] cag_factory_presets not found: the guitars not in the rocker editor's list");
  }
  if (!basses.empty() && (!cab || !AppendToArray(base, arena, cab, basses))) {
    REXLOG_WARN("[imported instruments] cab_factory_presets not found: the basses not in the rocker editor's list");
  }
  REXLOG_INFO("[imported instruments] {} of {} parts added to the game's CAS arrays ({} string placements), {} of {} "
              "parts of the game placed on our bodies, {} globals, {} guitar and {} bass presets",
              part_count, parts.size(), string_count, parent_count, parents.size(), global_count, guitars.size(),
              basses.size());
  return out;
}

// Our profiles' arrays, imported_profiles_1 .. kProfileArrays, 64 profiles each at most: one CharacterProfileRegister
// copies at most 64 into a stack vector (sub_821CF258, the 65th crashes at the start; Panchovix's finding). Our version
// of register_initial_character_profiles counts and registers them (type constant, category locked), so the game's
// own Preset_Musician_Profiles_Locked stays as it ships. Their sizes are in imported_scripts.h (local_docs/112).
using imported_scripts::kProfileArrays;
using imported_scripts::kProfilesPerArray;
const uint32_t kRegisterProfilesScript = 0x42B9FA1A;  // register_initial_character_profiles

// The definitions into CAS_Full_Body and `profiles` (for imported_profiles_N); the count of characters added.
// `aliases` gets each one's skeleton_id and its like body's (GHWoRImportedArchiveHook makes the global
// imported_skeleton_like of them).
int AddCharacters(uint8_t* base, rex::kernel::ISystemHeap* memory, const std::vector<Character>& characters,
                  const std::map<std::string, InstrumentPreset>& presets, std::vector<ScriptAlias>& aliases,
                  std::vector<uint32_t>& profiles_out, std::vector<MenuEntry>& menu_out) {
  const uint32_t full_body = GlobalArray(base, "CAS_Full_Body");
  const uint32_t ghrockers = GlobalArray(base, "Preset_Musician_Profiles_GHRockers");
  if (!full_body || !ghrockers) {
    REXLOG_WARN("[imported characters] the game's character lists not found: no character added");
    return 0;
  }
  const uint32_t block_size = 0x4000 + 0x2000 * uint32_t(characters.size());
  const uint32_t block = memory->SystemHeapAlloc(block_size);
  if (!block) return 0;
  Arena arena(base, block, block_size);
  const std::vector<uint32_t> bodies = ArrayStructs(base, full_body);
  const std::vector<uint32_t> profiles = ArrayStructs(base, ghrockers);
  const uint32_t k_name = QbKey("name"), k_fullname = QbKey("fullname"), k_appearance = QbKey("appearance");
  const uint32_t k_full = QbKey("CAS_Full_Body"), k_desc = QbKey("desc_id");
  std::vector<uint32_t> new_bodies, new_profiles, new_names;
  int cloth_count = 0, instrument_count = 0;
  std::vector<std::pair<uint32_t, uint32_t>> new_default_anims;
  for (const Character& ch : characters) {
    const std::string id = ch.Get("id"), like = ch.Get("like");
    uint32_t like_profile = 0;
    for (uint32_t p : profiles) {
      const uint32_t c = Component(base, p, k_name);
      if (c && L32(base, c + 8) == QbKey(like)) like_profile = p;
    }
    const uint32_t like_appearance_c = like_profile ? Component(base, like_profile, k_appearance) : 0;
    const uint32_t like_appearance = like_appearance_c ? L32(base, like_appearance_c + 8) : 0;
    const uint32_t like_full_c = like_appearance ? Component(base, like_appearance, k_full) : 0;
    const uint32_t like_desc_c = like_full_c ? Component(base, L32(base, like_full_c + 8), k_desc) : 0;
    const uint32_t like_desc = like_desc_c ? L32(base, like_desc_c + 8) : 0;
    uint32_t like_body = 0;
    for (uint32_t b : bodies) {
      const uint32_t c = Component(base, b, k_desc);
      if (c && L32(base, c + 8) == like_desc) like_body = b;
    }
    if (id.empty() || !like_body) {
      REXLOG_WARN("[imported characters] '{}' left out: its like profile '{}' or its full body not found", id, like);
      continue;
    }
    if (new_profiles.size() == kProfileArrays * kProfilesPerArray) {
      REXLOG_WARN("[imported characters] '{}' and the ones after it left out: {} characters at most", id,
                  kProfileArrays * kProfilesPerArray);
      break;
    }
    // Its cloth (the definition's, a .clt of its own) or none: the like body's would wrap meshes it does not have.
    std::vector<uint32_t> drop = {QbKey("cloth"), QbKey("cloth_coll_skeleton"), QbKey("cloth_coll_bones")};
    std::vector<Override> set = {{k_desc, kTypeName, QbKey(id)},
                                 {QbKey("mesh"), kTypeName, QbKey(ch.Get("mesh"))},
                                 {QbKey("skeleton_id"), kTypeName, QbKey(ch.Get("skeleton_id"))},
                                 {QbKey("body_skeleton"), kTypeName, QbKey(ch.Get("body_skeleton"))},
                                 {QbKey("body_skeleton2"), kTypeName, QbKey(ch.Get("body_skeleton2"))}};
    if (!ch.Get("cloth").empty() && !ch.Get("cloth_coll_skeleton").empty()) {
      const uint32_t bones = MakeClothBones(base, arena, ch.Get("cloth_coll_bones"), id);
      if (bones) {
        drop.clear();
        set.push_back({QbKey("cloth"), kTypeName, QbKey(ch.Get("cloth"))});
        set.push_back({QbKey("cloth_coll_skeleton"), kTypeName, QbKey(ch.Get("cloth_coll_skeleton"))});
        set.push_back({QbKey("cloth_coll_bones"), kTypeArray, bones});
        ++cloth_count;
      } else {
        REXLOG_WARN("[imported characters] '{}': its cloth_coll_bones names no control with bones: no cloth", id);
      }
    }
    // Large hands and the heels' difference animation as the look's own game has them (the launcher writes them for
    // GH5's and Band Hero's looks, local_docs/95-gh5-bh-characters.md, and the heels for GHWT:DE's), else the like body's. create_band_member
    // reads large_hands (get_has_large_hands_from_appearance), modelbuilder_set_difference_anim diff_anim ("none" or
    // GH_Rocker_<diff_anim>). lefty: a left-handed look (GH5's Kurt Cobain in his own songs, local_docs/126): WoR's
    // create_band_member swaps the elbows and plays the GL strums, which WoR lacks but his songs' paks carry
    // (GH_Male_GL_*); so such a look is song_only, in no menu (elsewhere it was not drawn).
    if (const std::string value = ch.Get("large_hands"); !value.empty()) {
      set.push_back({QbKey("large_hands"), kTypeInteger, uint32_t(std::atoi(value.c_str()))});
    }
    if (ch.Get("lefty") == "1") set.push_back({QbKey("lefty"), kTypeInteger, 1});
    // The highest ones, highplat, are WoR's plat: the same animation under a shorter name (the men's too). By the old
    // name the game finds none (GH5's Casey Lynch in her second outfit, who floats: issue #55).
    std::string heels = LowerText(ch.Get("diff_anim"));
    if (constexpr std::string_view kOld = "_highplat_d"; heels.ends_with(kOld)) {
      heels.replace(heels.size() - kOld.size(), kOld.size(), "_plat_d");
    }
    if (heels == "none") {
      drop.push_back(QbKey("diff_anim"));
    } else if (!heels.empty()) {
      if (const uint32_t s = GuestString(base, arena, heels)) set.push_back({QbKey("diff_anim"), kTypeString, s});
    }
    // A song's variant (body=, SongVariants): the base look's full body, no entry of its own.
    const std::string body_of = ch.Get("body");
    const uint32_t body = body_of.empty() ? CloneStruct(base, arena, like_body, drop, set) : 0;
    const uint32_t full = arena.Alloc(8 + 16);   // {desc_id = id}
    if (full) {
      S32(base, full, 0x00000100);
      S32(base, full + 4, full + 8);
      S32(base, full + 8, 0x00010000 | (uint32_t(kTypeName) << 8));
      S32(base, full + 12, k_desc);
      S32(base, full + 16, QbKey(body_of.empty() ? id : body_of));
    }
    // Its own guitar and bass (guitar= / bass=, presets in the game): the like profile's parts of that instrument
    // replaced by the preset's, its Misc none (as the game's presets and profiles have it).
    std::vector<uint32_t> appearance_drop;
    std::vector<Override> appearance_set = {{k_full, kTypeStruct, full}};
    std::string instruments;
    for (const char* kind : {"guitar", "bass"}) {
      const std::string want = ch.Get(kind);
      if (want.empty()) continue;
      auto it = presets.find(LowerText(want));
      if (it == presets.end() || it->second.bass != (kind[0] == 'b')) {
        REXLOG_WARN("[imported characters] '{}': its {} '{}' is not a {} preset in the game: the like profile's", id,
                    kind, want, kind);
        continue;
      }
      const bool bass = it->second.bass;
      for (const char* part : bass ? std::span<const char* const>(kBassParts) : std::span<const char* const>(kGuitarParts)) {
        appearance_drop.push_back(QbKey(part));
      }
      std::vector<std::pair<uint32_t, uint32_t>> parts = it->second.parts;
      const uint32_t misc = QbKey(bass ? "CAS_Bass_Misc" : "CAS_Guitar_Misc");
      if (std::none_of(parts.begin(), parts.end(), [&](const auto& x) { return x.first == misc; })) {
        parts.emplace_back(misc, QbKey("none"));
      }
      for (const auto& [array, desc] : parts) {
        auto look = it->second.looks.find(array);
        appearance_set.push_back(
            {array, kTypeStruct, PartStruct(base, arena, desc, look == it->second.looks.end() ? nullptr : &look->second)});
      }
      instruments += std::format(", {} {}", kind, want);
    }
    // Its drum kit (drums=, a CAS_Drums part: a kit variant's, KitVariants).
    if (const std::string drums = ch.Get("drums"); !drums.empty()) {
      appearance_drop.push_back(QbKey("CAS_Drums"));
      StructBuilder d(base, arena);
      d.Add(k_desc, kTypeName, QbKey(drums));
      appearance_set.push_back({QbKey("CAS_Drums"), kTypeStruct, d.address()});
      instruments += std::format(", drums {}", drums);
    }
    if (!instruments.empty()) ++instrument_count;
    // Its size (scale=, GHWT:DE's Scale=; aleximberdata's idea, issue #53): create_band_member scales the member's
    // object by its appearance's Model_Scale, in the menus as in a song.
    if (const std::string value = ch.Get("scale"); !value.empty()) {
      char* end = nullptr;
      const float scale = std::strtof(value.c_str(), &end);
      if (end != value.c_str() && scale >= 0.1f && scale <= 4.0f) {
        appearance_set.push_back({QbKey("Model_Scale"), kTypeFloat, std::bit_cast<uint32_t>(scale)});
      } else {
        REXLOG_WARN("[imported characters] '{}': its scale '{}' is not a number from 0.1 to 4: its model's size", id, value);
      }
    }
    const uint32_t appearance = CloneStruct(base, arena, like_appearance, appearance_drop, appearance_set);
    // The instruments the player chose for it in the Rocker Creator (src/imported_edits.cpp; not a song's variant,
    // which no menu lists): its profile's appearance has them, `appearance` stays the one Restablecer gives back.
    // in no menu, nothing of the editor's: a song's variant, a kit's, a look only its songs play (song_only)
    const bool variant = !body_of.empty() || !ch.Get("kit_of").empty() || ch.Get("song_only") == "1";
    const uint32_t chosen =
        appearance && !variant ? imported_edits::Appearance(base, memory, id, appearance) : appearance;
    const uint32_t name = GuestWideString(base, arena, ch.Get("name").empty() ? id : ch.Get("name"));
    std::vector<Override> profile_set = {{k_name, kTypeName, QbKey(id)},
                                         {k_fullname, kTypeWideString, name},
                                         {k_appearance, kTypeStruct, chosen}};
    // The look's own intro, win and lose animations (pick_random_win_lose_anims takes the profile's intro_anims,
    // Win_Anims, Lose_Anims before the game's): GH5's left-handed Kurt Cobain's (his GH5 profile's G_Lefty_*, and his
    // own intro from his song paks: WoR's guitarist idle is right-handed, its arms crossed with lefty's elbows;
    // local_docs/126).
    for (const auto& [field, key] : {std::pair{"intro_anims", "intro_anims"}, std::pair{"win_anims", "Win_Anims"},
                                     std::pair{"lose_anims", "Lose_Anims"}}) {
      std::vector<uint32_t> anims;
      for (const std::string& a : SplitText(ch.Get(field), ',')) anims.push_back(QbKey(Trim(a)));
      if (!anims.empty()) profile_set.push_back({QbKey(key), kTypeArray, MakeArray(base, arena, kTypeName, anims, 0x00010000)});
    }
    const uint32_t profile = CloneStruct(base, arena, like_profile, {QbKey("locked")}, profile_set);
    if (arena.failed() || (!body && body_of.empty()) || !appearance || !profile) {
      REXLOG_WARN("[imported characters] '{}' left out: no guest memory", id);
      break;
    }
    if (body) new_bodies.push_back(body);
    new_profiles.push_back(profile);
    if (!variant) imported_edits::Track(base, id, appearance, profile);
    std::string menu_game = ch.Get("game").empty() ? "other" : ch.Get("game");
    if (menu_game == "ghwtde") {
      if (auto it = Lists().list_of.find(ch.Get("group")); it != Lists().list_of.end()) menu_game = ListGame(it->second);
    }
    menu_out.push_back({QbKey(id), ch.Get("name").empty() ? id : ch.Get("name"), menu_game,
                        ch.Get("group").empty() ? id : ch.Get("group"), ch.Get("group_name"), ch.Get("variant"), variant});
    new_names.push_back(QbKey(id));
    if (!body_of.empty()) {
      REXLOG_INFO("[imported characters] '{}': {} with another instrument{}, for a song's band", id, body_of, instruments);
      continue;
    }
    if (!ch.Get("kit_of").empty()) {   // its skeleton_id is its look's: the alias and the animation are the look's
      REXLOG_INFO("[imported characters] '{}': {} with its own kit{} (drummer skeleton {}), for its capture songs", id,
                  ch.Get("kit_of"), instruments, ch.Get("body_skeleton2"));
      continue;
    }
    const uint32_t like_skeleton_c = Component(base, like_body, QbKey("skeleton_id"));
    if (like_skeleton_c && !ch.Get("skeleton_id").empty()) {
      new_default_anims.emplace_back(QbKey(ch.Get("skeleton_id") + "_default"),
                                     QbKeyAppend(L32(base, like_skeleton_c + 8), "_default"));
      ScriptAlias a;
      a.skeleton = QbKey(ch.Get("skeleton_id"));
      a.like_skeleton = L32(base, like_skeleton_c + 8);
      a.has_sticks = ParseVector(ch.Get("stick_left"), a.stick_left) && ParseVector(ch.Get("stick_right"), a.stick_right);
      aliases.push_back(a);
    }
    REXLOG_INFO("[imported characters] '{}' ({}): full body {}, like {}{}{}", id, ch.Get("name"), ch.Get("mesh"), like,
                instruments,
                new_default_anims.empty() || new_default_anims.back().first != QbKey(ch.Get("skeleton_id") + "_default")
                    ? std::string(", no default animation (its like body has no skeleton_id)")
                    : std::format(", default animation {:08X} -> {:08X}", new_default_anims.back().first,
                                  new_default_anims.back().second));
  }
  if (new_bodies.empty() || !AppendToArray(base, arena, full_body, new_bodies)) {
    return 0;
  }
  profiles_out = new_profiles;
  if (cloth_count) {
    REXLOG_INFO("[imported characters] {} of them with cloth of their own (a .clt, local_docs/93)", cloth_count);
  }
  if (instrument_count) {
    REXLOG_INFO("[imported characters] {} of them with an instrument of their own (local_docs/94)", instrument_count);
  }
  // What CharacterProfileInitGlobalTags adds for each of them to the save's checksum, taken out by
  // GHWoRImportedChecksumHook once our registration script is known to be loaded (GHWoRImportedArchiveHook).
  uint32_t offset = 0;
  for (uint32_t name : new_names) offset += name + QbKey("constant");
  g_pending_checksum_offset = offset;
  const size_t anims = std::min(new_default_anims.size(), kMaxDefaultAnims);
  std::copy_n(new_default_anims.begin(), anims, g_default_anims);
  g_default_anim_count.store(anims, std::memory_order_release);
  return int(new_bodies.size());
}

// --- our scripts ---------------------------------------------------------------------------------------------------
//
// src/imported_scripts.cpp: four of the game's scripts changed (from their bytecode as qb.pab put it in memory) and
// ours, compiled from their text in the executable by our QB compiler (src/qb_script.cpp, local_docs/88). A script's
// global node holds at +12 a pointer to [contents checksum, uncompressed size, compressed size, data], the game's own
// in qb.pab (a size equal to the other: stored as it is, as 947 of the game's scripts are); ours is pointed to the
// same way, before any of them runs, or a new node when the game has no script of that name.
//
// For trying scripts without building the game: pak\archive\cas_imported.qbc (the Python compiler's qbc.py in
// local_docs/evidence/88_qb_compiler: "QBC1", a count, then for each script its name's key, its contents checksum, its
// size and its bytecode padded to 4, little-endian) replaces any of them by name, or adds one.
constexpr char kScriptsFile[] = "game:\\data\\pak\\archive\\cas_imported.qbc";

uint32_t LE32(const std::string& s, size_t at) {
  uint32_t v = 0;
  if (at + 4 <= s.size()) std::memcpy(&v, s.data() + at, 4);
  return v;
}

// What our versions of the game's scripts read about the imported characters (empty structs with none):
//   imported_skeleton_like  {our skeleton_id = the like body's skeleton_id}: the scripts that choose by a skeleton's
//                           name (car_drum_stick_transforms' cases)
//   imported_stick_offsets  {our skeleton_id = {left = (x,y,z), right = (x,y,z)}}: the drum sticks' bake offsets the
//                           converter computed (stick_left / stick_right in the definitions), by the game's own rule
//                           (local_docs/87 "The drum sticks' offsets")
//   imported_profiles_1 .. N our characters' profiles, 64 each at most (N = kProfileArrays)
bool SetScriptData(uint8_t* base, rex::kernel::ISystemHeap* memory, const std::vector<ScriptAlias>& aliases,
                   const std::vector<uint32_t>& profiles) {
  const uint32_t size = 2 * 8 + uint32_t(aliases.size()) * (16 + 16 + 8 + 2 * (16 + 16)) + 2 * 20 +
                        kProfileArrays * (12 + 20) + 4 * uint32_t(profiles.size());
  const uint32_t block = memory->SystemHeapAlloc(size);
  if (!block) return false;
  Arena arena(base, block, size);
  // An empty array as the game's own empty Preset_Musician_Profiles_Locked is.
  const uint32_t locked = GlobalArray(base, "Preset_Musician_Profiles_Locked");
  const uint32_t empty_word = locked && L32(base, locked + 4) == 0 ? L32(base, locked) : 0x00010000;
  for (int n = 0; n < kProfileArrays; ++n) {
    const size_t from = std::min(profiles.size(), n * kProfilesPerArray);
    const size_t to = std::min(profiles.size(), from + kProfilesPerArray);
    const uint32_t array = MakeStructArray(
        base, arena, std::vector<uint32_t>(profiles.begin() + from, profiles.begin() + to), empty_word);
    if (!array || !SetGlobal(base, arena, QbKey(std::format("imported_profiles_{}", n + 1)), kTypeArray, array)) {
      return false;
    }
  }
  StructBuilder like(base, arena), sticks(base, arena);
  for (const ScriptAlias& a : aliases) {
    like.Add(a.skeleton, kTypeName, a.like_skeleton);
    if (a.has_sticks) {
      StructBuilder pair(base, arena);
      pair.AddVector(QbKey("left"), a.stick_left);
      pair.AddVector(QbKey("right"), a.stick_right);
      sticks.Add(a.skeleton, kTypeStruct, pair.address());
    }
  }
  return !arena.failed() && SetGlobal(base, arena, QbKey("imported_skeleton_like"), kTypeStruct, like.address()) &&
         SetGlobal(base, arena, QbKey("imported_stick_offsets"), kTypeStruct, sticks.address());
}

// "Elige un rockero" by game (Gustavo's design, local_docs/87): the games in release order, GH WoR first (the game's
// own list), only games with imported characters; then the player's lists of GHWT:DE characters (Lists).
constexpr std::pair<const char*, const char*> kGames[] = {
    {"gh3", "GH III"},       {"gha", "GH Aerosmith"}, {"ghwt", "GH World Tour"}, {"ghm", "GH Metallica"},
    {"ghsh", "GH Smash Hits"}, {"gh5", "GH5"},        {"bh", "Band Hero"},      {"ghvh", "GH Van Halen"},
    {"ghwtde", "GHWT:DE"},   // custom characters of GH World Tour: Definitive Edition (local_docs/124)
};

// The menu's data for our scripts (imported_build_rocker_games and the levels after it):
//   imported_rocker_menu    {wor_text = "GH WoR", games = [{id, text, characters = [{id, text, first, variants =
//                           [{id, text}]}]}]} (texts wide, as the game's fullnames are; first = the first variant's
//                           profile, for the preview)
//   imported_character_ids  {<profile> = 1, ...}: the GH WoR list leaves them out
// --- the songs' bands ------------------------------------------------------------------------------------------------
//
// "Auto-assign characters to their songs" (ghwor_auto_assign_characters, local_docs/94 section 5): [song] blocks name
// a song by its WoR name (song=, the downloadable songs' dlcNNN; local_docs/164 section 5) and / or its title's and
// artist's localized-string keys (title_key, artist_key, hex; the same in the community's export of the songs as in
// their game), and its band (guitarist, bassist, drummer, vocalist: character ids), and
// guitarist_instrument, bassist_instrument and vocalist_instrument the presets they play in it (a singer's a guitar:
// GH Metallica's James). A member whose song instrument is not his own gets a hidden variant of his look with it
// (SongVariants: a profile of its own, his full body, in no menu), so the game
// builds the song's band as any profiles, nothing changed at run time. A game's songs get their band only when its
// option (imported_band_look_<game>, the launcher's Mods > Characters) is not off, in the look it names (the
// definitions' look=: the band's own, its alternate or its zombie band). Our scripts' data (imported_band_apply,
// src/imported_scripts.cpp):
//   imported_auto_assign   off, bots or all (ghwor_auto_assign_characters)
//   imported_song_bands    [{song (WoR's name) and / or title, artist (localized strings), guitarist, bassist,
//                          drummer, vocalist (a profile the game has, or none)}]: a member switched off is another look
//                          of the same character when one is on
//   imported_band_saved    the players' own characters while a band plays (imported_band_restore)
constexpr uint8_t kTypeLocalString = 0x1C;
constexpr const char* kPositions[] = {"guitarist", "bassist", "drummer", "vocalist"};

// A game band's looks (imported_band_look_<game>'s values but off, and the definitions' look= they name): its own
// (normal, 1), its alternate (alternate, 2: GH Van Halen's young, retro band; GH Metallica's 80s looks), its zombie
// band (zombie, GH Metallica's). Only GH Metallica's and GH Van Halen's songs have a band; the other games' songs only
// guests (guest=1).
struct LookOption {
  const char* option;
  const char* look;
};
std::vector<LookOption> BandLooks(const std::string& game) {
  if (game == "ghm") return {{"normal", "1"}, {"alternate", "2"}, {"zombie", "zombie"}};
  if (game == "ghvh") return {{"normal", "1"}, {"alternate", "2"}};
  return {};
}

// The start's values of the options (the launcher's), which Custom Settings changes in game (local_docs/174 step 3):
// a game band's look (off, normal, alternate, zombie) and a game's guests (on, off).
std::string LookSetting(const std::string& game) {
  std::string choice = "off";
  if (game == "ghvh") choice = LowerText(ghwor::GetSettings().imported_band_look_ghvh.Get());
  if (game == "ghm") choice = LowerText(ghwor::GetSettings().imported_band_look_ghm.Get());
  for (const LookOption& l : BandLooks(game)) {
    if (choice == l.option) return choice;
  }
  return "off";
}

bool GuestsOn(const std::string& game) {
  std::string choice = "off";
  if (game == "ghm") choice = LowerText(ghwor::GetSettings().imported_guests_ghm.Get());
  if (game == "gh5") choice = LowerText(ghwor::GetSettings().imported_guests_gh5.Get());
  if (game == "bh") choice = LowerText(ghwor::GetSettings().imported_guests_bh.Get());
  if (game == "gh3") choice = LowerText(ghwor::GetSettings().imported_guests_gh3.Get());
  if (game == "ghwt") choice = LowerText(ghwor::GetSettings().imported_guests_ghwt.Get());
  if (game == "gha") choice = LowerText(ghwor::GetSettings().imported_guests_gha.Get());
  return choice == "on";
}

// The games whose guests have an option (imported_guests_<game>).
constexpr const char* kGuestGames[] = {"gh3", "gha", "ghwt", "ghm", "gh5", "bh"};

// A definition by its id (switched off or not); nullptr when none.
const Character* Definition(const std::vector<Character>& definitions, const std::string& id) {
  if (id.empty()) return nullptr;
  for (const Character& d : definitions) {
    if (LowerText(d.Get("id")) == LowerText(id)) return &d;
  }
  return nullptr;
}

// The look that plays `id` in a song: itself when the game has it, else the first other look of the same character
// (game and group, from every definition, switched off or not); nullptr when none.
const Character* SongLook(const std::vector<Character>& present, const std::vector<Character>& definitions,
                          const std::string& id) {
  if (id.empty()) return nullptr;
  for (const Character& c : present) {
    if (LowerText(c.Get("id")) == LowerText(id) && c.Get("body").empty()) return &c;
  }
  for (const Character& d : definitions) {
    if (LowerText(d.Get("id")) != LowerText(id)) continue;
    const std::string group = d.Get("group").empty() ? id : d.Get("group");
    for (const Character& c : present) {
      if (c.Get("body").empty() && c.Get("game") == d.Get("game") &&
          (c.Get("group").empty() ? c.Get("id") : c.Get("group")) == group) {
        return &c;
      }
    }
  }
  return nullptr;
}

// The look of `id`'s character (its game and group) whose look= is `look`, when the game has it; nullptr otherwise.
const Character* LookOf(const std::vector<Character>& present, const std::vector<Character>& definitions,
                        const std::string& id, const std::string& look) {
  const Character* d = Definition(definitions, id);
  if (!d || d->Get("group").empty()) return nullptr;
  for (const Character& c : present) {
    if (c.Get("body").empty() && c.Get("game") == d->Get("game") && c.Get("group") == d->Get("group") &&
        c.Get("look") == look) {
      return &c;
    }
  }
  return nullptr;
}

// The game of a song's band: its first member's definition's.
std::string SongGame(const Character& song, const std::vector<Character>& definitions) {
  for (const char* position : kPositions) {
    if (const Character* d = Definition(definitions, song.Get(position))) return d->Get("game");
  }
  return "";
}

// A song's band (kPositions' looks, nullptr where the game has none): a guest's song (guest=1: GH Metallica's Lemmy and
// King Diamond, GH5's and Band Hero's guests) its members as the song names them; else each member in `look` (the
// definitions' look=) where the game has it, else as SongLook gives him (a pack without look= gives the members as the
// song names them).
using SongBand = std::array<const Character*, 4>;
SongBand SongBandOf(const Character& song, const std::vector<Character>& present,
                    const std::vector<Character>& definitions, const std::string& look) {
  SongBand band{};
  for (size_t i = 0; i < band.size(); ++i) {
    const std::string id = song.Get(kPositions[i]);
    const Character* c = song.Get("guest") == "1" || look.empty() ? nullptr : LookOf(present, definitions, id, look);
    band[i] = c ? c : SongLook(present, definitions, id);
  }
  return band;
}

// Every band a song can get in game (Custom Settings chooses among them at each song, local_docs/174 step 3): a guest's
// song its one band (option ""), a band's song one per look of its game (the option's value).
std::vector<std::pair<std::string, SongBand>> SongBands(const Character& song, const std::vector<Character>& present,
                                                        const std::vector<Character>& definitions) {
  std::vector<std::pair<std::string, SongBand>> out;
  if (song.Get("guest") == "1") {
    out.emplace_back("", SongBandOf(song, present, definitions, ""));
    return out;
  }
  for (const LookOption& l : BandLooks(SongGame(song, definitions))) {
    out.emplace_back(l.option, SongBandOf(song, present, definitions, l.look));
  }
  return out;
}

// A look with drum kits of its own (local_docs/114, 122): kit= (CAS_Drums parts of the definitions, hidden; one, Lars
// Ulrich's, or several, Alex Van Halen's five, separated by commas) and kit_skeleton= (its drummer skeleton with the
// kits' bones: their pieces are modelled there and the look's motion capture hits them there); kit_venues= (venue=kit,
// ...: the imported venues where the source game gave the drummer that kit) and kit_choice= (the setting whose number
// picks the kit elsewhere, imported_kit_ghvh; none: the first). A variant per kit (<id>__kit for one, <id>__kit<n> for
// several) is the look with that kit and drummer skeleton, a full body and a profile of its own in no menu, appended to
// `characters` (before AddCharacters); our imported_kit_apply puts one in the look's place when the look drums a song
// of a drummer's capture (imported_drummer_capture_songs): the venue's kit, else the chosen one. A kit the game lacks
// (its part left out) gives no variant.
struct KitChoice {
  std::map<std::string, std::string> chosen;                          // look = the variant outside its venues
  std::map<std::string, std::map<std::string, std::string>> venues;  // look = {venue = variant}
  std::map<std::string, std::vector<std::string>> choices;            // a look with kit_choice = its variants by kit
                                                                     // ("" a kit the game lacks)
  size_t variants = 0;
};

KitChoice KitVariants(uint8_t* base, std::vector<Character>& characters) {
  KitChoice out;
  std::set<uint32_t> in_drums;
  const uint32_t drums = GlobalArray(base, "CAS_Drums");
  for (uint32_t e : drums ? ArrayStructs(base, drums) : std::vector<uint32_t>()) {
    if (const uint32_t c = Component(base, e, QbKey("desc_id"))) in_drums.insert(L32(base, c + 8));
  }
  std::vector<Character> add;
  for (const Character& c : characters) {
    const std::string skeleton = c.Get("kit_skeleton");
    const std::vector<std::string> kits = SplitText(c.Get("kit"), ',');
    if (kits.empty() || skeleton.empty() || !c.Get("body").empty()) continue;
    const std::string look = c.Get("id");
    int choice = 1;
    if (c.Get("kit_choice") == "imported_kit_ghvh") choice = std::atoi(ghwor::GetSettings().imported_kit_ghvh.Get().c_str());
    std::map<std::string, std::string> variant_of;  // kit = variant
    for (size_t i = 0; i < kits.size(); ++i) {
      if (!in_drums.count(QbKey(kits[i]))) {
        REXLOG_WARN("[imported characters] '{}': its kit '{}' is not in CAS_Drums: the game's kits only", look,
                    kits[i]);
        continue;
      }
      Character v = c;
      v.fields["id"] = look + (kits.size() == 1 ? std::string("__kit") : "__kit" + std::to_string(i + 1));
      v.fields["body_skeleton2"] = skeleton;
      v.fields["drums"] = kits[i];
      v.fields["kit_of"] = look;
      for (const char* f : {"kit", "kit_skeleton", "kit_venues", "kit_choice"}) v.fields.erase(f);
      variant_of[kits[i]] = v.Get("id");
      if (int(i) + 1 == choice || !out.chosen.count(look)) out.chosen[look] = v.Get("id");
      add.push_back(std::move(v));
    }
    if (!c.Get("kit_choice").empty() && !variant_of.empty()) {
      std::vector<std::string>& by_kit = out.choices[look];
      for (const std::string& k : kits) by_kit.push_back(variant_of.count(k) ? variant_of[k] : std::string());
    }
    for (const std::string& pair : SplitText(c.Get("kit_venues"), ',')) {
      const size_t eq = pair.find('=');
      if (eq == std::string::npos) continue;
      auto it = variant_of.find(pair.substr(eq + 1));
      if (it != variant_of.end()) out.venues[look][pair.substr(0, eq)] = it->second;
    }
  }
  out.variants = add.size();
  characters.insert(characters.end(), add.begin(), add.end());
  return out;
}

// For our scripts: imported_kit_variants {look = its chosen kit variant} and imported_kit_venue_variants {look = {venue
// = its kit variant there}}, the looks and variants both in the game.
bool SetKitVariants(uint8_t* base, rex::kernel::ISystemHeap* memory, const KitChoice& kits,
                    const std::vector<MenuEntry>& added) {
  size_t pairs = kits.chosen.size() + kits.venues.size() + kits.choices.size();
  for (const auto& [look, venues] : kits.venues) pairs += venues.size();
  for (const auto& [look, variants] : kits.choices) pairs += variants.size();
  const uint32_t size = 128 + 32 * uint32_t(pairs);
  const uint32_t block = memory->SystemHeapAlloc(size);
  if (!block) return false;
  Arena arena(base, block, size);
  auto in_game = [&](const std::string& id) {
    return std::any_of(added.begin(), added.end(), [&](const MenuEntry& e) { return e.id == QbKey(id); });
  };
  StructBuilder s(base, arena), by_venue(base, arena);
  for (const auto& [look, variant] : kits.chosen) {
    if (in_game(look) && in_game(variant)) s.Add(QbKey(look), kTypeName, QbKey(variant));
  }
  for (const auto& [look, venues] : kits.venues) {
    if (!in_game(look)) continue;
    StructBuilder v(base, arena);
    for (const auto& [venue, variant] : venues) {
      if (!in_game(variant)) continue;
      v.Add(QbKey(venue), kTypeName, QbKey(variant));
      v.Add(QbKey(venue + "_encore"), kTypeName, QbKey(variant));   // its "(Encore)" entry (local_docs/110)
    }
    by_venue.Add(QbKey(look), kTypeStruct, v.address());
  }
  // imported_kit_choices {look = [its variant for kit 1, 2, ...]} (none: a kit not in the game): imported_kit_apply
  // takes the one $imported_kit_now_ghvh names (Custom Settings changes it in game, local_docs/174 step 3).
  StructBuilder choices(base, arena);
  for (const auto& [look, variants] : kits.choices) {
    if (!in_game(look)) continue;
    std::vector<uint32_t> names;
    for (const std::string& v : variants) names.push_back(!v.empty() && in_game(v) ? QbKey(v) : QbKey("none"));
    choices.Add(QbKey(look), kTypeArray, MakeArray(base, arena, kTypeName, names, 0));
  }
  return !arena.failed() && SetGlobal(base, arena, QbKey("imported_kit_variants"), kTypeStruct, s.address()) &&
         SetGlobal(base, arena, QbKey("imported_kit_venue_variants"), kTypeStruct, by_venue.address()) &&
         SetGlobal(base, arena, QbKey("imported_kit_choices"), kTypeStruct, choices.address());
}

// The variants the songs need (a member of the song's band who plays another instrument in it than his own: the
// guitarist's guitar, the bassist's bass, a singer's guitar), appended to `characters` (before AddCharacters):
// (look id, preset) in lower case -> the variant's id.
struct SongInstrument {
  size_t position;      // kPositions' index
  const char* key;      // the [song] line
  const char* kind;     // the look's line it replaces (guitar or bass)
};
constexpr SongInstrument kSongInstruments[] = {{0, "guitarist_instrument", "guitar"},
                                               {1, "bassist_instrument", "bass"},
                                               {3, "vocalist_instrument", "guitar"}};

std::map<std::pair<std::string, std::string>, std::string> SongVariants(
    std::vector<Character>& characters, const std::vector<Character>& definitions, const std::vector<Character>& songs,
    const std::map<std::string, InstrumentPreset>& presets) {
  std::map<std::pair<std::string, std::string>, std::string> variants;
  std::vector<Character> add;
  for (const Character& song : songs) {
   for (const auto& [option, band_of] : SongBands(song, characters, definitions)) {
    const SongBand* band = &band_of;
    for (const SongInstrument& si : kSongInstruments) {
      const std::string preset = song.Get(si.key);
      auto p = presets.find(LowerText(preset));
      if (p == presets.end() || p->second.bass != (si.kind[0] == 'b')) continue;
      const Character* look = (*band)[si.position];
      if (!look || LowerText(look->Get(si.kind)) == LowerText(preset)) continue;
      const std::pair<std::string, std::string> key{LowerText(look->Get("id")), LowerText(preset)};
      if (variants.count(key)) continue;
      Character v = *look;
      v.fields["id"] = look->Get("id") + "__" + preset;
      v.fields[si.kind] = preset;
      v.fields["body"] = look->Get("id");
      v.fields.erase("cloth");   // the base look's full body (and cloth) serves
      variants[key] = v.Get("id");
      add.push_back(std::move(v));
    }
   }
  }
  characters.insert(characters.end(), add.begin(), add.end());
  return variants;
}

// Our scripts' data for the songs' bands, every band each song can get (imported_band_apply picks at each song by the
// options' values in game, local_docs/174 step 3):
//   imported_song_bands      [{song and / or title, artist, guitarist, bassist, drummer, vocalist, game ("ghm"),
//                            look (normal, alternate, zombie) or guest = 1}]
//   imported_band_songs      {song = {game, guest, singer (0, 1 a guitar, 2 a bass)}}: the songs a [song] block names
//                            by song=, for their clips (a guest's song plays them with any band) and a singer with a
//                            guitar, both while that game's band or guests are on
//   imported_band_look_now_<game>  (ghm, ghvh) off, normal, alternate, zombie; imported_guests_now_<game> 1 / 0;
//                            imported_kit_now_ghvh 1-5: the options' values, the launcher's at the start
//   ghwor_cs_character_rows  [{kind (band, guests, kit), game}] the games Custom Settings' page lists
bool SetSongBands(uint8_t* base, rex::kernel::ISystemHeap* memory, const std::vector<Character>& songs,
                  const std::vector<Character>& present, const std::vector<Character>& definitions,
                  const std::vector<MenuEntry>& added,
                  const std::map<std::pair<std::string, std::string>, std::string>& variants,
                  bool alex_kits) {
  const uint32_t size = 8192 + 1024 * uint32_t(songs.size());
  const uint32_t block = memory->SystemHeapAlloc(size);
  if (!block) return false;
  Arena arena(base, block, size);
  const uint32_t locked = GlobalArray(base, "Preset_Musician_Profiles_Locked");
  const uint32_t empty_word = locked && L32(base, locked + 4) == 0 ? L32(base, locked) : 0x00010000;
  const uint32_t none = QbKey("none");
  auto in_game = [&](const std::string& id) {
    return std::any_of(added.begin(), added.end(), [&](const MenuEntry& e) { return e.id == QbKey(id); });
  };
  std::vector<uint32_t> entries;
  StructBuilder flags(base, arena);
  std::set<std::string> band_games, guest_games;
  int with_guitar = 0;
  for (const Character& song : songs) {
    // A song by its WoR name (song=: another package may give the same song other title keys, and the downloadable
    // songs' keys are not in our tables) and / or its title's and artist's keys.
    const uint32_t title = uint32_t(std::strtoul(song.Get("title_key").c_str(), nullptr, 16));
    const uint32_t artist = uint32_t(std::strtoul(song.Get("artist_key").c_str(), nullptr, 16));
    const uint32_t name = song.Get("song").empty() ? 0 : QbKey(song.Get("song"));
    if (!name && (!title || !artist)) {
      REXLOG_WARN("[imported characters] the song '{}' left out: no song, title_key or artist_key",
                  song.Get("source_song"));
      continue;
    }
    const std::string game = SongGame(song, definitions);
    const bool guest = song.Get("guest") == "1";
    bool any = false;
    for (const auto& [option, band] : SongBands(song, present, definitions)) {
      StructBuilder e(base, arena);
      if (name) e.Add(QbKey("song"), kTypeName, name);
      if (title && artist) {
        e.Add(QbKey("title"), kTypeLocalString, title);
        e.Add(QbKey("artist"), kTypeLocalString, artist);
      }
      e.Add(QbKey("game"), kTypeString, GuestString(base, arena, game));
      if (guest) e.Add(QbKey("guest"), kTypeInteger, 1);
      else e.Add(QbKey("look"), kTypeName, QbKey(option));
      int members = 0;
      for (size_t i = 0; i < band.size(); ++i) {
        const Character* look = band[i];
        std::string id = look ? look->Get("id") : "";
        for (const SongInstrument& si : kSongInstruments) {
          if (!look || si.position != i) continue;
          auto v = variants.find({LowerText(id), LowerText(song.Get(si.key))});
          if (v != variants.end() && in_game(v->second)) {
            id = v->second;
            ++with_guitar;
          }
        }
        const bool ok = !id.empty() && in_game(id);
        e.Add(QbKey(kPositions[i]), kTypeName, ok ? QbKey(id) : none);
        members += ok ? 1 : 0;
      }
      if (members) {
        entries.push_back(e.address());
        any = true;
      }
    }
    if (!any) continue;
    (guest ? guest_games : band_games).insert(game);
    if (name) {
      StructBuilder f(base, arena);
      f.Add(QbKey("game"), kTypeString, GuestString(base, arena, game));
      f.Add(QbKey("guest"), kTypeInteger, guest ? 1 : 0);
      const int singer = song.Get("vocalist_guitar") != "1" ? 0 : song.Get("vocalist_bass") == "1" ? 2 : 1;
      f.Add(QbKey("singer"), kTypeInteger, uint32_t(singer));
      flags.Add(name, kTypeStruct, f.address());
    }
  }
  std::string mode = LowerText(ghwor::GetSettings().auto_assign_characters.Get());
  if (mode != "bots" && mode != "off") mode = "all";
  // The rows of Custom Settings' page: each game's band, its guests, Alex's kit (GH Van Halen's band on its page).
  std::vector<uint32_t> rows;
  auto row = [&](const char* kind, const std::string& game, const char* text) {
    StructBuilder r(base, arena);
    r.Add(QbKey("kind"), kTypeName, QbKey(kind));
    r.Add(QbKey("game"), kTypeString, GuestString(base, arena, game));
    r.Add(QbKey("name"), kTypeWideString, GuestWideString(base, arena, text));
    rows.push_back(r.address());
  };
  for (const auto& [game, text] : kGames) {
    if (band_games.count(game)) row("band", game, text);
    if (guest_games.count(game)) row("guests", game, text);
    if (std::string_view(game) == "ghvh" && alex_kits) row("kit", game, text);
  }
  StructBuilder saved(base, arena);
  bool ok = !arena.failed() &&
            SetGlobal(base, arena, QbKey("imported_song_bands"), kTypeArray,
                      MakeStructArray(base, arena, entries, empty_word)) &&
            SetGlobal(base, arena, QbKey("imported_band_songs"), kTypeStruct, flags.address()) &&
            SetGlobal(base, arena, QbKey("imported_band_saved"), kTypeStruct, saved.address()) &&
            SetGlobal(base, arena, QbKey("imported_auto_assign"), kTypeName, QbKey(mode)) &&
            SetGlobal(base, arena, QbKey("ghwor_cs_character_rows"), kTypeArray,
                      MakeStructArray(base, arena, rows, empty_word));
  for (const char* game : {"ghm", "ghvh"}) {
    ok = ok && SetGlobal(base, arena, QbKey(std::string("imported_band_look_now_") + game), kTypeName,
                         QbKey(LookSetting(game)));
  }
  for (const char* game : kGuestGames) {
    ok = ok && SetGlobal(base, arena, QbKey(std::string("imported_guests_now_") + game), kTypeInteger,
                         GuestsOn(game) ? 1 : 0);
  }
  const int kit = std::clamp(std::atoi(ghwor::GetSettings().imported_kit_ghvh.Get().c_str()), 1, 5);
  ok = ok && SetGlobal(base, arena, QbKey("imported_kit_now_ghvh"), kTypeInteger, uint32_t(kit));
  if (ok && !songs.empty()) {
    REXLOG_INFO("[imported characters] {} bands for {} songs of imported characters ({} members with their song's "
                "instrument, {} variants); GH Van Halen's band {}, GH Metallica's {}, for {}; {} rows in Custom "
                "Settings",
                entries.size(), songs.size(), with_guitar, variants.size(), LookSetting("ghvh"), LookSetting("ghm"),
                mode, rows.size());
  }
  return ok;
}

// --- the songs' props ------------------------------------------------------------------------------------------------
//
// [song_prop] blocks (local_docs/182, the launcher's WtProp): a prop a song's capture puts in a band member's hand (GH Van
// Halen's drill in Intruder / (Oh) Pretty Woman), a hidden part of the microphone slot (CAS_Mic: WoR builds every
// guitarist and bassist with a microphone it keeps hidden) that a pack's [instrument] added. Whoever plays the block's
// part in that song is built with it, and it is shown while the prop's bone is within `distance` of the hand's during
// the song's clips (imported_song_prop_*, src/imported_scripts.cpp). Our scripts' data:
//   imported_song_props     {<song> = {part, prop (the CAS_Mic part), bone (the prop's), hand (the bone that holds
//                           it), distance2 (metres squared)}}
//   imported_song_prop_ids  {<prop> = 1, ...}: the props, for a band member's tag (create_band_member)
bool SetSongProps(uint8_t* base, rex::kernel::ISystemHeap* memory, const std::vector<Character>& props) {
  const uint32_t size = 1024 + 256 * uint32_t(props.size());
  const uint32_t block = memory->SystemHeapAlloc(size);
  if (!block) return false;
  Arena arena(base, block, size);
  const uint32_t k_desc = QbKey("desc_id");
  std::set<uint32_t> mics;
  if (const uint32_t array = GlobalArray(base, "CAS_Mic")) {
    for (uint32_t e : ArrayStructs(base, array)) {
      const uint32_t c = Component(base, e, k_desc);
      if (c) mics.insert(L32(base, c + 8));
    }
  }
  StructBuilder songs(base, arena), ids(base, arena);
  std::set<uint32_t> songs_done, ids_done;
  const bool on = ghwor::GetSettings().imported_song_props.Get();
  if (!on && !props.empty()) {
    REXLOG_INFO("[imported characters] the songs' props off (ghwor_imported_song_props = false)");
  }
  for (const Character& p : props) {
    if (!on) break;
    const std::string song = p.Get("song"), prop = p.Get("prop");
    if (song.empty() || prop.empty() || p.Get("bone").empty() || p.Get("hand").empty()) {
      REXLOG_WARN("[imported characters] a song's prop left out: no song, prop, bone or hand");
      continue;
    }
    if (!mics.count(QbKey(prop))) {
      REXLOG_WARN("[imported characters] the prop '{}' of {} left out: not among the game's microphones (its pack's "
                  "instruments switched off or not imported)",
                  prop, song);
      continue;
    }
    if (!songs_done.insert(QbKey(song)).second) continue;
    float distance = std::strtof(p.Get("distance").c_str(), nullptr);
    if (!(distance > 0.0f && distance < 5.0f)) distance = 0.3f;
    const float distance2 = distance * distance;
    uint32_t bits;
    std::memcpy(&bits, &distance2, 4);
    StructBuilder e(base, arena);
    e.Add(QbKey("part"), kTypeName, QbKey(p.Get("part").empty() ? std::string("guitar") : p.Get("part")));
    e.Add(QbKey("prop"), kTypeName, QbKey(prop));
    e.Add(QbKey("bone"), kTypeName, QbKey(p.Get("bone")));
    e.Add(QbKey("hand"), kTypeName, QbKey(p.Get("hand")));
    e.Add(QbKey("distance2"), kTypeFloat, bits);
    songs.Add(QbKey(song), kTypeStruct, e.address());
    if (ids_done.insert(QbKey(prop)).second) ids.Add(QbKey(prop), kTypeInteger, 1);
  }
  const bool ok = !arena.failed() &&
                  SetGlobal(base, arena, QbKey("imported_song_props"), kTypeStruct, songs.address()) &&
                  SetGlobal(base, arena, QbKey("imported_song_prop_ids"), kTypeStruct, ids.address());
  if (ok && !songs_done.empty()) {
    REXLOG_INFO("[imported characters] {} songs with a prop in a band member's hand (shown while it is held)",
                songs_done.size());
  }
  return ok;
}

// The characters a page of "Elige un rockero" / the Rocker Creator lists (SetRockerMenu).
constexpr size_t kRockerPageSize = 50;

bool SetRockerMenu(uint8_t* base, rex::kernel::ISystemHeap* memory, const std::vector<MenuEntry>& all_entries) {
  std::vector<MenuEntry> entries;   // the hidden ones (songs' variants) are only in imported_character_ids
  for (const MenuEntry& e : all_entries) {
    if (!e.hidden) entries.push_back(e);
  }
  const uint32_t size = 8192 + 768 * uint32_t(all_entries.size());
  const uint32_t block = memory->SystemHeapAlloc(size);
  if (!block) return false;
  Arena arena(base, block, size);
  const uint32_t locked = GlobalArray(base, "Preset_Musician_Profiles_Locked");
  const uint32_t empty_word = locked && L32(base, locked + 4) == 0 ? L32(base, locked) : 0x00010000;
  // Games in kGames' order, then any other in the definitions' order; characters and variants in the definitions'.
  std::vector<std::string> games;
  for (const auto& [id, text] : kGames) {
    for (const MenuEntry& e : entries) {
      if (e.game == id) {
        games.push_back(id);
        break;
      }
    }
  }
  for (size_t l = 0; l < Lists().names.size(); ++l) {
    for (const MenuEntry& e : entries) {
      if (e.game == ListGame(l)) {
        games.push_back(e.game);
        break;
      }
    }
  }
  for (const MenuEntry& e : entries) {
    if (std::find(games.begin(), games.end(), e.game) == games.end()) games.push_back(e.game);
  }
  std::vector<uint32_t> game_structs;
  StructBuilder ids(base, arena);
  for (const MenuEntry& e : all_entries) {
    if (e.hidden) ids.Add(e.id, kTypeInteger, 1);
  }
  for (const std::string& game : games) {
    std::vector<std::string> groups;
    for (const MenuEntry& e : entries) {
      if (e.game == game && std::find(groups.begin(), groups.end(), e.group) == groups.end()) groups.push_back(e.group);
    }
    std::vector<uint32_t> character_structs;
    std::vector<std::string> character_names;
    for (const std::string& group : groups) {
      std::vector<uint32_t> variant_structs;
      const MenuEntry* first = nullptr;
      for (const MenuEntry& e : entries) {
        if (e.game != game || e.group != group) continue;
        if (!first) first = &e;
        StructBuilder v(base, arena);
        v.Add(QbKey("id"), kTypeName, e.id);
        v.Add(QbKey("text"), kTypeWideString, GuestWideString(base, arena, e.variant.empty() ? e.name : e.variant));
        variant_structs.push_back(v.address());
        ids.Add(e.id, kTypeInteger, 1);
      }
      StructBuilder c(base, arena);
      c.Add(QbKey("id"), kTypeName, QbKey(game + "_" + group));
      character_names.push_back(first->group_name.empty() ? group : first->group_name);
      c.Add(QbKey("text"), kTypeWideString, GuestWideString(base, arena, character_names.back()));
      c.Add(QbKey("first"), kTypeName, first->id);
      c.Add(QbKey("variants"), kTypeArray, MakeStructArray(base, arena, variant_structs, empty_word));
      character_structs.push_back(c.address());
    }
    std::string text = game;
    for (const auto& [id, name] : kGames) {
      if (game == id) text = name;
    }
    for (size_t l = 0; l < Lists().names.size(); ++l) {
      if (game == ListGame(l)) text = Lists().names[l];
    }
    // Pages of kRockerPageSize characters for a game with more (an empty array otherwise): one menu level of a few
    // hundred elements runs out of the UI's element pools (local_docs/112: the Rocker Creator crashed with 188). A
    // page names its numbers and its first and last characters, "51-100 (Grim Ripper #3 - Slash #7)" (no game name:
    // the lobby's element is narrow); the menus list its characters [first, first + count).
    std::vector<uint32_t> page_structs;
    if (character_structs.size() > kRockerPageSize) {
      for (size_t at = 0; at < character_structs.size(); at += kRockerPageSize) {
        const size_t count = std::min(kRockerPageSize, character_structs.size() - at);
        StructBuilder pg(base, arena);
        pg.Add(QbKey("id"), kTypeName, QbKey(game + "_page_" + std::to_string(at / kRockerPageSize)));
        pg.Add(QbKey("text"), kTypeWideString,
               GuestWideString(base, arena,
                               std::to_string(at + 1) + "-" + std::to_string(at + count) + " (" + character_names[at] +
                                   " - " + character_names[at + count - 1] + ")"));
        pg.Add(QbKey("first"), kTypeInteger, uint32_t(at));
        pg.Add(QbKey("count"), kTypeInteger, uint32_t(count));
        page_structs.push_back(pg.address());
      }
    }
    StructBuilder g(base, arena);
    g.Add(QbKey("id"), kTypeName, QbKey(game));
    g.Add(QbKey("text"), kTypeWideString, GuestWideString(base, arena, text));
    g.Add(QbKey("characters"), kTypeArray, MakeStructArray(base, arena, character_structs, empty_word));
    g.Add(QbKey("pages"), kTypeArray, MakeStructArray(base, arena, page_structs, empty_word));
    game_structs.push_back(g.address());
  }
  StructBuilder menu(base, arena);
  menu.Add(QbKey("wor_text"), kTypeWideString, GuestWideString(base, arena, "GH WoR"));
  menu.Add(QbKey("games"), kTypeArray, MakeStructArray(base, arena, game_structs, empty_word));
  // The Rocker Creator's level (src/imported_scripts.cpp, imported_creator_*): top (CREAR ROCKERO, the created
  // rockers, GH WoR and the games), wor (the game's Guitar Heroes), game (imported_creator_game's characters, or its
  // pages when it has some), page (imported_creator_page's characters) or character (imported_creator_character's
  // variants of that game); imported_creator_focus the element to focus when a level is built again on the way back
  // up (none: the game's own focus). ui_init_character_selection sets top.
  return !arena.failed() && SetGlobal(base, arena, QbKey("imported_rocker_menu"), kTypeStruct, menu.address()) &&
         SetGlobal(base, arena, QbKey("imported_character_ids"), kTypeStruct, ids.address()) &&
         SetGlobal(base, arena, QbKey("imported_creator_level"), kTypeName, QbKey("top")) &&
         SetGlobal(base, arena, QbKey("imported_creator_game"), kTypeInteger, 0) &&
         SetGlobal(base, arena, QbKey("imported_creator_page"), kTypeInteger, 0) &&
         SetGlobal(base, arena, QbKey("imported_creator_character"), kTypeInteger, 0) &&
         SetGlobal(base, arena, QbKey("imported_creator_focus"), kTypeName, QbKey("none"));
}

// A game script's body as qb.pab put it in memory (decompressed); false with `error` when there is none.
bool GameScriptBody(const uint8_t* base, uint32_t key, std::vector<uint8_t>& body, std::string& error) {
  const uint32_t node = GlobalNode(base, key);
  if (!node || base[node + 2] != kTypeScript) {
    error = "the game has no script of that name";
    return false;
  }
  const uint32_t blob = L32(base, node + 12);
  const uint32_t usize = blob ? L32(base, blob + 4) : 0, csize = blob ? L32(base, blob + 8) : 0;
  if (!blob || usize == 0 || usize > (1u << 20) || csize > usize) {
    error = "its block is not qb.pab's";
    return false;
  }
  const std::span<const uint8_t> data(base + blob + 12, csize);
  body = csize < usize ? qb::Lzss(data, usize) : std::vector<uint8_t>(data.begin(), data.end());
  if (body.size() != usize) {
    error = "its body not decompressed";
    return false;
  }
  return true;
}

// The scripts of a cas_imported.qbc (above) into `scripts`, replacing ours by name; false for a damaged file.
bool ReadScriptsFile(const std::string& data, std::vector<qb::Script>& scripts, int& replaced, int& added) {
  if (data.size() < 8 || data.compare(0, 4, "QBC1") != 0) return false;
  const uint32_t count = LE32(data, 4);
  std::vector<qb::Script> file;
  size_t at = 8;
  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t size = LE32(data, at + 8);
    if (at + 12 + size > data.size() || size > (1u << 20)) return false;
    qb::Script s;
    s.key = LE32(data, at);
    s.checksum = LE32(data, at + 4);
    s.body.assign(data.begin() + at + 12, data.begin() + at + 12 + size);
    file.push_back(std::move(s));
    at += 12 + ((size + 3) & ~3u);
  }
  for (qb::Script& s : file) {
    auto it = std::find_if(scripts.begin(), scripts.end(), [&](const qb::Script& o) { return o.key == s.key; });
    if (it != scripts.end()) {
      s.name = it->name;
      *it = std::move(s);
      ++replaced;
    } else {
      scripts.push_back(std::move(s));
      ++added;
    }
  }
  return true;
}

// The imported songs' folders (RecompLauncher's kImportedSongsPrefix, "imported-songs-<game>", in the downloadable
// content folder <user data>\0000000000000000\41560883\00000002): their manifests' names as the game asks for a
// folder's ("cmanifest_%x.pak", the key of its display name: the folder's name in lower case, any other character than
// a letter or a digit an underscore, cut at 42; docs/technical/dlc.md), for imported_resolve_song_folders (src/imported_scripts.cpp).
// The imported songs' content folders (imported-songs-<game>), with their names in lower case.
std::vector<std::pair<std::filesystem::path, std::string>> ImportedSongFolders() {
  std::vector<std::pair<std::filesystem::path, std::string>> folders;
  const std::filesystem::path user_root = REX_PATHS().user_root.Get();
  if (user_root.empty()) return folders;
  const std::filesystem::path content = user_root / "0000000000000000" / "41560883" / "00000002";
  std::error_code ec;
  for (const auto& entry : std::filesystem::directory_iterator(content, ec)) {
    std::error_code dir_ec;
    if (!entry.is_directory(dir_ec)) continue;
    std::string lower = rex::string::PathToUTF8(entry.path().filename());
    std::transform(lower.begin(), lower.end(), lower.begin(), [](char c) { return char(std::tolower(uint8_t(c))); });
    if (lower.rfind("imported-songs-", 0) != 0) continue;
    folders.emplace_back(entry.path(), lower);
  }
  return folders;
}

std::vector<std::string> ImportedSongManifests() {
  std::vector<std::string> names;
  for (const auto& [path, lower] : ImportedSongFolders()) {
    std::string key_name = lower.substr(0, 42);
    for (char& c : key_name) {
      if (!std::isalnum(uint8_t(c))) c = '_';
    }
    char name[32];
    std::snprintf(name, sizeof(name), "cmanifest_%x.pak", QbKey(key_name));
    names.push_back(name);
  }
  std::sort(names.begin(), names.end());
  return names;
}

// The songs a folder's songs.txt (written by the converter) gives `note`: a line "<song> <note> ...". Notes:
//   vocalist_guitar  the capture's singer plays a guitar (James in GH Metallica's; local_docs/108 section 14): the
//                    singer gets GH5's vocals_and_guitar (imported_scripts.cpp, PatchSingerGuitarBuild)
//   vocalist_bass    with vocalist_guitar: the instrument is a bass (Lemmy in Ace of Spades, local_docs/118)
//   default_band     WoR's props name a band of its own for the song (Ace of Spades: Band_Lemmy), which stops its
//                    clips outside the career: the imported clips play with any band (PatchMomentsBand)
//   drummer_capture  the song's clips give the drummer a capture (local_docs/114): a look with a kit of its own drums
//                    it with that kit (imported_kit_apply)
//   kit_notes        the song's scriptevents carry GH Metallica's kit notes (imported_kit_note, local_docs/114): the
//                    kit follows them during a drummer's clip
//   round_flags      the song's scriptevents change GH Metallica's round stage (imported_round_node_flag,
//                    local_docs/115)
// None when the songs' motion capture is off.
std::vector<uint32_t> ImportedSongsWithNote(std::string_view note) {
  std::vector<uint32_t> songs;
  if (!ghwor::GetSettings().imported_song_mocap.Get()) return songs;
  for (const auto& [path, lower] : ImportedSongFolders()) {
    std::ifstream in(path / "songs.txt");
    std::string line;
    while (std::getline(in, line)) {
      std::istringstream words(line);
      std::string song, word;
      if (!(words >> song) || song[0] == '#') continue;
      while (words >> word) {
        if (word == note) songs.push_back(QbKey(song));
      }
    }
  }
  std::sort(songs.begin(), songs.end());
  songs.erase(std::unique(songs.begin(), songs.end()), songs.end());
  return songs;
}

// The band loop sets the imported songs' anim structs name (GH Metallica's band's own loops; local_docs/108 section
// 19): a folder's loops.txt, written by the converter, a line a leaf, "set.component.component... = anim anim ..."
// (a name, or #XXXXXXXX for its key). The game's own sets are globals of its qb.pak; a package's own globals would go
// in its content index pak, which the game loads for the newest package only (get_latest_content_index_file), so
// these are made globals at the start. Their anims are in the songs' paks or in the game's own archive of loops
// (kLoopArchives), whose lists are here too: a line with one key on the left, the animations the game loads for a
// member whose .perf names that list, put next to the game's own in g_gh5_anim_sets (queue_gh5_anim_loops). Made
// whatever the switches: the songs' .perf names them. nodes[0] is the root, its children the sets; a node without
// children a leaf, an array of names.
struct LoopNode {
  uint32_t key = 0;
  std::vector<size_t> children;
  std::vector<uint32_t> anims;
};

uint32_t LoopKey(const std::string& word) {
  if (word.size() == 9 && word[0] == '#') return uint32_t(std::strtoul(word.c_str() + 1, nullptr, 16));
  return QbKey(word);
}

// `lists` gets the lists, each once.
std::vector<LoopNode> ImportedLoopSets(std::vector<std::pair<uint32_t, std::vector<uint32_t>>>& lists) {
  std::vector<LoopNode> nodes(1);
  std::set<uint32_t> listed;
  for (const auto& [path, lower] : ImportedSongFolders()) {
    std::ifstream in(path / "loops.txt");
    std::string line;
    while (std::getline(in, line)) {
      const size_t eq = line.find('=');
      // A comment is "# ...": a line can start with a key, "#XXXXXXXX".
      if (line.rfind("# ", 0) == 0 || eq == std::string::npos) continue;
      std::vector<uint32_t> keys;
      std::istringstream left(Trim(line.substr(0, eq)));
      for (std::string part; std::getline(left, part, '.');) {
        part = Trim(part);
        if (!part.empty()) keys.push_back(LoopKey(part));
      }
      std::vector<uint32_t> anims;
      std::istringstream right(line.substr(eq + 1));
      for (std::string word; right >> word;) anims.push_back(LoopKey(word));
      if (keys.empty() || anims.empty()) continue;
      if (keys.size() == 1) {
        if (listed.insert(keys[0]).second) lists.emplace_back(keys[0], std::move(anims));
        continue;
      }
      size_t node = 0;
      for (uint32_t key : keys) {
        if (!nodes[node].anims.empty()) break;  // a leaf already: the line does not fit the set
        size_t next = 0;
        for (size_t c : nodes[node].children) {
          if (nodes[c].key == key) next = c;
        }
        if (!next) {
          next = nodes.size();
          nodes.push_back(LoopNode{key, {}, {}});
          nodes[node].children.push_back(next);
        }
        node = next;
      }
      if (nodes[node].children.empty()) nodes[node].anims = std::move(anims);
    }
  }
  return nodes;
}

// `leaves`: the arrays made, one for the leaves with the same animations (most sets have nine, of three kinds).
uint32_t MakeLoopNode(uint8_t* base, Arena& arena, const std::vector<LoopNode>& nodes, size_t i,
                      std::map<std::vector<uint32_t>, uint32_t>& leaves) {
  if (nodes[i].children.empty()) {
    uint32_t& leaf = leaves[nodes[i].anims];
    if (!leaf) leaf = MakeArray(base, arena, kTypeName, nodes[i].anims, 0x00010000);
    return leaf;
  }
  StructBuilder s(base, arena);
  for (size_t c : nodes[i].children) {
    s.Add(nodes[c].key, nodes[c].children.empty() ? kTypeArray : kTypeStruct, MakeLoopNode(base, arena, nodes, c, leaves));
  }
  return s.address();
}

// --- The drum kit's cymbals during the drummer's clips (local_docs/114) --------------------------------------------
// WoR moves the cymbals and the hi-hat when the drummer hits them (hit_drumkit_piece into Drum_Kit_Branch's four
// blends), but Drum_Kit_Branch is drumdroid_tree's first input (applydifference [Drum_Kit_Branch, the drummer]), and
// new_drummer_static_tree's Switch moment_blend plays either a moment (moment_branch: a clip) or drumdroid_tree. So
// during a capture clip of an imported song the hits reached a branch that was off and the cymbals stood still. The
// kit's applydifference node is moved above that Switch: drumdroid_tree keeps the drummer alone, and the kit's
// difference is added to whichever branch plays. Only existing nodes are moved (three pointers in the trees' arrays),
// so every blend id stays unique. WoR's own songs give the drummer no clip; its moments get the hits too.
struct TreeSlot {
  uint32_t slot = 0;  // where the array holds the element (the array's +8 for one element, else its list's entry)
  uint32_t node = 0;  // the element, a struct
};

// A tree node's inputs: the struct's unnamed array of structs (0 when it has none).
uint32_t TreeInputs(const uint8_t* base, uint32_t s) {
  for (uint32_t c = L32(base, s + 4), guard = 0; c && guard < 1000; c = L32(base, c + 12), ++guard) {
    if (L32(base, c + 4) == 0 && base[c + 2] == kTypeArray) {
      const uint32_t array = L32(base, c + 8);
      return array && base[array + 2] == kTypeStruct ? array : 0;
    }
  }
  return 0;
}

std::vector<TreeSlot> TreeInputSlots(const uint8_t* base, uint32_t s) {
  std::vector<TreeSlot> out;
  const uint32_t array = TreeInputs(base, s);
  if (!array) return out;
  const uint32_t count = L32(base, array + 4);
  if (count == 1) return {{array + 8, L32(base, array + 8)}};
  const uint32_t list = L32(base, array + 8);
  for (uint32_t i = 0; i < count && i < 64; ++i) out.push_back({list + 4 * i, L32(base, list + 4 * i)});
  return out;
}

// The first node under `s` (depth first, by the inputs only: a {$global} input is not followed) that `match` takes.
template <typename Match>
TreeSlot FindTreeNode(const uint8_t* base, uint32_t s, const Match& match, int depth = 0) {
  if (!s || depth > 40) return {};
  for (const TreeSlot& in : TreeInputSlots(base, s)) {
    if (!in.node) continue;
    if (match(in.node)) return in;
    const TreeSlot found = FindTreeNode(base, in.node, match, depth + 1);
    if (found.slot) return found;
  }
  return {};
}

uint32_t NodeValue(const uint8_t* base, uint32_t s, uint32_t key) {
  const uint32_t c = Component(base, s, key);
  return c ? L32(base, c + 8) : 0;
}

bool MoveDrumKitAboveClips(uint8_t* base) {
  if (!ghwor::GetSettings().imported_song_mocap.Get() || !ghwor::GetSettings().imported_song_drummer_mocap.Get()) return false;
  const uint32_t static_node = GlobalNode(base, QbKey("new_drummer_static_tree"));
  const uint32_t droid_node = GlobalNode(base, QbKey("drumdroid_tree"));
  const uint32_t static_tree = static_node && base[static_node + 2] == kTypeStruct ? L32(base, static_node + 12) : 0;
  const uint32_t droid_tree = droid_node && base[droid_node + 2] == kTypeStruct ? L32(base, droid_node + 12) : 0;
  if (!static_tree || !droid_tree) {
    REXLOG_WARN("[imported songs] the drummer's trees not found: the cymbals stay still during a drummer's clip");
    return false;
  }
  const uint32_t kit_key = QbKey("Drum_Kit_Branch");
  const uint32_t apply_key = QbKey("applydifference");
  const uint32_t type_key = QbKey("type");
  // {type=Switch, id=moment_blend, [moment branch, {$drumdroid_tree}]}
  const TreeSlot clip_switch = FindTreeNode(base, static_tree, [&](uint32_t s) {
    return NodeValue(base, s, QbKey("id")) == QbKey("moment_blend");
  });
  // {type=applydifference, strength=1, [{$Drum_Kit_Branch}, the drummer]}
  const TreeSlot kit_apply = FindTreeNode(base, droid_tree, [&](uint32_t s) {
    if (NodeValue(base, s, type_key) != apply_key) return false;
    const std::vector<TreeSlot> in = TreeInputSlots(base, s);
    if (in.size() != 2 || !in[0].node) return false;
    const uint32_t first = L32(base, in[0].node + 4);  // {$Drum_Kit_Branch}: one component naming the global
    return first && L32(base, first + 8) == kit_key && !L32(base, first + 12);
  });
  const std::vector<TreeSlot> kit_inputs =
      kit_apply.node ? TreeInputSlots(base, kit_apply.node) : std::vector<TreeSlot>();
  if (!clip_switch.slot || !kit_apply.slot || kit_inputs.size() != 2 || !kit_inputs[1].node) {
    REXLOG_WARN("[imported songs] the drummer's trees not as expected (clip switch {:08X}, kit node {:08X}): the "
                "cymbals stay still during a drummer's clip",
                clip_switch.node, kit_apply.node);
    return false;
  }
  S32(base, kit_apply.slot, kit_inputs[1].node);     // drumdroid_tree: the drummer without the kit
  S32(base, kit_inputs[1].slot, clip_switch.node);   // the kit's difference over the clip switch
  S32(base, clip_switch.slot, kit_apply.node);       // new_drummer_static_tree: the kit's node where the switch was
  REXLOG_INFO("[imported songs] the drum kit's cymbals move during the drummer's clips too (Drum_Kit_Branch above "
              "moment_blend)");
  return true;
}

// Lars's kit has a fourth cymbal (GH Metallica's GH_Drum_Cymbal_4, bone 123; a tom's on WoR's kit), which WoR's
// Drum_Kit_Branch has no blend for: a fifth input, db_drum_cymbal_4, a copy of db_drum_cymbal_3's node with its own
// id (local_docs/114 "The cymbals Lars hits"). Default_Kit_anims gives it its still branch, imported_kit_hit its hits.
bool AddFourthCymbalBlend(uint8_t* base, Arena& arena) {
  const uint32_t node = GlobalNode(base, QbKey("Drum_Kit_Branch"));
  const uint32_t kit = node && base[node + 2] == kTypeStruct ? L32(base, node + 12) : 0;
  const uint32_t inputs = kit ? TreeInputs(base, kit) : 0;
  const std::vector<TreeSlot> in = kit ? TreeInputSlots(base, kit) : std::vector<TreeSlot>();
  const uint32_t count = Component(base, kit, QbKey("num_inputs"));
  if (!inputs || in.size() != 4 || !in[2].node || !count || base[count + 2] != kTypeInteger ||
      L32(base, count + 8) != 4 || NodeValue(base, in[2].node, QbKey("id")) != QbKey("db_drum_cymbal_3")) {
    REXLOG_WARN("[imported songs] Drum_Kit_Branch not as expected: Lars's fourth cymbal stays still in his clips");
    return false;
  }
  const uint32_t blend =
      CloneStruct(base, arena, in[2].node, {}, {{QbKey("id"), kTypeName, QbKey("db_drum_cymbal_4")}});
  if (!blend || !AppendToArray(base, arena, inputs, {blend})) return false;
  S32(base, count + 8, 5);
  return true;
}

// A song's scriptevents run only scripts of g_valid_script_events (CheckValidScriptEvents, sub_821E3718, drops the
// others): `name` added to it.
bool AddValidScriptEventKey(uint8_t* base, Arena& arena, uint32_t key) {
  const uint32_t array = GlobalArray(base, "g_valid_script_events");
  const uint32_t count = array ? L32(base, array + 4) : 0;
  if (count < 2 || base[array + 2] != kTypeName) return false;
  const uint32_t old = L32(base, array + 8);
  for (uint32_t i = 0; i < count; ++i) {
    if (L32(base, old + 4 * i) == key) return true;
  }
  const uint32_t list = arena.Alloc(4 * (count + 1));
  if (!list) return false;
  std::memcpy(base + list, base + old, 4 * count);
  S32(base, list + 4 * count, key);
  S32(base, array + 8, list);
  S32(base, array + 4, count + 1);
  return true;
}
bool AddValidScriptEvent(uint8_t* base, Arena& arena, std::string_view name) {
  return AddValidScriptEventKey(base, arena, QbKey(name));
}

// The imported songs' own scripts their scriptevents call (songs.txt's "event:#XXXXXXXX", the launcher's
// OwnScriptEvents: World Tour's Crazy Train, Mr. Crowley, Misery Business; local_docs/168), by their keys.
std::vector<uint32_t> ImportedSongEvents() {
  std::vector<uint32_t> keys;
  if (!ghwor::GetSettings().imported_song_mocap.Get()) return keys;
  for (const auto& [path, lower] : ImportedSongFolders()) {
    std::ifstream in(path / "songs.txt");
    std::string line;
    while (std::getline(in, line)) {
      std::istringstream words(line);
      std::string song, word;
      if (!(words >> song) || song[0] == '#') continue;
      while (words >> word) {
        if (word.rfind("event:#", 0) == 0 && word.size() == 15) {
          keys.push_back(uint32_t(std::strtoul(word.c_str() + 7, nullptr, 16)));
        }
      }
    }
  }
  std::sort(keys.begin(), keys.end());
  keys.erase(std::unique(keys.begin(), keys.end()), keys.end());
  return keys;
}

// Our scripts into the game's globals: the count put in; `loaded` gets their keys. Without anything imported
// (`with_imports` false) only online play's (imported_scripts.h), which read none of our data.
// The song list's search's texts (local_docs/150), in the game's language (kernel.user_language: 3 German, 4 French,
// 5 Spanish, 6 Italian, else English).
std::vector<std::pair<const char*, const char*>> SongSearchTexts() {
  switch (ghwor::SettingValue<uint32_t>("kernel.user_language", 1)) {
    case 3:
      return {{"title", "SUCHEN NACH"}, {"song", "Song"}, {"artist", "K\xC3\xBCnstler"}, {"album", "Album"},
              {"charter", "Charter"}, {"genre", "Genre"}, {"search", "SUCHEN"}, {"clear", "SUCHE L\xC3\x96SCHEN"},
              {"no_results", "KEINE TREFFER"}, {"range", "%a - %b"}};
    case 4:
      return {{"title", "RECHERCHER PAR"}, {"song", "Chanson"}, {"artist", "Artiste"}, {"album", "Album"},
              {"charter", "Charter"}, {"genre", "Genre"}, {"search", "RECHERCHER"},
              {"clear", "EFFACER LA RECHERCHE"}, {"no_results", "AUCUN R\xC3\x89SULTAT"}, {"range", "%a - %b"}};
    case 5:
      return {{"title", "BUSCAR POR"}, {"song", "Canci\xC3\xB3n"}, {"artist", "Artista"}, {"album", "\xC3\x81lbum"},
              {"charter", "Charter"}, {"genre", "G\xC3\xA9nero"}, {"search", "BUSCAR"},
              {"clear", "QUITAR B\xC3\x9ASQUEDA"}, {"no_results", "SIN RESULTADOS"}, {"range", "%a - %b"}};
    case 6:
      return {{"title", "CERCA PER"}, {"song", "Brano"}, {"artist", "Artista"}, {"album", "Album"},
              {"charter", "Charter"}, {"genre", "Genere"}, {"search", "CERCA"}, {"clear", "ANNULLA RICERCA"},
              {"no_results", "NESSUN RISULTATO"}, {"range", "%a - %b"}};
    default:
      return {{"title", "SEARCH BY"}, {"song", "Song"}, {"artist", "Artist"}, {"album", "Album"},
              {"charter", "Charter"}, {"genre", "Genre"}, {"search", "SEARCH"}, {"clear", "CLEAR SEARCH"},
              {"no_results", "NO RESULTS"}, {"range", "%a - %b"}};
  }
}

int LoadScripts(rex::filesystem::IFileSystem* fs, uint8_t* base, rex::kernel::ISystemHeap* memory,
                std::vector<uint32_t>& loaded, bool with_imports = true) {
  std::vector<qb::Script> scripts;
  std::string error;
  const bool kit_above_clips = MoveDrumKitAboveClips(base);
  imported_scripts::SetSongMocap(ghwor::GetSettings().imported_song_mocap.Get());
  imported_scripts::SetMenuSceneOff(ghwor::GetSettings().menu_scene_off.Get());
  imported_scripts::SetBrokenSongs(ghwor::broken_songs::On());
  for (std::string_view name : imported_scripts::PatchedScripts(with_imports)) {
    std::vector<uint8_t> body;
    qb::Script s;
    if (!GameScriptBody(base, qb::Key(name), body, error) || !imported_scripts::Patch(name, body, s, &error)) {
      REXLOG_WARN("[imported characters] the game's {} left as it is: {}", name, error);
      continue;
    }
    scripts.push_back(std::move(s));
  }
  const size_t changed = scripts.size();
  if (!imported_scripts::CompileOwn(scripts, &error, with_imports)) {
    REXLOG_WARN("[imported characters] our scripts not compiled: {}", error);
  }
  REXLOG_INFO("[imported characters] {} of the game's scripts changed, {} of ours compiled", changed,
              scripts.size() - changed);
  const std::string data = with_imports ? ReadGameFile(fs, kScriptsFile, 16u << 20) : std::string();
  if (!data.empty()) {
    int replaced = 0, added = 0;
    if (ReadScriptsFile(data, scripts, replaced, added)) {
      REXLOG_INFO("[imported characters] {}: {} scripts replaced, {} added", kScriptsFile, replaced, added);
    } else {
      REXLOG_WARN("[imported characters] {} damaged: not read", kScriptsFile);
    }
  }
  // imported_song_manifests' node, header, list and strings.
  const std::vector<std::string> manifests = ImportedSongManifests();
  // The imported songs' own (songs.txt); a [song] block's guest songs and singers with a guitar are in
  // imported_band_songs, each while its game's band or guests are on (SetSongBands).
  std::vector<uint32_t> singer_guitar = ImportedSongsWithNote("vocalist_guitar");
  std::sort(singer_guitar.begin(), singer_guitar.end());
  singer_guitar.erase(std::unique(singer_guitar.begin(), singer_guitar.end()), singer_guitar.end());
  std::vector<uint32_t> singer_bass = ImportedSongsWithNote("vocalist_bass");
  std::sort(singer_bass.begin(), singer_bass.end());
  singer_bass.erase(std::unique(singer_bass.begin(), singer_bass.end()), singer_bass.end());
  std::vector<uint32_t> default_band = ImportedSongsWithNote("default_band");
  std::sort(default_band.begin(), default_band.end());
  default_band.erase(std::unique(default_band.begin(), default_band.end()), default_band.end());
  const std::vector<uint32_t> drummer_capture = ghwor::GetSettings().imported_song_drummer_mocap.Get()
                                                    ? ImportedSongsWithNote("drummer_capture")
                                                    : std::vector<uint32_t>();
  const std::vector<uint32_t> kit_notes = kit_above_clips ? ImportedSongsWithNote("kit_notes") : std::vector<uint32_t>();
  // The songs whose scriptevents change GH Metallica's round stage (imported_round_node_flag, local_docs/115).
  const bool round_flags = !ImportedSongsWithNote("round_flags").empty();
  uint32_t need = 20 + 12 + 4 * uint32_t(manifests.size());
  need += 20 + 8 + 16 * uint32_t(kit_notes.size()) + 3 * 20 + 256;  // imported_kit_note_songs, _now, _cymbal_4_*
  need += 20;  // imported_round_now
  const std::vector<uint32_t> song_events = ImportedSongEvents();
  if (const uint32_t valid = GlobalArray(base, "g_valid_script_events")) {
    // AddValidScriptEvent: up to three names and the songs' own events, a new list for each
    const uint32_t names = 3 + uint32_t(song_events.size());
    need += names * 4 * (L32(base, valid + 4) + names);
  }
  need += 20 + 8 + 16 * uint32_t(singer_guitar.size()) + 20 + 20;  // imported_vocalist_guitar_*, imported_drummer_mocap
  need += 20 + 8 + 16 * uint32_t(default_band.size());              // imported_default_band_songs
  // The imported songs the launcher switched off (is_song_downloaded, src/imported_scripts.cpp).
  std::vector<uint32_t> songs_off;
  {
    const std::string off = ghwor::GetSettings().imported_songs_off.Get();
    for (size_t a = 0; a <= off.size();) {
      size_t b = off.find('|', a);
      if (b == std::string::npos) b = off.size();
      if (b > a) songs_off.push_back(QbKey(off.substr(a, b - a)));
      a = b + 1;
    }
  }
  need += 20 + 8 + 16 * uint32_t(songs_off.size());  // imported_songs_off
  need += 20 + 8 + 16 * uint32_t(drummer_capture.size()) + 20;    // imported_drummer_capture_songs, imported_kit_saved
  need += 20 + (20 + 12 + 4 * 10) + (20 + 12 + 4 * 4);          // imported_capture_song, _slots, _members
  const std::vector<uint32_t> four_lanes = clonehero_songs::FourLaneSongs();
  need += 20 + 8 + 16 * uint32_t(four_lanes.size()) + 20;  // clonehero_four_lane_songs, imported_song_four_lanes
  std::vector<std::pair<uint32_t, std::vector<uint32_t>>> loop_lists;
  const std::vector<LoopNode> loop_sets = ImportedLoopSets(loop_lists);
  {
    std::set<std::vector<uint32_t>> leaves;
    for (const LoopNode& n : loop_sets) {
      need += 20 + 16;  // a global (a set, with its struct's header), a component
      if (n.children.empty() && leaves.insert(n.anims).second) need += 12 + 4 * uint32_t(n.anims.size());
    }
    for (const auto& [key, anims] : loop_lists) need += 16 + 12 + 4 * uint32_t(anims.size());
  }
  for (const std::string& m : manifests) need += (uint32_t(m.size()) + 1 + 3) & ~3u;
  for (const qb::Script& s : scripts) need += 12 + ((uint32_t(s.body.size()) + 3) & ~3u) + 20;
  need += 6 * 20 + 16;  // ghwor_jump_source, _page, _from, _to, _depth, _stack
  need += 3 * 20 + 8 + 16 * uint32_t(std::size(imported_scripts::kMenusOverScene));  // ghwor_menu_scene_is_off, _on, _covered
  need += 8 * 20;  // ghwor_menu_hide, _action, _paused, _lyrics_x, _y, _scale, ghwor_lyrics_highway_id, ghwor_music_started
  need += 20 + 16;  // ghwor_venue_bag, an empty struct
  need += 4 * 20 + 8 + 12 * 16 + 2048;  // the search's globals and texts (SongSearchTexts)
  need += custom_settings::GlobalsBytes();  // Custom Settings (src/custom_settings.cpp)
  need += wor_venues::GlobalsBytes();       // the game's venues switched off (src/venues.cpp)
  need += ghwor::player_slots::GlobalsBytes();  // the main menu's players (src/player_slots.cpp)
  need += ghwor::settings_menu::GlobalsBytes();  // the item of Options (src/settings_menu.cpp)
  need += uint32_t(ghwor::broken_songs::GlobalsBytes());  // the songs that do not load (src/broken_songs.cpp)
  const uint32_t block = memory->SystemHeapAlloc(need);
  if (!block) return 0;
  Arena arena(base, block, need);
  // The song list's jump menu, its level (src/song_lists.cpp; our ghwor_song_lists_menu): -1 the sources.
  if (!SetGlobal(base, arena, QbKey("ghwor_jump_source"), kTypeInteger, uint32_t(-1)) ||
      !SetGlobal(base, arena, QbKey("ghwor_jump_page"), kTypeInteger, uint32_t(-1)) ||
      !SetGlobal(base, arena, QbKey("ghwor_jump_from"), kTypeInteger, uint32_t(-1)) ||
      !SetGlobal(base, arena, QbKey("ghwor_jump_to"), kTypeInteger, uint32_t(-1)) ||
      !SetGlobal(base, arena, QbKey("ghwor_jump_depth"), kTypeInteger, 0) ||
      !SetGlobal(base, arena, QbKey("ghwor_jump_stack"), kTypeArray, MakeArray(base, arena, kTypeStruct, {}, 0x00010000))) {
    REXLOG_WARN("[song lists] the jump menu's globals not made");
  }
  // The in-game menu (src/ingame_menu.cpp): its panel open over the pause, an action asked of our
  // ghwor_menu_pause_watch, the pause showing, the lyrics' size to apply and the lyrics highway's id.
  if (!SetGlobal(base, arena, QbKey("ghwor_menu_hide"), kTypeInteger, 0) ||
      !SetGlobal(base, arena, QbKey("ghwor_menu_action"), kTypeInteger, 0) ||
      !SetGlobal(base, arena, QbKey("ghwor_menu_paused"), kTypeInteger, 0) ||
      !SetGlobal(base, arena, QbKey("ghwor_menu_lyrics_x"), kTypeFloat, 0) ||
      !SetGlobal(base, arena, QbKey("ghwor_menu_lyrics_y"), kTypeFloat, 0) ||
      !SetGlobal(base, arena, QbKey("ghwor_menu_lyrics_scale"), kTypeFloat, 0x3F800000) ||
      !SetGlobal(base, arena, QbKey("ghwor_lyrics_highway_id"), kTypeName, QbKey("none"))) {
    REXLOG_WARN("[ingame menu] ghwor_menu_hide not made: the pause stays shown under the panel");
  }
  // The 3D scene behind the menus that cover it (our ghwor_menu_scene_settle): whether it is off now, and those menus.
  {
    StructBuilder covered(base, arena);
    for (std::string_view menu : imported_scripts::kMenusOverScene) covered.Add(QbKey(menu), kTypeInteger, 1);
    if (arena.failed() || !SetGlobal(base, arena, QbKey("ghwor_menu_scene_is_off"), kTypeInteger, 0) ||
        !SetGlobal(base, arena, QbKey("ghwor_menu_scene_on"), kTypeInteger, ghwor::GetSettings().menu_scene_off.Get()) ||
        !SetGlobal(base, arena, QbKey("ghwor_menu_scene_covered"), kTypeStruct, covered.address())) {
      REXLOG_WARN("[menu scene] its globals not made: the 3D scene stays drawn behind the menus");
    }
  }
  // The song's music started (start_gem_scroller makes it 0, begin_song_after_intro 1 at SongAudioPlay): the lyrics'
  // display is made hidden before it (src/imported_scripts.cpp, PatchLyricsSize). 1 until a song starts.
  if (!SetGlobal(base, arena, QbKey("ghwor_music_started"), kTypeInteger, 1)) {
    REXLOG_WARN("[lyrics] ghwor_music_started not made: the lyrics show from the song's intro");
  }
  // The random venue's round (our ghwor_venue_draw_*, local_docs/191): the venues drawn since every one last had its
  // turn, {<LevelZones key> = 1}.
  if (!SetGlobal(base, arena, QbKey("ghwor_venue_bag"), kTypeStruct, StructBuilder(base, arena).address())) {
    REXLOG_WARN("[venues] ghwor_venue_bag not made: the random venue draws as the game does");
  }
  // The song list's search (src/song_search.cpp; our ghwor_song_search_*): its state and its texts in the game's
  // language.
  {
    StructBuilder texts(base, arena);
    for (const auto& [key, text] : SongSearchTexts()) {
      texts.Add(QbKey(key), kTypeWideString, GuestWideString(base, arena, text));
    }
    if (arena.failed() || !SetGlobal(base, arena, QbKey("ghwor_song_search_texts"), kTypeStruct, texts.address()) ||
        !SetGlobal(base, arena, QbKey("ghwor_song_search_text"), kTypeWideString, GuestWideString(base, arena, "")) ||
        !SetGlobal(base, arena, QbKey("ghwor_song_search_field"), kTypeName, QbKey("title")) ||
        !SetGlobal(base, arena, QbKey("ghwor_song_search_on"), kTypeInteger, 0) ||
        !SetGlobal(base, arena, QbKey("ghwor_song_search_count"), kTypeInteger, 0)) {
      REXLOG_WARN("[song search] the search's globals not made");
    }
  }
  // "Custom Settings" in the song's options (src/custom_settings.cpp; our ghwor_cs_*).
  custom_settings::SetGlobals(base, arena);
  // The game's own venues switched off in the launcher (src/venues.cpp; our is_venue_unlocked).
  wor_venues::SetGlobals(base, arena);
  // The players who joined on the main menu (src/player_slots.cpp; our ghwor_slots_*).
  ghwor::player_slots::SetGlobals(base, arena);
  // The launcher's settings in the game's Options (src/settings_menu.cpp; our ghwor_open_settings).
  ghwor::settings_menu::SetGlobals(base, arena);
  // The songs that do not load (src/broken_songs.cpp; our ghwor_song_note).
  ghwor::broken_songs::SetGlobals(base, arena);
  {
    std::vector<uint32_t> strings;
    for (const std::string& m : manifests) strings.push_back(GuestString(base, arena, m));
    const uint32_t array = MakeArray(base, arena, kTypeString, strings, 0x00010000);
    if (!array || !SetGlobal(base, arena, QbKey("imported_song_manifests"), kTypeArray, array)) {
      REXLOG_WARN("[imported characters] imported_song_manifests not made: imported songs resolved in any order");
    } else if (!manifests.empty()) {
      REXLOG_INFO("[imported songs] {} folders resolved before the other downloadable content ({}...)",
                  manifests.size(), manifests.front());
    }
    StructBuilder songs(base, arena);
    // 1 a guitar, 2 a bass (imported_vocalist_guitar_prepare).
    for (uint32_t song : singer_guitar) {
      songs.Add(song, kTypeInteger, std::binary_search(singer_bass.begin(), singer_bass.end(), song) ? 2 : 1);
    }
    if (!SetGlobal(base, arena, QbKey("imported_vocalist_guitar_songs"), kTypeStruct, songs.address()) ||
        !SetGlobal(base, arena, QbKey("imported_vocalist_guitar_now"), kTypeInteger, 0) ||
        !SetGlobal(base, arena, QbKey("imported_singer_solo"), kTypeInteger, 0) ||
        !SetGlobal(base, arena, QbKey("imported_drummer_mocap"), kTypeInteger,
                   ghwor::GetSettings().imported_song_mocap.Get() && ghwor::GetSettings().imported_song_drummer_mocap.Get() ? 1 : 0)) {
      REXLOG_WARN("[imported songs] imported_vocalist_guitar_songs not made");
    } else if (!singer_guitar.empty()) {
      REXLOG_INFO("[imported songs] {} songs whose singer plays a guitar (GH5's vocals_and_guitar), {} of them a bass",
                  singer_guitar.size(), singer_bass.size());
    }
    StructBuilder off_songs(base, arena);
    for (uint32_t song : songs_off) off_songs.Add(song, kTypeInteger, 1);
    if (!SetGlobal(base, arena, QbKey("imported_songs_off"), kTypeStruct, off_songs.address())) {
      REXLOG_WARN("[imported songs] imported_songs_off not made");
    } else if (!songs_off.empty()) {
      REXLOG_INFO("[imported songs] {} imported songs switched off in the launcher", songs_off.size());
    }
    // The songs whose clips play whatever band WoR's props give them (PatchMomentsBand, local_docs/118).
    StructBuilder band_songs(base, arena);
    for (uint32_t song : default_band) band_songs.Add(song, kTypeInteger, 1);
    if (!SetGlobal(base, arena, QbKey("imported_default_band_songs"), kTypeStruct, band_songs.address())) {
      REXLOG_WARN("[imported songs] imported_default_band_songs not made: a song with a band of its own plays no clip");
    } else if (!default_band.empty()) {
      REXLOG_INFO("[imported songs] {} songs whose clips play with any band (WoR gives them a band of their own)",
                  default_band.size());
    }
    // The songs whose drummer plays a capture, for a look with a kit of its own (imported_kit_apply, local_docs/114).
    StructBuilder drum_songs(base, arena), kit_saved(base, arena);
    for (uint32_t song : drummer_capture) drum_songs.Add(song, kTypeInteger, 1);
    if (!SetGlobal(base, arena, QbKey("imported_drummer_capture_songs"), kTypeStruct, drum_songs.address()) ||
        !SetGlobal(base, arena, QbKey("imported_kit_saved"), kTypeStruct, kit_saved.address())) {
      REXLOG_WARN("[imported songs] imported_drummer_capture_songs not made");
    } else if (!drummer_capture.empty()) {
      REXLOG_INFO("[imported songs] {} songs whose drummer plays a capture", drummer_capture.size());
    }
    // The songs with GH Metallica's kit notes: during a drummer's clip the kit follows them (imported_kit_note,
    // local_docs/114), Lars's kit's fourth cymbal through a fifth blend.
    const bool fourth_cymbal = kit_above_clips && !kit_notes.empty() && AddFourthCymbalBlend(base, arena);
    if (!kit_notes.empty() && !AddValidScriptEvent(base, arena, "imported_kit_note")) {
      REXLOG_WARN("[imported songs] imported_kit_note not made a valid scriptevent: the songs' kit notes not played");
    }
    StructBuilder kit_songs(base, arena);
    for (uint32_t song : kit_notes) kit_songs.Add(song, kTypeInteger, 1);
    if (!SetGlobal(base, arena, QbKey("imported_kit_note_songs"), kTypeStruct, kit_songs.address()) ||
        !SetGlobal(base, arena, QbKey("imported_kit_notes_now"), kTypeInteger, 0) ||
        !SetGlobal(base, arena, QbKey("imported_kit_cymbal_4_now"), kTypeInteger, 0) ||
        !SetGlobal(base, arena, QbKey("imported_kit_cymbal_4_blend"), kTypeInteger, fourth_cymbal ? 1 : 0)) {
      REXLOG_WARN("[imported songs] imported_kit_note_songs not made: the kit follows WoR's drummer in every clip");
    } else if (!kit_notes.empty()) {
      REXLOG_INFO("[imported songs] {} songs with GH Metallica's kit notes: the kit follows them in a drummer's clip "
                  "({})",
                  kit_notes.size(), fourth_cymbal ? "Lars's fourth cymbal a blend of its own" : "no fourth cymbal");
    }
    // GH Metallica's round stage (our Progression_SetProgressionNodeFlags sets imported_round_now at every song) and
    // a round song's own changes of it (local_docs/115).
    if (!SetGlobal(base, arena, QbKey("imported_round_now"), kTypeInteger, 0)) {
      REXLOG_WARN("[imported songs] imported_round_now not made");
    }
    if (round_flags && !AddValidScriptEvent(base, arena, "imported_round_node_flag")) {
      REXLOG_WARN("[imported songs] imported_round_node_flag not made a valid scriptevent: the round stage's set pieces "
                  "stay as the song starts");
    }
    // The imported songs' motion capture cameras (local_docs/107 section 5): our Band_PlayClip marks the members
    // (guitarist, bassist, vocalist, drummer) a capture clip of the song fills; imported_camera_request leaves their
    // mocap cameras as the song asks them in an imported venue (the moments it never replaces: local_docs/130).
    const uint32_t capture_members = MakeArray(base, arena, kTypeInteger, std::vector<uint32_t>(4, 0), 0x00010000);
    if (!capture_members ||
        !SetGlobal(base, arena, QbKey("imported_capture_song"), kTypeName, QbKey("none")) ||
        !SetGlobal(base, arena, QbKey("imported_capture_members"), kTypeArray, capture_members)) {
      REXLOG_WARN("[imported songs] imported_capture_* not made: the capture's cameras replaced in imported venues");
    }
    // The player's own songs whose drums have four lanes (PatchInitPlayers; src/drums.cpp).
    StructBuilder lane_songs(base, arena);
    for (uint32_t song : four_lanes) lane_songs.Add(song, kTypeInteger, 1);
    if (!SetGlobal(base, arena, QbKey("clonehero_four_lane_songs"), kTypeStruct, lane_songs.address()) ||
        !SetGlobal(base, arena, QbKey("imported_song_four_lanes"), kTypeInteger, 0)) {
      REXLOG_WARN("[clone hero] clonehero_four_lane_songs not made: four-lane songs on the kit's lanes");
    } else if (!four_lanes.empty()) {
      REXLOG_INFO("[clone hero] {} songs whose drums have four lanes", four_lanes.size());
    }
    int sets = 0;
    std::map<std::vector<uint32_t>, uint32_t> leaves;
    for (size_t c : loop_sets[0].children) {
      const uint32_t set = MakeLoopNode(base, arena, loop_sets, c, leaves);
      if (set && !arena.failed() && SetGlobal(base, arena, loop_sets[c].key, kTypeStruct, set)) {
        ++sets;
      } else {
        REXLOG_WARN("[imported songs] the band loop set {:08X} not made: its songs' band without a loop", loop_sets[c].key);
      }
    }
    int lists = 0;
    if (const uint32_t all = loop_lists.empty() ? 0 : GlobalStruct(base, "g_gh5_anim_sets")) {
      for (const auto& [key, anims] : loop_lists) {
        const uint32_t list = MakeArray(base, arena, kTypeName, anims, 0x00010000);
        if (list && !arena.failed() && AppendComponent(base, arena, all, key, kTypeArray, list)) ++lists;
      }
    }
    if (size_t(lists) < loop_lists.size()) {
      REXLOG_WARN("[imported songs] {} of the {} lists of the imported songs' band loops not made: their band without a "
                  "loop",
                  loop_lists.size() - size_t(lists), loop_lists.size());
    }
    if (sets) {
      REXLOG_INFO("[imported songs] {} band loop sets of the imported songs made globals, {} lists of their animations "
                  "(loops.txt)",
                  sets, lists);
    }
  }
  // A community song's event (kSongScripts, local_docs/159): with or without anything imported.
  if (!AddValidScriptEvent(base, arena, "BandManager_ShowInstrument")) {
    REXLOG_WARN("[imported songs] BandManager_ShowInstrument not made a valid scriptevent: an instrument a community "
                "song hides with it stays hidden");
  }
  int events_made = 0;
  for (const uint32_t key : song_events) events_made += AddValidScriptEventKey(base, arena, key) ? 1 : 0;
  if (!song_events.empty()) {
    REXLOG_INFO("[imported songs] {} of the imported songs' own scripts made valid scriptevents", events_made);
  }
  int put = 0;
  for (const qb::Script& s : scripts) {
    const uint32_t size = uint32_t(s.body.size());
    const uint32_t blob = arena.Alloc(12 + size);
    if (!blob) break;
    S32(base, blob, s.checksum);
    S32(base, blob + 4, size);
    S32(base, blob + 8, size);
    std::memcpy(base + blob + 12, s.body.data(), size);
    if (SetGlobal(base, arena, s.key, kTypeScript, blob)) {
      ++put;
      loaded.push_back(s.key);
    } else {
      REXLOG_WARN("[imported characters] script {:08X} ({}) left out: a global of another type has its name", s.key,
                  s.name);
    }
  }
  return put;
}

// Online play's scripts alone (nothing imported here; a friend's imported rocker or venue is still handled).
void LoadOnlineScripts(rex::filesystem::IFileSystem* fs, uint8_t* base) {
  rex::kernel::ISystemHeap* memory = SystemHeap();
  if (!memory) return;
  std::vector<uint32_t> loaded;
  const int put = LoadScripts(fs, base, memory, loaded, false);
  REXLOG_INFO("[imported characters] online play's scripts loaded alone ({})", put);
}

bool GameArchiveThere(rex::filesystem::IFileSystem* fs, const std::string& name) {
  return fs && fs->Stat("game:\\data\\pak\\archive\\" + name + ".pak.xen");
}

// One of our archives (pak\archive\<name>.pak) registered with the archive manager `manager`; `check` as LoadArchive's
// (its verify_filenames_match_descs), `registered` how many of ours are already.
bool RegisterOurArchive(uint8_t* base, PPCContext& ctx, rex::kernel::ISystemHeap* memory, uint32_t manager,
                        const std::string& name, uint32_t check, int registered) {
  const std::string archive = "pak\\archive\\" + name + ".pak";
  const uint32_t room = g_archive_room.load(std::memory_order_relaxed);
  // The manager's archives: a vector of 44-byte records at +12 (begin, end, capacity end) whose append never grows
  // it: past its capacity it writes over what follows (a crash in the next file lookup, 2026-11-30, with three of
  // ours and cas_pieces after them in the game's 4). Ours go only into the records GHWoRImportedArchiveRoomHook
  // added, so the game's own archives keep theirs.
  const uint32_t begin = L32(base, manager + 12), end = L32(base, manager + 16), cap = L32(base, manager + 20);
  if (uint32_t(registered) >= room || !begin || end < begin || cap < end || cap - end < 44) {
    REXLOG_WARN("[imported characters] {} not registered: no room in the archive manager ({} of {} archives, {} "
                "added for ours)",
                archive, begin && end >= begin ? (end - begin) / 44 : 0,
                begin && cap >= begin ? (cap - begin) / 44 : 0,
                room);
    return false;
  }
  const uint32_t path = memory->SystemHeapAlloc(uint32_t(archive.size() + 1));
  if (!path) {
    REXLOG_WARN("[imported characters] no guest memory for the path: {} not registered", archive);
    return false;
  }
  std::memcpy(base + path, archive.c_str(), archive.size() + 1);
  uint32_t ok = 0;
  {
    GuestCall call(ctx);
    ok = call(RegisterArchive, base, manager, path, check);
  }
  if (!ok) {
    REXLOG_WARN("[imported characters] {} refused by the archive manager (an empty or damaged archive)", archive);
    return false;
  }
  return true;
}

}  // namespace

// [[midasm_hook]] 0x825084CC (hooks/imported_characters.toml; sub_82508470 = LoadArchive, at bl 0x82507B48): r3 the
// archive manager, r4 the path, r5 the check. Our archives are registered first, once, for cas_pieces' call.
void GHWoRImportedArchiveHook(PPCRegister& r1, PPCRegister& r3, PPCRegister& r4, PPCRegister& r5) {
  uint8_t* base = GuestBase();
  if (!base || !GuestStringIs(base, r4.u32, kCasPieces) || g_done.exchange(true, std::memory_order_relaxed)) {
    return;
  }
  rex::filesystem::IFileSystem* fs = FileSystem();
  // The Clone Hero songs' sources and props (src/clonehero_songs.cpp): the song list is made after this.
  if (clonehero_songs::Register(base, SystemHeap()) < 0) {
    REXLOG_WARN("[clone hero] the songs not added to the song list");
  }
  // The names and icons the downloadable content gives the disc's sources (src/song_sources.cpp).
  song_sources::Apply(base, SystemHeap());
  // The notes' colours (src/gem_colors.cpp): the game makes its materials from the scripts' sets after this.
  ghwor::gem_colors::Apply(base);
  ghwor::player_gem_colors::Prepare(base);
  std::vector<std::string> present;
  if (ghwor::GetSettings().imported_characters.Get()) {
    for (const char* name : kOurArchives) {
      if (GameArchiveThere(fs, name)) present.push_back(name);
    }
  }
  PPCContext* ctx = LiveContext(r1);
  rex::kernel::ISystemHeap* memory = SystemHeap();
  int registered = 0;
  for (const char* name : kLoopArchives) {
    if (!GameArchiveThere(fs, name)) continue;
    if (!ctx || !memory) {
      REXLOG_WARN("[imported songs] no guest context at LoadArchive: {} not registered", name);
      continue;
    }
    // 0: its index's names are keys, not checked against files' (as the game's own anim_loops).
    if (!RegisterOurArchive(base, *ctx, memory, r3.u32, name, 0, registered)) continue;
    ++registered;
    REXLOG_INFO("[imported songs] {} registered: the body loops of its songs", name);
  }
  // The imported venues (src/imported_venues.cpp) use our scripts too: with venues and no character, the characters'
  // part below runs with nothing and our scripts are loaded for the venues' menu.
  const bool venues = imported_venues::Present(fs);
  if (present.empty() && !venues) {
    REXLOG_INFO("[imported characters] no pak\\archive\\cas_imported_<game>.pak and no imported venue: nothing "
                "imported");
    LoadOnlineScripts(fs, base);
    return;
  }
  if (!ctx || !memory) {
    REXLOG_WARN("[imported characters] no guest context at LoadArchive: our archives not registered");
    return;
  }
  std::vector<Character> characters;
  int packs = 0;
  for (const std::string& name : present) {
    if (!RegisterOurArchive(base, *ctx, memory, r3.u32, name, r5.u32, registered)) continue;
    ++registered;
    ++packs;
    const size_t before = characters.size();
    ReadDefinitions(fs, name, characters);
    const auto defined = [&](const char* section) {
      return std::count_if(characters.begin() + before, characters.end(),
                           [&](const Character& c) { return c.section == section; });
    };
    REXLOG_INFO("[imported characters] pak\\archive\\{}.pak registered before cas_pieces, {} characters defined, {} "
                "instrument parts, {} instrument presets",
                name, defined("character"), defined("instrument"), defined("instrument_preset"));
  }
  if (!packs && !venues) {
    LoadOnlineScripts(fs, base);
    return;
  }
  // The instruments and their presets (any pack's), apart from the characters.
  std::vector<Character> instrument_parts, instrument_presets, instrument_parents, instrument_globals, songs,
      song_props;
  for (const Character& c : characters) {
    if (c.section == "instrument") instrument_parts.push_back(c);
    if (c.section == "instrument_preset") instrument_presets.push_back(c);
    if (c.section == "instrument_parent") instrument_parents.push_back(c);
    if (c.section == "global") instrument_globals.push_back(c);
    if (c.section == "song") songs.push_back(c);
    if (c.section == "song_prop") song_props.push_back(c);
  }
  // The presets the player switched off in the launcher (imported_instruments_off): not added (their parts stay,
  // unseen: no preset names them).
  {
    const std::string off = ghwor::GetSettings().imported_instruments_off.Get();
    std::vector<std::string> ids;
    for (size_t a = 0; a <= off.size();) {
      size_t b = off.find('|', a);
      if (b == std::string::npos) b = off.size();
      if (b > a) ids.push_back(off.substr(a, b - a));
      a = b + 1;
    }
    const size_t before = instrument_presets.size();
    std::erase_if(instrument_presets, [&](const Character& c) {
      return std::find(ids.begin(), ids.end(), c.Get("id")) != ids.end();
    });
    if (before != instrument_presets.size()) {
      REXLOG_INFO("[imported characters] {} instrument presets switched off in the launcher (imported_instruments_off)",
                  before - instrument_presets.size());
    }
  }
  std::erase_if(characters, [](const Character& c) { return c.section != "character"; });
  const std::vector<Character> definitions = characters;   // before the switched-off ones leave
  const std::map<std::string, InstrumentPreset> presets =
      AddInstruments(base, memory, instrument_parts, instrument_presets, instrument_parents, instrument_globals);
  // The characters the player switched off in the launcher (imported_characters_off): not added at all.
  {
    const std::string off = ghwor::GetSettings().imported_characters_off.Get();
    std::vector<std::string> ids;
    for (size_t a = 0; a <= off.size();) {
      size_t b = off.find('|', a);
      if (b == std::string::npos) b = off.size();
      if (b > a) ids.push_back(off.substr(a, b - a));
      a = b + 1;
    }
    const size_t before = characters.size();
    // a look only its songs play (look_of=) goes with the look it is of
    std::erase_if(characters, [&](const Character& c) {
      return std::find(ids.begin(), ids.end(), c.Get("id")) != ids.end() ||
             (!c.Get("look_of").empty() && std::find(ids.begin(), ids.end(), c.Get("look_of")) != ids.end());
    });
    if (characters.size() != before) {
      REXLOG_INFO("[imported characters] {} switched off in the launcher (imported_characters_off)",
                  before - characters.size());
    }
  }
  // At most kMaxLooks looks on at once (local_docs/112: the room the engine's tables were measured and sized for); the
  // ones past it, in the packs' order, are left out. The launcher's Mods > Characters counts them against it.
  if (characters.size() > imported_scripts::kMaxLooks) {
    REXLOG_WARN("[imported characters] {} looks switched on, {} at most: the last {} left out (from '{}'); switch "
                "some off in the launcher's Mods > Characters",
                characters.size(), imported_scripts::kMaxLooks, characters.size() - imported_scripts::kMaxLooks,
                characters[imported_scripts::kMaxLooks].Get("id"));
    characters.resize(imported_scripts::kMaxLooks);
  }
  // The songs' guitarists with a guitar of the song's, and the looks with a kit of their own (hidden profiles, before
  // the characters are added).
  const auto variants = SongVariants(characters, definitions, songs, presets);
  const auto kits = KitVariants(base, characters);
  std::vector<ScriptAlias> aliases;
  std::vector<uint32_t> profiles;
  std::vector<MenuEntry> menu;
  if (characters.empty()) {
    REXLOG_INFO("[imported characters] no definitions: the archives' pieces only");
  } else {
    imported_edits::Load();   // the instruments chosen in the Rocker Creator, given as each character is made
    const int added = AddCharacters(base, memory, characters, presets, aliases, profiles, menu);
    REXLOG_INFO("[imported characters] {} CAS_Full_Body entries added for {} characters and {} kit variants "
                "(imported_profiles_1..{}), {} songs' variants",
                added, characters.size() - variants.size() - kits.variants, kits.variants, kProfileArrays,
                variants.size());
  }
  if (!SetScriptData(base, memory, aliases, profiles) || !SetRockerMenu(base, memory, menu) ||
      !imported_edits::SetScriptData(base, memory) ||
      !SetSongBands(base, memory, songs, characters, definitions, menu, variants, !kits.choices.empty()) ||
      !SetSongProps(base, memory, song_props) ||
      !SetKitVariants(base, memory, kits, menu) ||
      imported_venues::Register(fs, base, memory) < 0) {
    REXLOG_WARN("[imported characters] the data for our scripts not made: our scripts not loaded");
    return;
  }
  std::vector<uint32_t> loaded;
  const int scripts = LoadScripts(fs, base, memory, loaded);
  REXLOG_INFO("[imported characters] {} scripts of ours loaded, {} skeleton aliases, {} drum stick offsets", scripts,
              aliases.size(),
              std::count_if(aliases.begin(), aliases.end(), [](const ScriptAlias& a) { return a.has_sticks; }));
  // Our profiles are registered by our register_initial_character_profiles only: without it nothing of theirs goes
  // into the save's checksum, so nothing is taken out of it either.
  if (std::find(loaded.begin(), loaded.end(), kRegisterProfilesScript) != loaded.end()) {
    g_checksum_offset.store(g_pending_checksum_offset, std::memory_order_release);
  } else if (!profiles.empty()) {
    REXLOG_WARN("[imported characters] register_initial_character_profiles not changed: our {} characters not listed",
                profiles.size());
  }
}

// [[midasm_hook]] 0x82509044 (hooks/imported_characters.toml; sub_82508FC0, the script function that makes the archive
// manager, at bl 0x825087C8): r4 = the archives it makes room for (its first parameter, 4 by default; the reserve,
// sub_825087C8, sizes only the archives' vector by it, 44 bytes each, and the vector never grows afterwards). The
// game had 1 registered when cas_pieces came; ours get records of their own on top of the game's 4.
// r5 = the files of every archive it makes room for (max_files, 10000 from InitArchiveFileSys' script call; 36 bytes
// each, allocated once; zone paks are not in it): WoR's archives hold 9,153, so ours get the files their indexes list
// (731 for 152 looks, 2026-12-01; ~4.8 a look) and kSpareFiles more, at least kMinOurFiles (local_docs/112).
constexpr uint32_t kMinOurFiles = 2048;
constexpr uint32_t kSpareFiles = 512;
// When no index can be read: room for kMaxLooks looks at ~5 files each.
constexpr uint32_t kUnreadOurFiles = 6144;

// The files the indexes of `names` list (pak\archive\<name>.pak.xen: 32-byte entries keyed by the file's kind, up to
// one of kind ".last"), added to `files`, and how many of them could be read, to `archives`.
void CountOurFiles(rex::filesystem::IFileSystem* fs, std::span<const char* const> names, uint32_t& files,
                   int& archives) {
  if (!fs) return;
  const uint32_t last = QbKey(".last");
  for (const char* name : names) {
    const std::string index =
        ReadGameFile(fs, ("game:\\data\\pak\\archive\\" + std::string(name) + ".pak.xen").c_str(), 64u << 20);
    if (index.empty()) continue;
    ++archives;
    for (size_t at = 0; at + 32 <= index.size(); at += 32) {
      const uint32_t kind = L32(reinterpret_cast<const uint8_t*>(index.data()), uint32_t(at));
      if (kind == 0 || kind == last) break;
      ++files;
    }
  }
}

void GHWoRImportedArchiveRoomHook(PPCRegister& r4, PPCRegister& r5) {
  rex::filesystem::IFileSystem* fs = FileSystem();
  const bool characters = ghwor::GetSettings().imported_characters.Get();
  const uint32_t loops = uint32_t(std::count_if(std::begin(kLoopArchives), std::end(kLoopArchives),
                                                [&](const char* name) { return GameArchiveThere(fs, name); }));
  if (!characters && !loops) {
    return;
  }
  const uint32_t our_archives = (characters ? uint32_t(std::size(kOurArchives)) : 0) + loops;
  uint32_t listed = 0;
  int archives = 0;
  if (characters) CountOurFiles(fs, kOurArchives, listed, archives);
  if (loops) CountOurFiles(fs, kLoopArchives, listed, archives);
  const bool read = archives > 0;
  const uint32_t ours = read ? std::max(kMinOurFiles, listed + kSpareFiles) : kUnreadOurFiles;
  REXLOG_INFO("[imported characters] the archive manager made for {} archives (the game's {} and {} of ours) and {} "
              "files (the game's {} and {} for ours: {})",
              r4.u32 + our_archives, r4.u32, our_archives, r5.u32 + ours, r5.u32, ours,
              read ? std::format("{} listed by our {} archives' indexes", listed, archives)
                   : std::string("no index of ours read"));
  r4.u64 = r4.u32 + our_archives;
  r5.u64 = r5.u32 + ours;
  g_archive_room.store(our_archives, std::memory_order_relaxed);
}

// [[midasm_hook]] 0x821CED80 (hooks/imported_characters.toml; sub_821CED40 = CharacterProfileGetList, at bl
// 0x82395820): the function lists the registered profiles in a vector of 192 on its stack (the room at r1 + 96, its
// begin / end / end of room at r1 + 864 / 868 / 872) whose append never checks the room. The game registers 129, so
// past 63 imported characters a list of every profile wrote over the stack (the Rocker Creator crashed with 94 at a
// write of the stack's top, 2026-12-01; Panchovix's "192 ids per call", reply_importer_2026-11-30.md). The vector
// is pointed at a guest buffer of the thread's own with room for every profile ours and the game's can be; the
// function and its sort (sub_821CE388) use it only through those three words, and its result is a new array.
// The game's own profiles (129, and its created and temporary ones: max_profiles 151 without ours) and all our arrays'
// places, with room to spare.
constexpr uint32_t kProfileListRoom = 256 + uint32_t(kProfileArrays * kProfilesPerArray);
void GHWoRImportedProfileListHook(PPCRegister& r1) {
  if (!ghwor::GetSettings().imported_characters.Get()) {
    return;
  }
  thread_local uint32_t buffer = 0;
  uint8_t* base = GuestBase();
  if (!buffer) {
    rex::kernel::ISystemHeap* memory = SystemHeap();
    buffer = base && memory ? memory->SystemHeapAlloc(kProfileListRoom * 4) : 0;
    if (!buffer) {
      REXLOG_WARN("[imported characters] no guest memory for the profile list: the game's 192 kept");
      return;
    }
  }
  S32(base, r1.u32 + 864, buffer);
  S32(base, r1.u32 + 868, buffer);
  S32(base, r1.u32 + 872, buffer + kProfileListRoom * 4);
}

// [[midasm_hook]] 0x824E0DB8 and 0x824E0EC0 (hooks/imported_characters.toml; sub_824E0DB8, the CAS lookup: a part
// array's key and a desc_id to the array's entry, through BuildCasLookupTables' tables or by walking the array): an
// appearance that names a part the game does not have. A created rocker given an imported guitar and saved, then
// started with that pack off (2026-12-01, Gustavo's test): the lookup returned 0 and the model builder read through
// it (sub_824F84B8 at 0x824F8624, a read of guest 4; the 30-nov run 604 crashed the same way). The game itself never
// asks for a part it lacks: "none" is an entry of every array that can be empty. So a miss is answered with a part
// that stands in, the saved appearance left as it is (the imported part is back when its pack is): an instrument's
// part from the game's first factory preset of that instrument (the whole instrument comes from it), else the array's
// "none", else its first entry. Logged once a part.
namespace {
thread_local uint32_t t_lookup_part = 0, t_lookup_desc = 0;
std::mutex g_stand_in_mutex;
std::map<std::pair<uint32_t, uint32_t>, uint32_t> g_stand_ins;

// The entry of the global array `part` whose desc_id is `desc`, or 0.
uint32_t PartEntry(const uint8_t* base, uint32_t part, uint32_t desc) {
  const uint32_t node = GlobalNode(base, part);
  if (!node || base[node + 2] != kTypeArray) return 0;
  for (uint32_t e : ArrayStructs(base, L32(base, node + 12))) {
    const uint32_t c = Component(base, e, QbKey("desc_id"));
    if (c && L32(base, c + 8) == desc) return e;
  }
  return 0;
}

uint32_t StandIn(uint8_t* base, uint32_t part, uint32_t desc) {
  const uint32_t none = QbKey("none");
  if (!desc || desc == none) return 0;
  std::lock_guard lock(g_stand_in_mutex);
  auto [it, fresh] = g_stand_ins.try_emplace({part, desc}, 0);
  if (!fresh) return it->second;
  uint32_t entry = 0, stand = 0;
  const char* why = "";
  // An instrument's part: the first factory preset's of that instrument.
  for (const auto& [parts, presets] : {std::pair{std::span<const char* const>(kGuitarParts), "cag_factory_presets"},
                                       std::pair{std::span<const char* const>(kBassParts), "cab_factory_presets"}}) {
    if (std::none_of(parts.begin(), parts.end(), [&](const char* p) { return QbKey(p) == part; })) continue;
    const uint32_t list = GlobalArray(base, presets);
    const std::vector<uint32_t> all = list ? ArrayStructs(base, list) : std::vector<uint32_t>();
    const uint32_t c = all.empty() ? 0 : Component(base, all[0], part);
    const uint32_t d = c && base[c + 2] == kTypeStruct ? Component(base, L32(base, c + 8), QbKey("desc_id")) : 0;
    if (d && (entry = PartEntry(base, part, L32(base, d + 8)))) {
      stand = L32(base, d + 8);
      why = presets;
    }
  }
  if (!entry && (entry = PartEntry(base, part, none))) {
    stand = none;
    why = "none";
  }
  if (!entry) {
    const uint32_t node = GlobalNode(base, part);
    const std::vector<uint32_t> all =
        node && base[node + 2] == kTypeArray ? ArrayStructs(base, L32(base, node + 12)) : std::vector<uint32_t>();
    const uint32_t d = all.empty() ? 0 : Component(base, all[0], QbKey("desc_id"));
    if (d) {
      entry = all[0];
      stand = L32(base, d + 8);
      why = "the array's first";
    }
  }
  it->second = entry;
  if (entry) {
    REXLOG_WARN("[imported characters] an appearance names the part {:08X} of the array {:08X}, which the game does "
                "not have (an imported part whose pack is off?): {:08X} ({}) stands in",
                desc, part, stand, why);
  }
  return entry;
}
}  // namespace

void GHWoRCasLookupHook(PPCRegister& r3, PPCRegister& r4) {
  t_lookup_part = r3.u32;
  t_lookup_desc = r4.u32;
}

void GHWoRCasLookupMissHook(PPCRegister& r3) {
  if (!ghwor::GetSettings().imported_characters.Get()) {
    return;
  }
  uint8_t* base = GuestBase();
  if (base) {
    r3.u64 = StandIn(base, t_lookup_part, t_lookup_desc);
  }
}

// [[midasm_hook]] 0x821CDD18 (hooks/imported_characters.toml; CharacterProfileInitGlobalTags, sub_821CDC18, at mr
// r3,r26): r30 = globaltag_checksum with every registered profile's name and type added (the debug category's left
// out), just before the script gets it back. Our profiles' part is taken out, so a save is the same with or without
// the imported characters.
void GHWoRImportedChecksumHook(PPCRegister& r30) {
  const uint32_t offset = g_checksum_offset.load(std::memory_order_acquire);
  if (offset != 0) {
    r30.u64 = uint32_t(r30.u32 - offset);
  }
}

// [[midasm_hook]] 0x8243C1EC (hooks/imported_characters.toml; sub_8243C138, at stw r10,0(r31)): an anim tree whose
// animation was not found falls back to its skeleton's name + "_default" (r10, and r4 for the lookup that follows),
// and sub_8243C280 dereferences the result without a check. Our skeleton ids have none in perm_anims (a crash at lr
// 8243C2E0 in the lobby's song start, 2026-11-30): they take their like body's, which the game has.
void GHWoRImportedDefaultAnimHook(PPCRegister& r4, PPCRegister& r10) {
  const size_t count = g_default_anim_count.load(std::memory_order_acquire);
  for (size_t i = 0; i < count; ++i) {
    if (g_default_anims[i].first == r10.u32) {
      r10.u64 = g_default_anims[i].second;
      r4.u64 = g_default_anims[i].second;
      return;
    }
  }
}

// [[midasm_hook]] 0x82165CF8 (hooks/imported_songs.toml; sub_82165C98, a band member's loop picker, after bl
// sub_8239E1E8): r3 the anim set's struct, 0 when the game has no global of the set's name (r29 the member's anim
// state, +24 the set's key). The picker read it without a check: a set an imported song's .perf names that nobody
// made crashed the song's start (ghwor_1140). Taken as the picker's own "no loop" (li r3,0, its return), as when the
// set lacks the stance.
// [[midasm_hook]] 0x82163240 (hooks/imported_songs.toml; sub_82162F08, Band_PlayClip_New_CFunc, after its bl
// sub_823B7738 = snprintf(r1 + 240, 20, "_0%d", slot + 1)): a clip camera's slot (r31) names the lock target its anim
// plays on, moment_cam_lock_target + that suffix (sub_823B4D48 appends it to the key). Slot 9 made "_010", a target
// nobody creates (create_all_camera_lock_targets makes _01 to _10), so Moment10's camera stayed still at its node:
// WoR's own clips use slots 0-8 only, GH Metallica's secondary_cameras slot 9 (Seek & Destroy's spin; local_docs/130).
void GHWoRMomentSlotNameHook(PPCRegister& r1, PPCRegister& r31) {
  if (r31.u32 < 9 || r31.u32 > 98) return;
  uint8_t* base = GuestBase();
  if (!base) return;
  const std::string suffix = "_" + std::to_string(r31.u32 + 1);
  std::memcpy(base + r1.u32 + 240, suffix.c_str(), suffix.size() + 1);
}

bool GHWoRLoopSetMissingHook(PPCRegister& r3, PPCRegister& r29) {
  if (r3.u32 != 0) return false;
  static std::atomic<uint32_t> missing{0};
  const uint32_t n = missing.fetch_add(1) + 1;
  if (n <= 4 || n % 10000 == 0) {
    const uint8_t* base = GuestBase();
    REXLOG_WARN("[imported songs] a band member's loop set {:08X} is no global: no loop played ({} so far)",
                base ? L32(base, r29.u32 + 24) : 0u, n);
  }
  return true;
}

// The same set read by sub_82165BA8 (a member's loop test, before the picker): its lookup's null went to
// sub_82396290, which reads +4 (Misery Business, World Tour's guest loop set DBAB5642: the picker logged it, then this
// crashed the song's start, ghwor_1784). Its own "no" (li r3,0).
bool GHWoRLoopSetMissingTestHook(PPCRegister& r3, PPCRegister& r31) {
  if (r3.u32 != 0) return false;
  static std::atomic<uint32_t> missing{0};
  const uint32_t n = missing.fetch_add(1) + 1;
  if (n <= 4 || n % 10000 == 0) {
    const uint8_t* base = GuestBase();
    REXLOG_WARN("[imported songs] a band member's loop set {:08X} is no global: its loop test answers no ({} so far)",
                base ? L32(base, r31.u32 + 24) : 0u, n);
  }
  return true;
}
