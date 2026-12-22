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

#include "gem_colors.h"

#include "gem_color_file.h"  // the launcher's (recomp_launcher/include), with gem_color_profile.h

#include "guest_qb.h"
#include "script_globals.h"
#include "settings.h"
#include <rex/logging/log_category.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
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

const Choice& Chosen() {
  static const Choice choice = [] {
    Choice c;
    c.value = ghwor::GetSettings().gem_colors.Get();
    if (c.value.empty()) return c;
    c.preset = FindPreset(c.value);
    if (c.preset) return c;
    // A file right in the folder: nothing that leads out of it.
    if (c.value.find_first_of("/\\:<>") != std::string::npos) {
      REXLOG_WARN("[gem colors] ghwor_gem_colors \"{}\" is not a profile's file name: the game's colours", c.value);
      return c;
    }
    const std::filesystem::path file = ghwor::SettingValue<std::filesystem::path>("app.user_root", {}) / kFolder /
                                       std::filesystem::u8path(c.value);
    c.profile = Read(file);
    if (!c.profile) REXLOG_WARN("[gem colors] {} not read: the game's colours", c.value);
    return c;
  }();
  return choice;
}

std::optional<Colors> g_applied;  // written once at the boot, before any highway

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

void PointHoldFlame(uint8_t* base) {
  using guest_qb::ArrayStructs, guest_qb::Component, guest_qb::L32, guest_qb::QbKey;
  constexpr uint8_t kTypeGlobal = 26;
  const uint32_t material = QbKey("sys_whammy_hold01_sys_whammy_hold01"), property = QbKey("m_psPass0MaterialColor");
  const auto array = [base](uint32_t s, const char* name) {
    const uint32_t c = Component(base, s, QbKey(name));
    return c && base[c + 2] == guest_qb::kTypeArray ? ArrayStructs(base, L32(base, c + 8)) : std::vector<uint32_t>();
  };
  const auto named = [base](uint32_t s, uint32_t name) {
    const uint32_t c = Component(base, s, QbKey("name"));
    return c && L32(base, c + 8) == name;
  };
  for (const uint32_t entry : ArrayStructs(base, guest_qb::GlobalArray(base, "ingame_materials"))) {
    for (const uint32_t m : array(entry, "list")) {
      if (!named(m, material)) continue;
      for (const uint32_t p : array(m, "materialprops")) {
        const uint32_t c = named(p, property) ? Component(base, p, QbKey("vectorproperty")) : 0;
        if (c && base[c + 2] == kTypeGlobal) {
          guest_qb::S32(base, c + 8, QbKey(kHoldColor));
          return;
        }
      }
    }
  }
  REXLOG_WARN("[gem colors] a sustain's flame not found: it keeps the game's colours");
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

void Particles(const char* params, const Fade& c, const Fade& game) {
  Put(std::string(params) + ".start_color", c.from, game.from, 255.0);
  Put(std::string(params) + ".end_color", c.to, game.to, 255.0);
}

void Write(const Colors& c, const Colors& game) {
  for (size_t i = 0; i < kLanes; ++i) {
    const std::string lane = kLaneGlobals[i];
    Element("standard_gems", "col_" + lane, c.gem[i], game.gem[i]);
    Element("standard_gems", "col_base_" + lane, c.rim[i], game.rim[i]);
    Element("standard_gems", "col_now_" + lane + "_dark", c.button[i], game.button[i]);
    Element("standard_gems", "col_now_" + lane + "_brite", c.lit[i], game.lit[i]);
  }
  Element("standard_gems", "col_SP", c.star_power, game.star_power);
  Element("standard_stars", "col_star", c.star_sustain, game.star_sustain);
  Element("standard_stars", "col_base_star", c.star_rim, game.star_rim);
  Element("standard_stars", "col_kick_star", c.star_rim, game.star_rim);
  const auto material = [](const std::string& name, const char* property, const Color& to, const Color& from) {
    Put("ingame_materials[*].list[name=" + name + "].materialprops[name=" + property + "].vectorproperty", to, from);
  };
  constexpr const char* kColor = "m_psPass0MaterialColor";
  material("sys_note_hit01_sys_note_hit01", kColor, c.flash, game.flash);
  Element("standard_fx", kHoldColor, c.hold, {1, 0.25f, 0.05f});
  material("Mat_Whammy_OpenNote", kColor, c.open_sustain, game.open_sustain);
  material("Mat_Whammy_OpenNote", "m_glowcolor", c.open_glow, game.open_glow);
  material("Mat_Whammy_OpenNote_SP", "m_glowcolor", c.open_glow_star_power, game.open_glow_star_power);
  Element("standard_fx", "col_hit_blue", c.flash_star_power, game.flash_star_power);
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
    // A star phrase's bolts and burst: white pictures the script tints cyan, and one with its colour.
    for (const char* bolt : {"01", "02", "03", "04"}) {
      material(std::string("Mat_Lightning_Arc_Anim") + bolt, kColor, Times(c.light, 1.3f), {1, 1, 1});
    }
    material("Mat_SP_Xplosion1", kColor, Times(c.light, 1.5f), {0, 1, 2});
  }
}

}  // namespace

void Apply(uint8_t* base) {
  const Choice& choice = Chosen();
  if (choice.value.empty()) return;
  std::optional<Profile> profile = choice.profile;
  if (choice.preset) {
    profile = Preset(*choice.preset, [base](std::string_view set, std::string_view element) {
      return ReadSet(base, set, element);
    });
    if (!profile) REXLOG_WARN("[gem colors] the set {} not found in the game's scripts", choice.value);
  }
  if (!profile) return;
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

void TintHighway() {
  const std::optional<Profile>& profile = Chosen().profile;  // none of the disc's sets changes Star Power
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
