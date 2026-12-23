// ghwor - each player's own colours of the notes, the strike line's buttons and the sustains (ghwor.player_slots;
// docs/technical/gem-colors.md, "Each player's own").
//
// The scripts give each of the four players the names of its materials (button_models and button_up_models), the same
// ones for everybody. A player here gets copies of them: made by the game's own create_materials_from_list, as its
// create_multipass_materials makes the originals, the first time the player has a highway with a guitar's or a
// drummer's lanes, and kept; then the player's names are changed to the copies'. The textures are the originals'.
//
// - Our ghwor_gem_copies (src/imported_scripts.cpp), the first line of setup_highway, reads two globals that are
//   answered here: $ghwor_gem_ask, whether to make the copies (2: and first their heap), and $ghwor_gem_done, which
//   changes the names. What to copy and the copies' names are in three arrays, written before the answer.
// - The game looks a second material up by adding "_overlay" to a lane's name of one (sub_821A07A8, sub_8219C7E8: the
//   drums' kick is drawn in two layers). A copy without its own is a crash in the first song with a kick drum.
// - Their memory is a heap of their own, in the guest's virtual memory (src/game_memory.cpp): the heaps the game makes
//   its materials in have little left (heap_engine 64 KB). CreateMaterial (sub_82510E00) picks them by number, and
//   picks ours while copies are being made; what the engine would put in its small pools goes there too.
// - A material's colours are vectors in its own memory, found as SetMaterialProperty does (sub_824C7EE8). Their places
//   are kept, so a new choice, from the players' panel or in a song's pause, is written straight into them: nothing is
//   made again and no frame does any work for it.
// - The flames and Star Power's bolts are one material for everybody, the launcher's choice's (NoteFX names them in C).
//   They are taken note of as the game makes them, and written in the same way when that choice changes: a player alone
//   chooses for the launcher (src/player_choices.cpp).

#include "player_gem_colors.h"

#include "gem_colors.h"
#include "guest_qb.h"
#include "player_choices.h"
#include "settings.h"
#include <rex/kernel/heap.h>
#include <rex/kernel/title_runtime.h>
#include <rex/logging/log_category.h>
#include <rex/ppc/context.h>
#include <rex/ppc/hook.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstring>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ghwor::player_gem_colors {
namespace {

using namespace guest_qb;

constexpr uint32_t kPlayers = 4;
constexpr uint8_t kTypeGlobal = 26;  // a reference to a global ($col_green)

// The lanes a player's copies are for: the guitars' or the drums'. Their names end in one of these and the player's
// number, so that a player who changes instrument has both.
enum Family : size_t { kGuitar, kDrums, kFamilies };
constexpr std::array<std::string_view, kFamilies> kSuffix = {"_ghwor_g", "_ghwor_d"};
constexpr std::string_view kOverlay = "_overlay";

// The script's arrays: a material's definition, the copy's name, and the name of the copy whose pass it is (its own for
// a first pass).
enum List : size_t { kFrom, kCopy, kFirst, kLists };
constexpr std::array<const char*, kLists> kListGlobals = {"ghwor_gem_from", "ghwor_gem_copy", "ghwor_gem_first"};

// The names of a lane that are a drummer's, in guitar_gems.qb's button_models and guitar_highway.qb's button_up_models
// (a 4 or 5 piece kit's strike line); the others are a guitar's and a bass's.
constexpr std::string_view kDrumNames[] = {
    "gem_band_moment_material_drum", "gem_band_moment_material_drum_accent",
    "gem_deadnote_band_moment_material_drum", "gem_deadnote_band_moment_material_drum_accent",
    "gem_deadnote_material_drum", "gem_deadnote_material_drum_accent", "gem_material_drum",
    "gem_material_drum_accent", "ghost_gem_band_moment_material_drum",
    "ghost_gem_deadnote_band_moment_material_drum", "ghost_gem_deadnote_material_drum", "ghost_gem_material_drum",
    "ghost_star_deadnote_material_drum", "ghost_star_material_drum", "ghost_star_power_material_drum",
    "ghost_star_power_star_material_drum", "material_4d_down", "material_4d_head", "material_4d_head_lit",
    "material_4d_lip", "material_4d_mid", "material_4d_neck", "material_4d_open_lit", "material_5d_down",
    "material_5d_head", "material_5d_head_lit", "material_5d_lip", "material_5d_mid", "material_5d_neck",
    "material_5d_open_lit", "star_deadnote_material_drum", "star_deadnote_material_drum_accent",
    "star_material_drum", "star_material_drum_accent", "star_power_material_band_moment_drum",
    "star_power_material_band_moment_drum_accent", "star_power_material_band_moment_drum_ghost",
    "star_power_material_drum", "star_power_material_drum_accent", "star_power_star_material_drum",
    "star_power_star_material_drum_accent", "star_power_whammy_material_drum", "whammy_material_drum",
};

// A material to copy: the lane's name of it, whether it is that one's overlay, and its passes' definitions (itself
// alone without a multipass entry).
struct Material {
  uint32_t name;
  bool overlay;
  std::vector<uint32_t> passes;
};
// A colour a definition reads: its property's name and where from (gem_colors::NoteColors' key).
struct Property {
  uint32_t name;
  uint32_t color;
};
struct Name {
  uint32_t component;  // the lane's component that holds it
  uint32_t original;
};
struct Place {
  uint32_t address;
  uint32_t color;
};

struct Player {
  std::array<std::vector<Name>, kFamilies> names;
  std::array<bool, kFamilies> made{};
  std::array<bool, kFamilies> failed{};
  std::vector<Place> places;
  uint32_t user = player_choices::kUsers;
  std::optional<std::string> written;  // the choice its copies have
};

// All of it on the game's main thread, where its scripts run.
std::atomic<bool> g_ready{false};  // read by the menus' thread too
std::array<std::vector<Material>, kFamilies> g_materials;
std::array<uint32_t, kLists> g_lists{};  // the script's arrays' words
std::map<uint32_t, std::vector<Property>> g_properties;
std::array<Player, kPlayers> g_players;
uint32_t g_generation = 0;
bool g_dirty = false;

// The copies being made (kMemoryManager's heap for them; the material and its name, as CreateMaterial registers it).
constexpr uint32_t kMemoryManager = 0x8297F0DC;  // sub_82391D00: its heaps' pointers, their names' keys at +808
constexpr uint32_t kNamedHeaps = 101, kHeapKeys = 808;
constexpr const char* kHeapName = "heap_ghwor_colors";
constexpr uint32_t kNoHeap = ~0u;
uint32_t g_heap = kNoHeap;  // its number
thread_local bool t_making = false;
thread_local uint32_t t_small_pools = 0;  // the thread's allocator state while its small pools are off
std::map<uint32_t, uint32_t> g_made;

// The materials there is one of for everybody, by name: where each is once made, 0 before (at the boot, not always on
// the main thread).
std::mutex g_shared_mutex;
std::map<uint32_t, uint32_t> g_shared;

bool IsDrum(uint32_t key) {
  static const std::set<uint32_t> keys = [] {
    std::set<uint32_t> k;
    for (const std::string_view name : kDrumNames) k.insert(QbKey(name));
    return k;
  }();
  return keys.contains(key);
}

std::vector<uint32_t> StructsOf(const uint8_t* base, uint32_t s, const char* name) {
  const uint32_t c = Component(base, s, QbKey(name));
  return c && base[c + 2] == kTypeArray ? ArrayStructs(base, L32(base, c + 8)) : std::vector<uint32_t>();
}

uint32_t NameOf(const uint8_t* base, uint32_t s) {
  const uint32_t c = Component(base, s, QbKey("name"));
  return c ? L32(base, c + 8) : 0;
}

uint32_t CopyName(uint32_t name, size_t family, uint32_t player) {
  return QbKeyAppend(QbKeyAppend(name, kSuffix[family]), std::to_string(player));
}

// Each material that is made for a player's copies: each(its definition, its name, its first pass's name).
template <typename Each>
void EachCopy(size_t family, uint32_t player, Each&& each) {
  for (const Material& m : g_materials[family]) {
    uint32_t first = CopyName(m.name, family, player);
    if (m.overlay) first = QbKeyAppend(first, kOverlay);
    for (size_t i = 0; i < m.passes.size(); ++i) {
      each(m.passes[i], i == 0 ? first : QbKeyAppend(first, "_pass" + std::to_string(i + 1)), first);
    }
  }
}

// The lanes' names of materials: named(the component, the lane's name for it).
template <typename Named>
void EachName(const uint8_t* base, const char* global, uint32_t player, Named&& named) {
  const std::vector<uint32_t> players = ArrayStructs(base, GlobalArray(base, global));
  if (player > players.size()) return;
  for (uint32_t lane = L32(base, players[player - 1] + 4); lane; lane = L32(base, lane + 12)) {
    if (base[lane + 2] != kTypeStruct) continue;
    for (uint32_t c = L32(base, L32(base, lane + 8) + 4); c; c = L32(base, c + 12)) {
      if (base[c + 2] == kTypeName) named(c, L32(base, c + 4));
    }
  }
}

uint32_t Global(const uint8_t* base, const char* name) {
  const uint32_t node = GlobalNode(base, QbKey(name));
  return node ? L32(base, node + 12) : 0;
}

// Our heap's number: the memory manager knows a heap by its name's key, in a table with places to spare, and
// MemInitHeap looks the key up. Ours is put in a free place first.
bool NameHeap(uint8_t* base) {
  const uint32_t manager = L32(base, kMemoryManager);
  if (!manager) return false;
  for (uint32_t i = kNamedHeaps - 1; i > 0; --i) {
    if (L32(base, manager + kHeapKeys + 4 * i) || L32(base, manager + 4 * i)) continue;
    S32(base, manager + kHeapKeys + 4 * i, QbKey(kHeapName));
    g_heap = i;
    return true;
  }
  REXLOG_WARN("[gem colors] no place for {}: the players' copies in the game's heaps", kHeapName);
  return false;
}

// $ghwor_gem_ask: whether the player whose highway is being made needs copies.
uint32_t Ask(uint8_t* base) {
  const uint32_t player = Global(base, "ghwor_gem_player");
  const size_t family = Global(base, "ghwor_gem_drums") ? kDrums : kGuitar;
  if (player < 1 || player > kPlayers) return 0;
  Player& p = g_players[player - 1];
  p.user = player_choices::UserOfPlayer(player);
  if (p.user >= player_choices::kUsers || p.made[family] || p.failed[family]) return 0;
  uint32_t count = 0;
  EachCopy(family, player, [&](uint32_t definition, uint32_t name, uint32_t first) {
    S32(base, g_lists[kFrom] + 4 * count, definition);
    S32(base, g_lists[kCopy] + 4 * count, name);
    S32(base, g_lists[kFirst] + 4 * count, first);
    ++count;
  });
  if (const uint32_t node = GlobalNode(base, QbKey("ghwor_gem_count"))) S32(base, node + 12, count);
  g_made.clear();
  t_making = true;
  return g_heap == kNoHeap && NameHeap(base) ? 2 : 1;
}

// Where a material keeps a colour (sub_8254A6B0, sub_824C7EE8): its shader's parameters by technique (+152), 88 bytes
// each, and pass, 160 bytes each; a parameter's place counts vectors in the pixel shader's (+132) or the vertex
// shader's (+124).
void AddPlaces(const uint8_t* base, uint32_t material, const Property& property, std::vector<Place>& places) {
  const uint32_t shader = L32(base, material + 116), technique = L32(base, material + 152);
  if (!shader || technique >= L32(base, shader + 24)) return;
  const uint32_t t = L32(base, shader + 28) + 88 * technique;
  const uint32_t passes = L32(base, t + 12), list = L32(base, t + 16);
  for (uint32_t i = 0; i < passes; ++i) {
    const uint32_t count = L32(base, list + 160 * i + 56), parameters = L32(base, list + 160 * i + 60);
    for (uint32_t n = 0; n < count; ++n) {
      const uint32_t parameter = parameters + 52 * n;
      if (L32(base, parameter + 12) != property.name) continue;
      const uint32_t kind = L32(base, parameter + 20), at = 16 * L32(base, parameter + 28);
      if (kind & 2) places.push_back({L32(base, material + 132) + at, property.color});
      if (kind & 1) places.push_back({L32(base, material + 124) + at, property.color});
      return;
    }
  }
}

// $ghwor_gem_done: the copies just made taken in, and the player's lanes given their names, or the game's own for a
// player without a controller here.
void Done(uint8_t* base) {
  t_making = false;
  const uint32_t player = Global(base, "ghwor_gem_player");
  const size_t family = Global(base, "ghwor_gem_drums") ? kDrums : kGuitar;
  if (player < 1 || player > kPlayers) return;
  Player& p = g_players[player - 1];
  if (!g_made.empty()) {
    size_t missing = 0;
    std::vector<Place> places;
    EachCopy(family, player, [&](uint32_t definition, uint32_t name, uint32_t) {
      const auto made = g_made.find(name);
      if (made == g_made.end()) {
        ++missing;
        return;
      }
      const auto properties = g_properties.find(definition);
      if (properties == g_properties.end()) return;
      for (const Property& property : properties->second) AddPlaces(base, made->second, property, places);
    });
    if (missing) {
      p.failed[family] = true;
      REXLOG_WARN("[gem colors] player {}: {} of the copies not made: the launcher's colours", player, missing);
    } else {
      p.made[family] = true;
      p.places.insert(p.places.end(), places.begin(), places.end());
      p.written.reset();
      const uint32_t manager = L32(base, kMemoryManager);
      const uint32_t heap = g_heap == kNoHeap ? 0 : L32(base, manager + 4 * g_heap);
      REXLOG_INFO("[gem colors] player {}: {} materials of the {} copied ({} colours) in {}", player, g_made.size(),
                  family == kDrums ? "drums" : "guitars", places.size(), heap ? kHeapName : "the game's heaps");
    }
    g_made.clear();
  }
  const bool own = p.user < player_choices::kUsers;
  for (size_t f = 0; f < kFamilies; ++f) {
    if (!p.made[f]) continue;
    for (const Name& name : p.names[f]) {
      S32(base, name.component + 8, own ? CopyName(name.original, f, player) : name.original);
    }
  }
  g_dirty = true;
}

void WriteColors(uint8_t* base, const std::vector<Place>& places, const gem_colors::NoteColors& colors) {
  for (const Place& place : places) {
    const auto color = colors.find(place.color);
    if (color == colors.end()) continue;
    for (uint32_t n = 0; n < 4; ++n) {
      uint32_t bits;
      std::memcpy(&bits, &color->second[n], 4);
      S32(base, place.address + 4 * n, bits);
    }
  }
}

// The launcher's choice is another: everybody's materials.
void WriteShared(uint8_t* base) {
  std::vector<Place> places;
  {
    std::lock_guard lock(g_shared_mutex);
    for (const auto& [name, material] : g_shared) {
      if (!material || L32(base, material) != name) continue;  // its name is its first word
      for (const Property& property : g_properties[name]) AddPlaces(base, material, property, places);
    }
  }
  WriteColors(base, places, gem_colors::ColorsOf(base, {}));
  REXLOG_INFO("[gem colors] the flames and Star Power's bolts: {} colours", places.size());
}

}  // namespace

bool Ready() { return g_ready; }

void Prepare(uint8_t* base) {
  if (g_ready || !GetSettings().player_slots.Get()) return;
  rex::kernel::TitleRuntime* runtime = REX_RUNTIME();
  rex::kernel::ISystemHeap* memory = runtime ? &runtime->GetGuestHeap() : nullptr;
  if (!memory) return;
  // The materials' definitions, and of each the colours a choice may change.
  const gem_colors::NoteColors colors = gem_colors::ColorsOf(base, gem_colors::kGameColors);
  const std::vector<uint32_t> effect_list = gem_colors::EffectKeys();
  const std::set<uint32_t> effects(effect_list.begin(), effect_list.end());
  std::vector<uint32_t> shared;
  std::set<uint32_t> defined;
  for (const uint32_t entry : ArrayStructs(base, GlobalArray(base, "ingame_materials"))) {
    for (const uint32_t m : StructsOf(base, entry, "list")) {
      const uint32_t name = NameOf(base, m);
      if (!name || !defined.insert(name).second) continue;
      for (const uint32_t p : StructsOf(base, m, "materialprops")) {
        const uint32_t property = NameOf(base, p), c = Component(base, p, QbKey("vectorproperty"));
        if (!property || !c) continue;
        // Its own first: a sustain's flame has one among them, and a reference in its definition.
        const uint32_t own = gem_colors::OwnKey(name, property);
        const uint32_t from = base[c + 2] == kTypeGlobal && !colors.contains(own) ? L32(base, c + 8) : own;
        if (!colors.contains(from)) continue;
        g_properties[name].push_back({property, from});
        if (effects.contains(from)) shared.push_back(name);
      }
    }
  }
  std::map<uint32_t, uint32_t> multipass;  // a name's entry
  for (const uint32_t s : ArrayStructs(base, GlobalArray(base, "multipass_materials"))) {
    if (const uint32_t name = NameOf(base, s)) multipass.emplace(name, s);
  }
  // A material's passes' definitions; none when it is not there, or not all of it is in ingame_materials.
  const auto passes_of = [&](uint32_t name) {
    std::vector<uint32_t> passes = {name};
    if (const auto multi = multipass.find(name); multi != multipass.end()) {
      const uint32_t c = Component(base, multi->second, QbKey("pass"));
      passes = c && base[c + 2] == kTypeArray ? ArrayWords(base, L32(base, c + 8)) : std::vector<uint32_t>();
    }
    const bool all = std::all_of(passes.begin(), passes.end(), [&](uint32_t pass) { return defined.contains(pass); });
    return all ? passes : std::vector<uint32_t>();
  };
  // The ones each player's lanes name; every player's lanes name the same.
  std::array<std::set<uint32_t>, kFamilies> taken;
  for (uint32_t player = 1; player <= kPlayers; ++player) {
    for (const char* global : {"button_models", "button_up_models"}) {
      EachName(base, global, player, [&](uint32_t component, uint32_t use) {
        const uint32_t name = L32(base, component + 8), overlay = QbKeyAppend(name, kOverlay);
        const std::vector<uint32_t> passes = passes_of(name), over = passes_of(overlay);
        const bool colored = std::any_of(passes.begin(), passes.end(),
                                         [](uint32_t pass) { return g_properties.contains(pass); });
        if (!colored || (over.empty() && multipass.contains(overlay))) return;
        const size_t family = IsDrum(use) ? kDrums : kGuitar;
        g_players[player - 1].names[family].push_back({component, name});
        if (!taken[family].insert(name).second) return;
        g_materials[family].push_back({name, false, passes});
        if (!over.empty()) g_materials[family].push_back({name, true, over});
      });
    }
  }
  if (g_materials[kGuitar].empty() || g_materials[kDrums].empty()) {
    REXLOG_WARN("[gem colors] the lanes' materials not found: every player has the launcher's colours");
    return;
  }
  // The arrays our script goes through, long enough for either family, and its globals.
  size_t longest = 0;
  for (size_t f = 0; f < kFamilies; ++f) {
    size_t count = 0;
    EachCopy(f, 1, [&count](auto&&...) { ++count; });
    longest = std::max(longest, count);
  }
  const uint32_t size = uint32_t(8 * 20 + kLists * (16 + 4 * longest));
  const uint32_t block = memory->SystemHeapAlloc(size);
  if (!block) return;
  Arena arena(base, block, size);
  bool ok = longest > 1;
  for (const char* name :
       {"ghwor_gem_player", "ghwor_gem_drums", "ghwor_gem_ask", "ghwor_gem_done", "ghwor_gem_count"}) {
    ok = SetGlobal(base, arena, QbKey(name), kTypeInteger, 0) && ok;
  }
  for (size_t i = 0; ok && i < kLists; ++i) {
    const uint32_t array = MakeArray(base, arena, kTypeName, std::vector<uint32_t>(longest, 0), 0);
    ok = array && SetGlobal(base, arena, QbKey(kListGlobals[i]), kTypeArray, array);
    g_lists[i] = array ? L32(base, array + 8) : 0;
  }
  if (!ok || arena.failed()) {
    REXLOG_WARN("[gem colors] the script's lists not made: every player has the launcher's colours");
    return;
  }
  {
    std::lock_guard lock(g_shared_mutex);
    for (const uint32_t name : shared) g_shared.emplace(name, 0);
  }
  g_ready = true;
  REXLOG_INFO("[gem colors] each player's own: {} materials of a guitar's lanes and {} of a drummer's to copy; {} of "
              "the effects, for everybody",
              g_materials[kGuitar].size(), g_materials[kDrums].size(), g_shared.size());
}

bool OnResolve(uint8_t* base, uint32_t component) {
  if (!g_ready) return false;
  static const uint32_t kAsk = QbKey("ghwor_gem_ask"), kDone = QbKey("ghwor_gem_done");
  const uint32_t global = L32(base, component + 8);
  if (global != kAsk && global != kDone) return false;
  const uint8_t type = base[component + 2];
  if (type != kTypeName && type != kTypeGlobal) return false;
  uint32_t answer = 0;
  if (global == kAsk) {
    answer = Ask(base);
  } else {
    Done(base);
  }
  base[component + 2] = kTypeInteger;
  S32(base, component + 8, answer);
  return true;
}

void OnMainFrame() {
  if (!g_ready) return;
  const uint32_t generation = player_choices::Generation();
  if (!g_dirty && generation == g_generation) return;
  g_dirty = false;
  g_generation = generation;
  uint8_t* base = GuestBase();
  if (!base) return;
  if (gem_colors::Reapply(base)) WriteShared(base);
  const std::string launcher = gem_colors::LauncherChoice();
  for (uint32_t i = 0; i < kPlayers; ++i) {
    Player& p = g_players[i];
    if (p.places.empty() || p.user >= player_choices::kUsers) continue;
    const std::string own = player_choices::NoteColors(p.user);
    std::string choice = !own.empty() ? own : !launcher.empty() ? launcher : gem_colors::kGameColors;
    if (p.written == choice) continue;
    WriteColors(base, p.places, gem_colors::ColorsOf(base, choice));
    REXLOG_INFO("[gem colors] player {}: {}{}", i + 1, choice, own.empty() ? ", the launcher's" : "");
    p.written = std::move(choice);
  }
}

}  // namespace ghwor::player_gem_colors

// [[midasm_hook]] 0x82510E68, after `li r4,9` (hooks/player_gem_colors.toml; sub_82510E00 = CreateMaterial:
// heap_engine, where the material's vectors go): our heap for a player's copy.
void GHWoRNoteMaterialHeapHook(PPCRegister& r4) {
  using namespace ghwor::player_gem_colors;
  if (!t_making || g_heap == kNoHeap) return;
  const uint8_t* base = guest_qb::GuestBase();
  if (base && guest_qb::L32(base, guest_qb::L32(base, kMemoryManager) + 4 * g_heap)) r4.u32 = g_heap;
}

// [[midasm_hook]] 0x82510E88, after `li r4,37` (heap_renderdata, where the material goes): our heap too, and the
// thread's small pools off until the material is made. r3 is the thread's allocator state, as sub_82391C88 has just
// left it: +520 how many times the pools were turned on or off, a word for each from +524 (sub_823913C8 adds one, 0 is
// off).
void GHWoRNoteMaterialRenderHeapHook(PPCRegister& r3, PPCRegister& r4) {
  using namespace ghwor::player_gem_colors;
  if (!t_making || g_heap == kNoHeap) return;
  uint8_t* base = guest_qb::GuestBase();
  if (!base || !r3.u32 || !guest_qb::L32(base, guest_qb::L32(base, kMemoryManager) + 4 * g_heap)) return;
  r4.u32 = g_heap;
  t_small_pools = r3.u32;
  const uint32_t depth = guest_qb::L32(base, r3.u32 + 520);
  guest_qb::S32(base, r3.u32 + 524 + 4 * depth, 0);
  guest_qb::S32(base, r3.u32 + 520, depth + 1);
}

// [[midasm_hook]] 0x82510F14 (`bl sub_82412EE0`, the material made and put among the materials: r4 = it, r5 = its
// name).
void GHWoRNoteMaterialMadeHook(PPCRegister& r4, PPCRegister& r5) {
  using namespace ghwor::player_gem_colors;
  if (!t_making) {
    std::lock_guard lock(g_shared_mutex);
    if (const auto found = g_shared.find(r5.u32); found != g_shared.end()) found->second = r4.u32;
    return;
  }
  uint8_t* base = guest_qb::GuestBase();
  if (!base) return;
  if (const uint32_t state = std::exchange(t_small_pools, 0)) {
    guest_qb::S32(base, state + 520, guest_qb::L32(base, state + 520) - 1);
  }
  if (r4.u32) g_made[r5.u32] = r4.u32;
}
