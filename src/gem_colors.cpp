// ghwor - the notes' colours from a profile (gem_colors.h; the format and what follows from what are the launcher's
// gem_color_file.h and gem_color_profile.h, which its editor and its preview use too).
//
// guitar_material.qb keeps the colours in three sets, arrays of {element = col_<x>, color = [r g b a]}: standard_gems,
// standard_fx and standard_stars. create_in_game_materials copies them into the col_<x> globals and makes the materials
// from those, once, at the boot (guitar_startup_async_init). The sets are changed in memory before it, so that every
// material is made with the profile's colours: nothing is done while playing, on either renderer. What has its colour
// elsewhere is changed there: the flame of a hit (its material's own property in ingame_materials), the sparks
// (guitar_events.qb's particle params), Star Power's lights (guitar_starpower.qb's Default_SP_FX_Color) and its tint of
// the highway (guitar_tweaks.qb's highway_starpower). The open note's wave and a star phrase's stars have their colours
// in their scripts and are changed as they are made.
//
// Only what differs from the game's is written, and nothing at all without a profile.
//
// With the players' own choices (ghwor.player_slots) the sets' colours are kept as they were before that, and a choice
// is worked out on them at any time (ColorsOf): the same colours that the sets would get, for a player's own copies of
// the materials (src/player_gem_colors.cpp). And the launcher's choice can change while the game runs (Reapply): what
// the scripts read later is written again here, and the colours of the materials already made there.

#include "gem_colors.h"

#include "gem_color_file.h"  // the launcher's (recomp_launcher/include), with gem_color_profile.h

#include "guest_qb.h"
#include "ingame_menu.h"
#include "script_globals.h"
#include "settings.h"
#include <rex/logging/log_category.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <format>
#include <fstream>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ghwor::gem_colors {
namespace {

using namespace ::gem_colors;

struct Choice {
  std::string value;
  const PresetSet* preset = nullptr;
  std::optional<Profile> profile;  // a file's; a preset's is read from the scripts once they are loaded (Apply)
};

std::filesystem::path Folder() {
  return ghwor::SettingValue<std::filesystem::path>("app.user_root", {}) / kFolder;
}

Choice Load(std::string value) {
  Choice c;
  c.value = std::move(value);
  if (c.value.empty()) return c;
  c.preset = FindPreset(c.value);
  if (c.preset) return c;
  // A file right in the folder: nothing that leads out of it.
  if (c.value.find_first_of("/\\:<>") != std::string::npos) {
    REXLOG_WARN("[gem colors] \"{}\" is not a profile's file name", c.value);
    return c;
  }
  c.profile = Read(Folder() / std::filesystem::u8path(c.value));
  if (!c.profile) REXLOG_WARN("[gem colors] {} not read", c.value);
  return c;
}

// The launcher's, read again once it is another. Any thread.
Choice Chosen() {
  static std::mutex mutex;
  static std::optional<Choice> choice;
  std::lock_guard lock(mutex);
  std::string value = ghwor::GetSettings().gem_colors.Get();
  if (!choice || choice->value != value) choice = Load(std::move(value));
  return *choice;
}

// What the scripts have: the game's main thread, at the boot before any highway.
std::optional<Colors> g_applied;
std::string g_applied_choice;

// A colour of one of the disc's sets.
std::optional<Color> ReadSet(const uint8_t* base, std::string_view set, std::string_view element) {
  const uint32_t name = guest_qb::QbKey(element);
  for (const uint32_t s : guest_qb::ArrayStructs(base, guest_qb::GlobalArray(base, set))) {
    const uint32_t e = guest_qb::Component(base, s, guest_qb::QbKey("element"));
    if (!e || guest_qb::L32(base, e + 8) != name) continue;
    const uint32_t c = guest_qb::Component(base, s, guest_qb::QbKey("color"));
    if (!c || base[c + 2] != guest_qb::kTypeArray) return std::nullopt;
    const std::vector<uint32_t> words = guest_qb::ArrayWords(base, guest_qb::L32(base, c + 8));
    if (words.size() != 4) return std::nullopt;
    float v[4];
    std::memcpy(v, words.data(), sizeof(v));
    return Color{v[0], v[1], v[2], v[3]};
  }
  return std::nullopt;
}

// A sustain's flame is tinted col_white, as a hundred materials are: it is pointed at a colour of the sets that no
// material uses instead, which takes its tint (Write).
constexpr const char* kHoldColor = "col_lightning_red";
constexpr const char* kHoldMaterial = "sys_whammy_hold01_sys_whammy_hold01";
constexpr const char* kColor = "m_psPass0MaterialColor";

// The colour of a material's own property in ingame_materials: its component, 0 when it is not there.
uint32_t OwnColor(const uint8_t* base, std::string_view material, std::string_view property) {
  using guest_qb::ArrayStructs, guest_qb::Component, guest_qb::L32, guest_qb::QbKey;
  const auto array = [base](uint32_t s, const char* name) {
    const uint32_t c = Component(base, s, QbKey(name));
    return c && base[c + 2] == guest_qb::kTypeArray ? ArrayStructs(base, L32(base, c + 8)) : std::vector<uint32_t>();
  };
  const auto named = [base](uint32_t s, uint32_t name) {
    const uint32_t c = Component(base, s, QbKey("name"));
    return c && L32(base, c + 8) == name;
  };
  const uint32_t material_key = QbKey(material), property_key = QbKey(property);
  for (const uint32_t entry : ArrayStructs(base, guest_qb::GlobalArray(base, "ingame_materials"))) {
    for (const uint32_t m : array(entry, "list")) {
      if (!named(m, material_key)) continue;
      for (const uint32_t p : array(m, "materialprops")) {
        if (const uint32_t c = named(p, property_key) ? Component(base, p, QbKey("vectorproperty")) : 0) return c;
      }
    }
  }
  return 0;
}

void PointHoldFlame(uint8_t* base) {
  constexpr uint8_t kTypeGlobal = 26;
  const uint32_t c = OwnColor(base, kHoldMaterial, kColor);
  if (c && base[c + 2] == kTypeGlobal) {
    guest_qb::S32(base, c + 8, guest_qb::QbKey(kHoldColor));
  } else {
    REXLOG_WARN("[gem colors] a sustain's flame not found: it keeps the game's colours");
  }
}

int g_written = 0;

// A colour at `path`, four numbers times `times`, where it differs from the game's.
void Put(const std::string& path, const Color& c, const Color& game, double times = 1.0) {
  const float to[4] = {c.r, c.g, c.b, c.a}, from[4] = {game.r, game.g, game.b, game.a};
  for (int i = 0; i < 4; ++i) {
    if (to[i] == from[i]) continue;
    const double value = times == 1.0 ? to[i] : std::round(std::clamp(double(to[i]), 0.0, 1.0) * times);
    script::Set(path + "[" + std::to_string(i) + "]", value);
    ++g_written;
  }
}

void Element(const char* set, const std::string& element, const Color& c, const Color& game) {
  Put(std::string(set) + "[element=" + element + "].color", c, game);
}

void Material(const std::string& name, const char* property, const Color& c, const Color& game) {
  Put("ingame_materials[*].list[name=" + name + "].materialprops[name=" + property + "].vectorproperty", c, game);
}

void Particles(const char* params, const Fade& c, const Fade& game) {
  Put(std::string(params) + ".start_color", c.from, game.from, 255.0);
  Put(std::string(params) + ".end_color", c.to, game.to, 255.0);
}

// What the notes, their sustains and the strike line's buttons are made with: element(a set, a name of it, its colour, the
// game's), and material(a material, its property, its colour, the game's) for the open note's sustain.
template <typename ElementFn, typename MaterialFn>
void ForNotes(const Colors& c, const Colors& game, ElementFn&& element, MaterialFn&& material) {
  for (size_t i = 0; i < kLanes; ++i) {
    const std::string lane = kLaneGlobals[i];
    element("standard_gems", "col_" + lane, c.gem[i], game.gem[i]);
    element("standard_gems", "col_base_" + lane, c.rim[i], game.rim[i]);
    element("standard_gems", "col_now_" + lane + "_dark", c.button[i], game.button[i]);
    element("standard_gems", "col_now_" + lane + "_brite", c.lit[i], game.lit[i]);
  }
  element("standard_gems", std::string("col_SP"), c.star_power, game.star_power);
  element("standard_stars", std::string("col_star"), c.star_sustain, game.star_sustain);
  element("standard_stars", std::string("col_base_star"), c.star_rim, game.star_rim);
  element("standard_stars", std::string("col_kick_star"), c.star_rim, game.star_rim);
  material(std::string("Mat_Whammy_OpenNote"), kColor, c.open_sustain, game.open_sustain);
  material(std::string("Mat_Whammy_OpenNote"), "m_glowcolor", c.open_glow, game.open_glow);
  material(std::string("Mat_Whammy_OpenNote_SP"), "m_glowcolor", c.open_glow_star_power, game.open_glow_star_power);
}

// What the flames and Star Power's bolts are made with, one of each for every player, as ForNotes. A sustain's flame is
// not here (kHoldColor).
template <typename ElementFn, typename MaterialFn>
void ForEffects(const Colors& c, const Colors& game, ElementFn&& element, MaterialFn&& material) {
  material(std::string("sys_note_hit01_sys_note_hit01"), kColor, c.flash, game.flash);
  element("standard_fx", std::string("col_hit_blue"), c.flash_star_power, game.flash_star_power);
  if (!c.own_star_power) return;
  // A star phrase's bolts and burst: white pictures the script tints cyan, and one with its colour.
  for (const char* bolt : {"01", "02", "03", "04"}) {
    material(std::string("Mat_Lightning_Arc_Anim") + bolt, kColor, Times(c.light, 1.3f), Color{1, 1, 1});
  }
  material(std::string("Mat_SP_Xplosion1"), kColor, Times(c.light, 1.5f), Color{0, 1, 2});
}

void Write(const Colors& c, const Colors& game) {
  ForNotes(c, game, Element, Material);
  ForEffects(c, game, Element, Material);
  Element("standard_fx", kHoldColor, c.hold, {1, 0.25f, 0.05f});
  Particles("hit_particle_params", c.sparks, game.sparks);
  Particles("star_hit_particle_params", c.sparks_star_power, game.sparks_star_power);
  Particles("whammy_particle_params", c.sparks_sustain, game.sparks_sustain);
  if (c.own_star_power) {
    // The rails and the light: the usual set, and the red one of a multiplier above 2 (the Quest's powers), whose notes
    // are of the usual colour too.
    for (const bool powered : {false, true}) {
      for (const char* alpha : {"255", "128", "64", "32", "0"}) {
        const std::string set = powered ? "Pandora_SP_FX_Color." : "Default_SP_FX_Color.";
        const float a = float(std::atoi(alpha)) / 255.0f;
        const bool low = alpha[0] == '1' || alpha[0] == '3';
        const Color none{-1, -1, -1, a};  // of the red set, all three are written
        Put(set + "Color1_" + alpha + "a", WithAlpha(low ? c.light_low : c.light, a),
            powered ? none : WithAlpha(low ? game.light_low : game.light, a), 255.0);
        Put(set + "Color2_" + alpha + "a", WithAlpha(c.light_far, a), powered ? none : WithAlpha(game.light_far, a), 255.0);
      }
    }
  }
}

// A choice's profile, a set's read from the scripts; none for the game's colours and for what cannot be read.
std::optional<Profile> ProfileOf(const uint8_t* base, const Choice& choice) {
  if (!choice.preset) return choice.profile;
  std::optional<Profile> profile = Preset(*choice.preset, [base](std::string_view set, std::string_view element) {
    return ReadSet(base, set, element);
  });
  if (!profile) REXLOG_WARN("[gem colors] the set {} not found in the game's scripts", choice.value);
  return profile;
}

// --- The players' own ---

NoteColors g_game;  // the sets' colours as the disc has them, before Apply writes the launcher's choice
std::mutex g_sets_mutex;
std::vector<std::pair<size_t, Profile>> g_sets;  // the disc's other sets, by their place among kPresets

void Remember(const uint8_t* base) {
  using guest_qb::ArrayWords, guest_qb::Component, guest_qb::L32, guest_qb::QbKey;
  const auto keep = [base](uint32_t key, uint32_t color) {
    if (!color || base[color + 2] != guest_qb::kTypeArray) return;
    const std::vector<uint32_t> words = ArrayWords(base, L32(base, color + 8));
    if (words.size() == 4) std::memcpy(g_game[key].data(), words.data(), 16);
  };
  g_game.clear();
  for (const char* set : {"standard_gems", "standard_fx", "standard_stars"}) {
    for (const uint32_t s : guest_qb::ArrayStructs(base, guest_qb::GlobalArray(base, set))) {
      if (const uint32_t e = Component(base, s, QbKey("element"))) keep(L32(base, e + 8), Component(base, s, QbKey("color")));
    }
  }
  Colors all = Resolve({});
  all.own_star_power = true;
  const auto own = [&](const std::string& material, const char* property, auto&&...) {
    keep(OwnKey(guest_qb::QbKey(material), guest_qb::QbKey(property)), OwnColor(base, material, property));
  };
  ForNotes(all, all, [](auto&&...) {}, own);
  ForEffects(all, all, [](auto&&...) {}, own);
  g_game[OwnKey(guest_qb::QbKey(kHoldMaterial), guest_qb::QbKey(kColor))] = {1, 1, 1, 1};  // col_white
  std::lock_guard lock(g_sets_mutex);
  g_sets.clear();
  for (const PresetSet& set : kPresets) {
    Choice choice{"<" + std::string(set.id) + ">", &set, std::nullopt};
    if (std::optional<Profile> p = ProfileOf(base, choice)) g_sets.emplace_back(size_t(&set - kPresets), *std::move(p));
  }
}

// A profile's five lanes in a picture the size of a row's (18 x 28, three times as large): each its colour between its
// rim's, the lane of the green at the top. Written once into the caches' folder under a name made of its content.
std::string Picture(const Profile& profile) {
  constexpr int kWidth = 54, kHeight = 84, kRow = (kWidth * 3 + 3) & ~3;
  std::vector<uint8_t> bmp(54 + kRow * kHeight);
  const auto put = [&bmp](size_t at, uint32_t v, int bytes) {
    for (int i = 0; i < bytes; ++i) bmp[at + size_t(i)] = uint8_t(v >> (8 * i));
  };
  bmp[0] = 'B';
  bmp[1] = 'M';
  put(2, uint32_t(bmp.size()), 4);
  put(10, 54, 4);
  put(14, 40, 4);
  put(18, kWidth, 4);
  put(22, kHeight, 4);
  put(26, 1, 2);
  put(28, 24, 2);
  const auto byte = [](float v) { return uint8_t(std::lround(std::clamp(v, 0.0f, 1.0f) * 255.0f)); };
  for (int y = 0; y < kHeight; ++y) {
    const int lane = (y - 3) / 16, in = (y - 3) % 16;
    for (int x = 0; x < kWidth; ++x) {
      Color c{0.07f, 0.06f, 0.08f};
      if (y >= 3 && lane < 5 && in < 14 && x >= 4 && x < kWidth - 4) {
        const LaneChoice& l = profile.lanes[size_t(lane)];
        c = x < 9 || x >= kWidth - 9 ? l.rim : l.gem;
      }
      const size_t at = 54 + size_t(kHeight - 1 - y) * kRow + size_t(x) * 3;
      bmp[at] = byte(c.b);
      bmp[at + 1] = byte(c.g);
      bmp[at + 2] = byte(c.r);
    }
  }
  uint64_t hash = 1469598103934665603ull;
  for (const uint8_t b : bmp) hash = (hash ^ b) * 1099511628211ull;
  const std::filesystem::path file = ghwor::SettingValue<std::filesystem::path>("app.cache_root", {}) / "note_colors" /
                                     std::format("{:016x}.bmp", hash);
  std::error_code error;
  if (std::filesystem::file_size(file, error) != bmp.size() || error) {
    std::filesystem::create_directories(file.parent_path(), error);
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(bmp.data()), std::streamsize(bmp.size()));
    if (!out.flush()) return {};
  }
  const std::u8string path = file.generic_u8string();
  return std::string(reinterpret_cast<const char*>(path.data()), path.size());
}

std::string Utf8(const std::filesystem::path& path) {
  const std::u8string text = path.u8string();
  return std::string(reinterpret_cast<const char*>(text.data()), text.size());
}

std::string Lower(std::string s) {
  for (char& c : s) c = c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
  return s;
}

}  // namespace

uint32_t OwnKey(uint32_t material, uint32_t property) {
  return guest_qb::QbKeyAppend(material, std::string_view(reinterpret_cast<const char*>(&property), sizeof(property)));
}

NoteColors ColorsOf(const uint8_t* base, const std::string& choice) {
  std::optional<Profile> profile;
  if (choice != kGameColors) {
    if (!choice.empty()) profile = ProfileOf(base, Load(choice));
    if (!profile) profile = ProfileOf(base, Chosen());
  }
  NoteColors colors = g_game;
  if (!profile) return colors;
  // What the profile leaves as the game's keeps the disc's own numbers, as Put does.
  const auto put = [&colors](uint32_t key, const Color& c, const Color& game) {
    const auto found = colors.find(key);
    if (found == colors.end()) return;
    const float to[4] = {c.r, c.g, c.b, c.a}, from[4] = {game.r, game.g, game.b, game.a};
    for (size_t i = 0; i < 4; ++i) {
      if (to[i] != from[i]) found->second[i] = to[i];
    }
  };
  const Colors own = Resolve(*profile), game = Resolve({});
  const auto element = [&put](const char*, const std::string& name, const Color& c, const Color& from) {
    put(guest_qb::QbKey(name), c, from);
  };
  const auto material = [&put](const std::string& name, const char* property, const Color& c, const Color& from) {
    put(OwnKey(guest_qb::QbKey(name), guest_qb::QbKey(property)), c, from);
  };
  ForNotes(own, game, element, material);
  ForEffects(own, game, element, material);
  material(kHoldMaterial, kColor, own.hold, game.hold);
  return colors;
}

std::vector<uint32_t> EffectKeys() {
  std::vector<uint32_t> keys = {OwnKey(guest_qb::QbKey(kHoldMaterial), guest_qb::QbKey(kColor))};
  Colors all = Resolve({});
  all.own_star_power = true;
  ForEffects(
      all, all, [&keys](const char*, const std::string& name, auto&&...) { keys.push_back(guest_qb::QbKey(name)); },
      [&keys](const std::string& name, const char* property, auto&&...) {
        keys.push_back(OwnKey(guest_qb::QbKey(name), guest_qb::QbKey(property)));
      });
  return keys;
}

std::vector<Listed> List() {
  constexpr size_t kMostFiles = 100;
  std::vector<Listed> list;
  std::error_code error;
  for (std::filesystem::directory_iterator it(Folder(), error), end; !error && it != end && list.size() < kMostFiles;
       it.increment(error)) {
    if (Lower(Utf8(it->path().extension())) != ".toml") continue;
    const std::optional<Profile> profile = Read(it->path());
    if (!profile) continue;
    list.push_back({Utf8(it->path().filename()), profile->name.empty() ? Utf8(it->path().stem()) : profile->name, 0,
                    Picture(*profile)});
  }
  std::sort(list.begin(), list.end(), [](const Listed& a, const Listed& b) {
    const std::string x = Lower(a.name), y = Lower(b.name);
    return x != y ? x < y : a.choice < b.choice;
  });
  std::lock_guard lock(g_sets_mutex);
  for (const auto& [index, profile] : g_sets) {
    list.push_back({"<" + std::string(kPresets[index].id) + ">", {}, index, Picture(profile)});
  }
  return list;
}

std::string GamePicture() { return Picture({}); }

std::string LauncherPicture() {
  const Choice choice = Chosen();
  if (choice.preset) {
    std::lock_guard lock(g_sets_mutex);
    for (const auto& [index, profile] : g_sets) {
      if (&kPresets[index] == choice.preset) return Picture(profile);
    }
  }
  return Picture(choice.profile.value_or(Profile{}));
}

std::string LauncherChoice() { return Chosen().value; }

void Apply(uint8_t* base) {
  if (ghwor::GetSettings().player_slots.Get()) Remember(base);
  const Choice choice = Chosen();
  g_applied_choice = choice.value;
  if (choice.value.empty()) return;
  const std::optional<Profile> profile = ProfileOf(base, choice);
  if (!profile) {
    REXLOG_WARN("[gem colors] {}: the game's colours", choice.value);
    return;
  }
  const Colors colors = Resolve(*profile), game = Resolve({});
  g_written = 0;
  if (!script::ReplaceGroup("gem colors", [&] { Write(colors, game); })) {
    REXLOG_WARN("[gem colors] {}: the scripts not loaded yet, the game's colours", choice.value);
    return;
  }
  if (!Same(colors.hold, game.hold)) PointHoldFlame(base);
  REXLOG_INFO("[gem colors] {}{}: {} values of the game's colour sets changed", choice.value,
              profile->name.empty() ? std::string() : " (" + profile->name + ")", g_written);
  g_applied = colors;
}

bool Reapply(uint8_t* base) {
  // NoteFX (sub_821E63A8) reads the params of a hit's sparks again at its next call while this byte is set, as after a
  // song; a sustain's were read at the boot (sub_8219C1D8) into this struct, a colour's four bytes at each end.
  constexpr uint32_t kReadSparks = 0x8281AA9C, kSustainSparks = 0x828B2310, kStart = 64, kEnd = 68;
  const Choice choice = Chosen();
  if (choice.value == g_applied_choice) return false;
  const std::optional<Profile> profile = choice.value.empty() ? std::nullopt : ProfileOf(base, choice);
  const Colors colors = Resolve(profile.value_or(Profile{})), game = Resolve({});
  g_written = 0;
  if (!script::ReplaceGroup("gem colors", [&] {
        if (profile) Write(colors, game);
      })) {
    return false;
  }
  const bool tint = colors.own_star_power || (g_applied && g_applied->own_star_power);
  g_applied_choice = choice.value;
  g_applied.reset();
  if (profile) g_applied = colors;
  base[kReadSparks] = 1;
  const auto bytes = [base](uint32_t at, const Color& c) {
    const float v[4] = {c.r, c.g, c.b, c.a};
    for (uint32_t i = 0; i < 4; ++i) base[at + i] = uint8_t(std::lround(std::clamp(v[i], 0.0f, 1.0f) * 255.0f));
  };
  bytes(kSustainSparks + kStart, colors.sparks_sustain.from);
  bytes(kSustainSparks + kEnd, colors.sparks_sustain.to);
  if (tint) ingame_menu::ApplyHighway(ingame_menu::Highway::kLook);  // Star Power's of the highway (TintHighway)
  REXLOG_INFO("[gem colors] the launcher's choice is now {}: {} values changed",
              choice.value.empty() ? "the game's colours" : choice.value, g_written);
  return true;
}

void TintHighway() {
  const std::optional<Profile> profile = Chosen().profile;  // none of the disc's sets changes Star Power
  if (!profile) return;
  const Colors c = Resolve(*profile);
  if (!c.own_star_power) return;
  const float surface[3] = {c.surface.r, c.surface.g, c.surface.b};
  for (int i = 0; i < 3; ++i) {
    script::Set("highway_starpower[" + std::to_string(i) + "]", std::round(255.0 * surface[i]));
  }
}

void ColorParticles(uint8_t* base, uint32_t params) {
  const std::optional<Colors>& c = g_applied;
  if (!c || (!c->own_open && !c->own_star_power)) return;
  const auto ints = [&](const char* name) -> uint32_t {
    const uint32_t p = guest_qb::Component(base, params, guest_qb::QbKey(name));
    if (!p || base[p + 2] != guest_qb::kTypeArray) return 0;
    const uint32_t array = guest_qb::L32(base, p + 8);
    if (!array || base[array + 2] != guest_qb::kTypeInteger || guest_qb::L32(base, array + 4) != 4) return 0;
    return guest_qb::L32(base, array + 8);
  };
  const uint32_t from = ints("start_color"), to = ints("end_color");
  if (!from || !to) return;
  const auto rgb = [&](uint32_t at) {
    return (guest_qb::L32(base, at) & 0xFF) << 16 | (guest_qb::L32(base, at + 4) & 0xFF) << 8 |
           (guest_qb::L32(base, at + 8) & 0xFF);
  };
  // Which one it is, by the colours in the game's scripts.
  Fade fade;
  const uint32_t start = rgb(from), end = rgb(to);
  if (c->own_open && ((start == 0xFF80FF && (end == 0x800080 || end == 0xFF00FF)) ||
                      (start == 0xFF8000 && end == 0x000000) || (start == 0xFFC880 && end == 0xFF6400))) {
    fade = c->wave;  // an open note's or a kick's, a bass's, and a held one
  } else if (c->own_star_power && end == 0x008080 && (start == 0xC8FFFF || start == 0x80FFFF)) {
    fade = start == 0xC8FFFF ? c->wave_star_power : c->wave_held_star_power;
  } else if (c->own_star_power && start == 0x0080FF && end == 0x008080) {
    fade = {c->light, WithAlpha(Times(c->light, 0.5f), 0)};  // a star phrase's stars
  } else if (c->own_star_power && start == 0xFFFFFF && end == 0x00FFFF) {
    fade = {{1, 1, 1}, WithAlpha(c->light, 0)};  // and its flare
  } else {
    return;
  }
  const auto write = [&](uint32_t at, const Color& color) {
    const float v[4] = {color.r, color.g, color.b, color.a};
    for (uint32_t i = 0; i < 4; ++i) {
      guest_qb::S32(base, at + i * 4, uint32_t(std::lround(std::clamp(v[i], 0.0f, 1.0f) * 255.0f)));
    }
  };
  write(from, fade.from);
  write(to, fade.to);
}

}  // namespace ghwor::gem_colors
