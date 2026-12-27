// ghwor - the strike line's and the rails' effects at the highway's scale (ghwor_highway_scale, src/mods.cpp;
// docs/technical/mods.md, local_docs/54).
//
// The highway scale shrinks or grows highway_guitar1, so everything the game places and sizes by the position table
// follows it. The effects have fixed sizes of their own:
// - Sprites the scripts make (CreateScreenElement, then SE_SetProps): the glows and flames along the rails and the rush
//   up the middle of Star Power, the band moments, revival and the Quest powers; a star phrase's bolts and explosion; a
//   drum accent's explosion. Their scale and relative moves get s here; the two placed at a fixed height of the screen
//   (the band moment's burst at 460, the bass's open sustain at 630) are moved with the strike line. So are the beams
//   up the middle, which the scripts put at 0.9 of the highway's height from the screen's top: a small highway's beam
//   stood in the air over its far end.
// - Particle systems the scripts make (Create2DParticleSystem: the open note's and kick's wave, the bolts', the glows'
//   sparks): sizes, radii, speeds and frictions times s (a system does not take its parent's scale).
// - A hit's burst (NoteFX): its flash sprite's scale, and its two offsets below the strike line. Its sparks, and the
//   sustain's, come from particle definitions src/mods.cpp scales.
// - A sustain's flash (sub_8219F3A0, scale 1 in the code).
// The width (ghwor_highway_width) sizes, evenly, what sits in the lanes too: what is on the strike line, and across the
// highway only sideways. The rails' effects take the scale alone, as the rails keep their thickness.

#include "settings.h"
#include <rex/logging/log_category.h>
#include <rex/ppc/context.h>
#include <rex/kernel/title_runtime.h>

#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>

#include "mods.h"

namespace {

constexpr uint32_t QbKey(std::string_view name) {
  uint32_t crc = 0xFFFFFFFF;
  for (char c : name) {
    crc ^= uint8_t(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
    for (int bit = 0; bit < 8; ++bit) crc = (crc & 1) ? (crc >> 1) ^ 0xEDB88320 : crc >> 1;
  }
  return crc;
}

constexpr uint32_t kId = QbKey("id");
constexpr uint32_t kScale = QbKey("scale");
constexpr uint32_t kPos = QbKey("pos");
constexpr uint32_t kParticlePos = QbKey("particle_pos");
constexpr uint32_t kNowbarScaleY = QbKey("nowbar_y_scale");
constexpr uint32_t kParent = QbKey("parent");
constexpr uint32_t kMaterial = QbKey("material");
constexpr uint32_t kStartScale = QbKey("start_scale");
constexpr uint32_t kEndScale = QbKey("end_scale");
constexpr uint32_t kVelocity = QbKey("velocity");
constexpr uint32_t kFriction = QbKey("friction");
constexpr uint32_t kEmitRadius = QbKey("emit_radius");
constexpr uint32_t kEmitStartRadius = QbKey("emit_start_radius");
static_assert(kId == 0x40C698AF && kScale == 0x13B9DA7B && kPos == 0x7F261953);
constexpr uint8_t kTypeInteger = 1;
constexpr uint8_t kTypeFloat = 2;
constexpr uint8_t kTypeVector2 = 5;
constexpr uint8_t kTypeStruct = 10;
constexpr uint8_t kTypeName = 13;
constexpr uint32_t kElementId = 44;  // a screen element's id (sub_823D4B38 reads [this + 44] as its own)

constexpr float kConsolePlayline = 655.0f;
// NoteFX puts its sparks this far above the particle_pos it is given (the constant at 0x82003640).
constexpr float kBurstRise = 20.0f;

// Where an effect's element is, which says what sizes it.
enum class Kind {
  kRail,        // along a rail: the scale
  kLane,        // on the strike line or a lane: the scale and the width
  kAcross,      // a beam up the middle: sideways the scale and the width, lengthways the scale; moved as the next
  kScreenPlace  // as kLane, at a fixed height of the console's screen: moved with the strike line
};

// The highway's scale, and the lanes' (the scale and the width).
struct Factors {
  float all;
  float lanes;
  bool console() const { return all == 1.0f && lanes == 1.0f; }
};
Factors HighwayFactors() {
  const double s = ghwor::mods::HighwayScale();
  return {float(s), float(s * ghwor::mods::HighwayWidth())};
}

void AddNames(std::unordered_map<uint32_t, Kind>& t, std::initializer_list<const char*> names, Kind kind) {
  for (int p = 1; p <= 4; ++p) {
    for (std::string name : names) {
      name.replace(name.find('#'), 1, std::to_string(p));
      t[QbKey(name)] = kind;
    }
  }
}

// The scripts' FormatText names ('...p%p', a few '...p%p_indy') of the effects' elements, each player's.
const std::unordered_map<uint32_t, Kind>& Sprites() {
  static const std::unordered_map<uint32_t, Kind> sprites = [] {
    std::unordered_map<uint32_t, Kind> t;
    AddNames(t,
             {"sidebar_left_spglowp#", "sidebar_left2_spglowp#", "sidebar_left_bmglowp#", "sidebar_left_bmglowp#_indy",
              "sidebar_left_rvglowp#", "pandora_left_rpfire01p#", "sidebar_right_spglowp#", "sidebar_right2_spglowp#",
              "sidebar_right_bmglowp#", "sidebar_right_bmglowp#_indy", "sidebar_right_rvglowp#",
              "pandora_right_rpfire01p#"},
             Kind::kRail);
    AddNames(t,
             {"sidebar_center_sprushp#", "sidebar_center_bmrushp#", "sidebar_center_bmglowp#",
              "sidebar_center_bmrushp#_indy", "sidebar_center_bmglowp#_indy", "sidebar_center_rvrushp#"},
             Kind::kAcross);
    AddNames(t, {"hit_accent#"}, Kind::kLane);
    // A star phrase's bolts ("big_boltp%p%e": the container, its children inherit) and explosions, one a fret.
    for (int fret = 0; fret < 6; ++fret) {
      const std::string e = std::to_string(fret);
      const std::string bolt = "big_boltp#" + e, hit = "big_bolt_hitp#" + e;
      AddNames(t, {bolt.c_str(), hit.c_str()}, Kind::kLane);
    }
    AddNames(t, {"center_bmp#", "open_note_sustain_fx_cont_p#"}, Kind::kScreenPlace);
    return t;
  }();
  return sprites;
}

// The elements a highway's particle systems hang from: its containers (canvas coordinates) and effect sprites (their
// particles' places relative to them).
const std::unordered_map<uint32_t, Kind>& ParticleParents() {
  static const std::unordered_map<uint32_t, Kind> parents = [] {
    std::unordered_map<uint32_t, Kind> t;
    AddNames(t, {"highway_containerp#", "nowbar_container_p#", "fretbar_containerp#", "open_note_sustain_fx_cont_p#"},
             Kind::kScreenPlace);
    AddNames(t, {"sidebar_center_sprushp#", "sidebar_center_bmrushp#"}, Kind::kAcross);
    AddNames(t,
             {"sidebar_container_leftp#", "sidebar_container_rightp#", "sidebar_left_star01p#", "sidebar_left_star02p#",
              "sidebar_left_star03p#", "sidebar_right_star01p#", "sidebar_right_star02p#", "sidebar_right_star03p#",
              "sidebar_right_star04p#", "pandora_left_rpfire01p#", "pandora_right_rpfire01p#"},
             Kind::kRail);
    return t;
  }();
  return parents;
}

uint8_t* Base() {
  rex::kernel::TitleRuntime* runtime = REX_RUNTIME();
  return runtime ? runtime->GetMembase().GetBase() : nullptr;
}

// Guest addresses from the game's own structs (its heaps, virtual and physical, and the image): not null, aligned.
bool Plausible(uint32_t address) { return address >= 0x10000 && address < 0xFFFF0000 && !(address & 3); }

uint32_t Load32(uint8_t* base, uint32_t address) {
  uint32_t v;
  std::memcpy(&v, base + address, 4);
  return __builtin_bswap32(v);
}
void Store32(uint8_t* base, uint32_t address, uint32_t value) {
  value = __builtin_bswap32(value);
  std::memcpy(base + address, &value, 4);
}
float LoadF(uint8_t* base, uint32_t address) {
  uint32_t v = Load32(base, address);
  float f;
  std::memcpy(&f, &v, 4);
  return f;
}
void StoreF(uint8_t* base, uint32_t address, float f) {
  uint32_t v;
  std::memcpy(&v, &f, 4);
  Store32(base, address, v);
}

// A value an effect's call is given, changed where it is: from what it was before we changed it, once. A call's params
// can be its script's own, kept from one call to the next (the kick's wave: its friction at one address of the image,
// its velocity in the same struct each time), so a value multiplied in place was multiplied again at every call: at a
// highway of 110 % the wave's friction and speed grew 1.1 times a kick, and the wave flew up the highway further at
// each one (issue #29, local_docs/191). Each address changed is kept with the value it had and the one written there:
// finding ours again, the new one is made from the original (the scale may have changed since); any other value is a
// new call's own.
struct Changed {
  float original;
  float written;
};
std::mutex g_changed_mutex;
std::unordered_map<uint32_t, Changed> g_changed;

template <typename F>
void StoreOnce(uint8_t* base, uint32_t address, F&& from_original) {
  const float value = LoadF(base, address);
  std::lock_guard<std::mutex> lock(g_changed_mutex);
  auto it = g_changed.find(address);
  const float original = it != g_changed.end() && it->second.written == value ? it->second.original : value;
  const float written = from_original(original);
  g_changed[address] = {original, written};
  StoreF(base, address, written);
}

void ScaleOnce(uint8_t* base, uint32_t address, float s) {
  StoreOnce(base, address, [s](float original) { return original * s; });
}

// The value an address had before we changed it (what is there when it is not ours).
float OriginalAt(uint8_t* base, uint32_t address) {
  const float value = LoadF(base, address);
  std::lock_guard<std::mutex> lock(g_changed_mutex);
  auto it = g_changed.find(address);
  return it != g_changed.end() && it->second.written == value ? it->second.original : value;
}

// A struct's component of that name (type at +2, name at +4, value at +8, next at +12; the first at the struct's +4),
// or 0.
uint32_t Find(uint8_t* base, uint32_t s, uint32_t name) {
  if (!Plausible(s)) return 0;
  uint32_t c = Load32(base, s + 4);
  for (int guard = 0; Plausible(c) && guard < 64; ++guard) {
    if (Load32(base, c + 4) == name) return c;
    c = Load32(base, c + 12);
  }
  return 0;
}

// A vector's two floats (the component's value points at a header, then x and y), or 0.
uint32_t Vector2(uint8_t* base, uint32_t component) {
  if (!component || base[component + 2] != kTypeVector2) return 0;
  const uint32_t v = Load32(base, component + 8);
  return Plausible(v) ? v + 4 : 0;
}

void Note(uint32_t id, const Factors& f) {
  static std::atomic<bool> logged{false};
  if (!logged.exchange(true)) {
    REXLOG_INFO("[mods] the highway's effects (first {:08X}) at the highway's scale {:.0f} %, the lanes' {:.0f} %", id,
                f.all * 100.0f, f.lanes * 100.0f);
  }
}

uint32_t NameOf(uint8_t* base, uint32_t params, uint32_t component_name) {
  const uint32_t c = Find(base, params, component_name);
  return c && base[c + 2] == kTypeName ? Load32(base, c + 8) : 0;
}

void ScaleVector(uint8_t* base, uint32_t params, uint32_t name, float x, float y) {
  if (uint32_t v = Vector2(base, Find(base, params, name))) {
    ScaleOnce(base, v, x);
    ScaleOnce(base, v + 4, y);
  }
}

void ScaleNumber(uint8_t* base, uint32_t params, uint32_t name, float s) {
  const uint32_t c = Find(base, params, name);
  if (!c) return;
  if (base[c + 2] == kTypeInteger) {
    // Made a float first; a later call finds the float written (ours) and scales from the original.
    base[c + 2] = kTypeFloat;
    StoreF(base, c + 8, float(int32_t(Load32(base, c + 8))));
  }
  if (base[c + 2] == kTypeFloat) {
    ScaleOnce(base, c + 8, s);
  }
}

// A place the scripts write as a height of the console's screen (the band moment's burst at 460, the open sustain's
// and the kick's wave at 630), moved with the strike line. Recognised by its value before we moved it: a script's
// local used twice (the kick's two systems) is moved once.
void MoveScreenPlace(uint8_t* base, uint32_t params, float s) {
  if (uint32_t v = Vector2(base, Find(base, params, kPos))) {
    const float y = OriginalAt(base, v + 4);
    if (std::abs(y - 460.0f) < 0.5f || std::abs(y - 630.0f) < 0.5f) {
      const float playline = float(ghwor::mods::HighwayPlayline());
      ScaleOnce(base, v, s);
      StoreOnce(base, v + 4, [&](float original) { return playline + (original - kConsolePlayline) * s; });
    }
  }
}

// A beam up the middle, placed by the scripts at a part of the highway's height from the screen's top (0.9 of it, the
// band moment's glow 1.4 too): from the strike line instead, as far as on the console's, times s. Star Power gives the
// same local twice: StoreOnce moves it once.
void MoveBeam(uint8_t* base, uint32_t params, float s) {
  if (uint32_t v = Vector2(base, Find(base, params, kPos))) {
    const float playline = float(ghwor::mods::HighwayPlayline());
    StoreOnce(base, v + 4, [&](float original) { return original + playline - kConsolePlayline * s; });
  }
}

// The props of one of the effect's elements: its scale, its relative move, its place on the screen.
void Correct(uint8_t* base, uint32_t props, Kind kind, const Factors& f, uint32_t id) {
  const float x = kind == Kind::kRail ? f.all : f.lanes;
  const float y = kind == Kind::kRail || kind == Kind::kAcross ? f.all : f.lanes;
  const float s = f.all;
  ScaleVector(base, props, kScale, x, y);
  if (kind == Kind::kAcross) MoveBeam(base, props, s);
  if (kind == Kind::kScreenPlace) {
    MoveScreenPlace(base, props, s);
  } else if (uint32_t pos = Find(base, props, kPos); pos && base[pos + 2] == kTypeStruct) {
    // {(x, y) relative}: the fade's move, a struct of its own each time.
    uint32_t inner = Load32(base, pos + 8);
    if (Plausible(inner)) {
      for (uint32_t e = Load32(base, inner + 4), guard = 0; Plausible(e) && guard < 8;
           e = Load32(base, e + 12), ++guard) {
        if (uint32_t v = Vector2(base, e)) {
          ScaleOnce(base, v, s);
          ScaleOnce(base, v + 4, s);
          break;
        }
      }
    }
  }
  Note(id, f);
}

}  // namespace

// [[midasm_hook]] 0x823C6BF0 (the entry of sub_823C6BF0, CreateScreenElement: r3 = its params).
void GHWoRHighwayEffectCreateHook(PPCRegister& r3) {
  const Factors f = HighwayFactors();
  if (f.console()) return;
  uint8_t* base = Base();
  if (!base || !Plausible(r3.u32)) return;
  const uint32_t id_component = Find(base, r3.u32, kId);
  if (!id_component || base[id_component + 2] != kTypeName) return;
  const uint32_t id = Load32(base, id_component + 8);
  auto it = Sprites().find(id);
  if (it != Sprites().end()) Correct(base, r3.u32, it->second, f, id);
}

// [[midasm_hook]] 0x823D4DA4 (sub_823D4B38, a screen element's member functions: SE_SetProps, before its SetProperties
// call; r31 = the element, r29 = the params).
void GHWoRHighwayEffectPropsHook(PPCRegister& r31, PPCRegister& r29) {
  const Factors f = HighwayFactors();
  if (f.console()) return;
  uint8_t* base = Base();
  if (!base || !Plausible(r31.u32) || !Plausible(r29.u32)) return;
  const uint32_t id = Load32(base, r31.u32 + kElementId);
  auto it = Sprites().find(id);
  if (it != Sprites().end()) Correct(base, r29.u32, it->second, f, id);
}

// [[midasm_hook]] 0x8219F524 (sub_8219F3A0, a sustain's flash on the strike line: bl sub_823D41C8 with f1, f2 = its
// scale, 1.0 in the code).
void GHWoRSustainFlashScaleHook(PPCRegister& f1, PPCRegister& f2) {
  const double s = HighwayFactors().lanes;
  f1.f64 *= s;
  f2.f64 *= s;
}

namespace ghwor::mods {

void ScaleHighwayParticles(uint8_t* base, uint32_t params) {
  const Factors f = HighwayFactors();
  if (f.console() || !base || !Plausible(params)) return;
  auto parent = ParticleParents().find(NameOf(base, params, kParent));
  if (parent == ParticleParents().end()) return;
  // The open note's and the kick's waves take their width from the position table already (x_scale in their scripts).
  const uint32_t material = NameOf(base, params, kMaterial);
  const bool wave = material == QbKey("mat_particle_kickhit_ring01") || material == QbKey("mat_particle_kickhit_4l") ||
                    material == QbKey("mat_particle_kickhit_5l");
  const float s = parent->second == Kind::kRail ? f.all : f.lanes;
  ScaleVector(base, params, kStartScale, wave ? 1.0f : s, s);
  ScaleVector(base, params, kEndScale, wave ? 1.0f : s, s);
  ScaleVector(base, params, kFriction, s, s);
  ScaleNumber(base, params, kVelocity, s);
  ScaleNumber(base, params, kEmitRadius, s);
  ScaleNumber(base, params, kEmitStartRadius, s);
  if (parent->second == Kind::kScreenPlace) {
    MoveScreenPlace(base, params, f.all);
  } else {
    // A place relative to the effect's sprite: up a beam it is a length, not a width.
    ScaleVector(base, params, kPos, s, parent->second == Kind::kAcross ? f.all : s);
  }
  Note(parent->first, f);
}

// NoteFX's params: scale (the flash sprite's, 3.0), pos (the sprite, 25 below the fret's button) and particle_pos (30
// below that; the sparks start kBurstRise above it). Both x come from the buttons, already at the scale. Both places are
// in the buttons' container, which the game shrinks when several play: the sprite with it, but not the particles, so the
// script multiplies their place by the container's scale (nowbar_y_scale) and the strike line is at that part of its height.
void ScaleHitBurst(uint8_t* base, uint32_t params) {
  const Factors f = HighwayFactors();
  if (f.console() || !base || !Plausible(params)) return;
  const float s = f.lanes;
  const float playline = float(HighwayPlayline());
  ScaleVector(base, params, kScale, s, s);
  if (uint32_t v = Vector2(base, Find(base, params, kPos))) {
    StoreOnce(base, v + 4, [&](float original) { return playline + (original - playline) * s; });
  }
  if (uint32_t v = Vector2(base, Find(base, params, kParticlePos))) {
    const uint32_t shrunk = Find(base, params, kNowbarScaleY);
    const float line = playline * (shrunk && base[shrunk + 2] == kTypeFloat ? LoadF(base, shrunk + 8) : 1.0f);
    StoreOnce(base, v + 4, [&](float original) { return kBurstRise + line + (original - kBurstRise - line) * s; });
  }
}

}  // namespace ghwor::mods
