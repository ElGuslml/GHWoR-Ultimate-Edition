// ghwor - the launcher's Mods page: the note highway's size, length, perspective and style, and the crowd. Each is a
// change of the game's own script data (src/script_globals.cpp), found and checked in the game with a probe
// (local_docs/47-mods-plan.md, 48, 49; docs/technical/mods.md). They apply when the game starts.
//
// - Highway scale (every player): the whole highway times s, toward the middle of the screen's bottom edge (the strike
//   line at y = 720 - 65 s), in the data the game builds it from: highway_guitar1's sizes (generate_pos_table makes the position table, the buttons, the rails' offsets and
//   angles and the fade from them) and the few globals in pixels beside it (the buttons' necks, the strike line's glow).
//   So the board, its depth mask, the gems, the sustains and the lines come out uniform, as with the length and the
//   perspective below. The strike line moves down as the highway shrinks: kept at 655, a small highway showed more of
//   its wide part below the line than the console does, which looked steeper and higher up. With two to four players the console's own shrinking
//   (highway_scale_chart) comes on top. The first version changed that chart's one-player row, the multiplayer path:
//   it cut the far end and narrowed the highway again (the strike line 24 % of its width at 40 %, the gems stretched;
//   local_docs/113 item 13). Scaling the highway's container would not do either: the board takes its rows' heights
//   from the position table, not from the element's scale. The strike line's effects have sizes of their own: the hit
//   and sustain sparks' particle definitions here, the sprites and the scripts' particles in src/highway_effects.cpp.
// - Highway width (every player): the lanes narrower or wider at the same height, on top of the scale. highway_top_width
//   takes it (the bottom follows), and with it everything that sits in the lanes, evenly, so nothing is squashed: the
//   gems, the buttons (and how far they rise), the sustains, the strings' thickness, the strike line's effects. The
//   rails keep their thickness and only move with the edges (their length follows the side lines' new slope); the rock
//   meter and the Star Power meter keep their size.
// - The highway's projection (highway_guitar1, guitar_tweaks.qb: every highway outside the jam room). It is drawn in 2D:
//   from its far end at y = 305 to the strike line at 655 of the game's 720 (highway_height 350), 160 wide at the top
//   and 512 at the bottom (highway_top_width x (1 + widthoffsetfactor 2.2)). generate_pos_table's GeneratePosTable
//   (sub_82182EA8) cuts it into rows that are linear in time (a note crosses the first real_highway_lines = 1024 in
//   scroll_time - destroy_time: 1.5 s on Expert) and whose heights follow h[0] = 1, h[i] = (h[i-1] * f) ^ e with f, e
//   = perspectivefact 1.00108 and perspectiveexp 1.00125, normalised over the 1024: in closed form ln h[i] =
//   A (e^i - 1) with A = e ln f / (e - 1). The rows near the strike line are 9.4 times the far ones, and the width
//   ratio 3.2 is close to the square root of that, as a real camera's would be. Everything else at the far end follows
//   the top width: a gem's scale is gem_start_scale x (1 + widthoffsetfactor x its place from the top), and the beat
//   lines (fretbar_start_scale) and sustains (whammy_top_width, whammy_width_offset) are read the same way.
//   - Highway perspective: the projection's compression times p (A x p, the same e): flatter below 100 %, steeper above;
//     the top width the one a camera gives with that compression (160 x 3.06 ^ (1 - p), 3.06 the console's square
//     root), the far end's sizes with it and the bottom's unchanged (widthoffsetfactor = 512 / top - 1).
//   - Highway length: k times the time on the highway, the same projection continued beyond the console's far end, so
//     the console's part stays where it was and the notes keep their speed at the strike line: the rows of the time
//     k T are those of the console's T extended (e' = e^k, A' = A e^(1024 (1 - k)), exact), the height then what the
//     console's part plus the longer part take (at 100 % perspective, 170 % adds 61 px: the far end at y = 244, 98
//     wide), the top width on the console's side lines, the texture's tiling times k, the sidebars with the height.
//     The time: every difficulty's scroll_time and destroy_time times k (a note crosses in k (scroll_time -
//     destroy_time), also with the Hyperspeed cheat's factor). The first version scaled the height and scroll_time
//     alone: the highway looked as seen from above and the notes came 18 % slower at 150 % (Gustavo's look,
//     local_docs/49).
//   - The notes' speed at the strike line: a note crosses the highway in the same time at any perspective, so where the
//     rows near the strike line are shorter (below 100 %) it arrives slower in pixels, and faster above 100 %: s, the
//     strike line's row's share of the highway against the console's (0.444, 0.598, 0.784, 1.243, 1.509 at 25, 50, 75,
//     125, 150 %; the same for every length). Hyperspeed 5 at 75 % felt like Hyperspeed 2 at 100 % (a player's report,
//     Gustavo's run, local_docs/65). With ghwor_highway_keep_speed the times on the highway are multiplied by s as
//     well as by the length (scroll_time and destroy_time, so a note crosses in k s (scroll_time - destroy_time) and
//     the Hyperspeed keeps its ratios): the notes reach the strike line at the console's speed and show s times as long.
//     The texture's tiling only follows the length: the highway's picture keeps its look and moves with the notes.
//     The scale is left out (it shrinks the gems with the highway). One factor for every player count (the time is
//     one per difficulty): with two to four players at 75 % their own s is 0.81 to 0.84, so their notes come 4-7 %
//     faster than the console's (local_docs/66).
//   - Two to four players: each row of highway_scale_chart has its own projection (perspectivefact, perspectiveexp),
//     changed the same way, and its extra_offset_factor (the bottom's narrowing) divided by the top's change, so each
//     highway's bottom is the console's.
// - Highway style: highway_normal (guitar_tweaks.qb, [255 255 255 255]) is the highway's color, the texture's
//   multiplier (setup_highway; GuitarEvent_StarPowerOff and a miss's highway_pulse_black set it back), and
//   highway_starpower the color highway_pulse_black goes back to in Star Power ([64 255 255 255]). Dark is the
//   community's black highway: [0 0 0 255] and [64 0 0 255].
// - Crowd: off by the game's own "soundcheck" cheat. At each song's start start_gem_scroller calls
//   options_cheats_set_soundcheck with $cheat_soundcheckmode (-1, guitar.qb), which with 1 calls hide_crowd_models:
//   the 2D crowd hidden and the Crowd3D render batches' visibility mask 1. The global is read as 1 there only, so it
//   keeps its value for the stats (agora_write_stats). disable_crowd, which practice mode uses, cannot do it: with it
//   CreateCrowd3D makes no Crowd3D system, and a venue's crowd nodes then read a null object (sub_824CE060).
// - Whammy sound effect (local_docs/50): sub_8218C8A8, the whammy bar's work on a held sustain (called by the sustain's
//   sub_8218ED00 and by sub_82182AF0), gives the audio manager the bend at 0x8218CB3C (bl sub_820D6CE0, f1 from a
//   fnmsubs of the bar's value). sub_820D6CE0 keeps it at +28 of the player's stream and sets the stream's pitch to the
//   lowest of its players' (from 1.0, 0x82000A78) through sub_823BA398 -> sub_822F3A08. Off: f1 = 1.0 there, the pitch
//   unbent; the bar still wobbles the sustain on the highway and fills Star Power (other code). A remote online
//   player's bend (SongAudioSetWhammy, sub_820D39D0) is left alone.
// - Instrument volume on a miss (local_docs/47, 50): GuitarEvent_MissedNote and GuitarEvent_UnnecessaryNote call
//   PlayerSetVolume volume = 0 and UpdateGuitarVolume (sub_821E4330), which calls sub_820D2A88(manager + 1824, player -
//   1, guitar_volume > 0) for each player: the player's stream entry at manager + 3156 + player x 40 (+0 its type, 1
//   guitar or 2 bass; +8 the flag the last call stored; +32 whether it has several streams). Its three ways: one stream
//   (0x820D2B70: bl sub_820D9940 with f1 = 1.0 or 0.0, the time [manager + 3144] up or [+3148] down, 0 and 0.02 s),
//   several (0x820D2D50: sub_820D1298's target stored at +28, 1.084 or 0 in a Quest song), or, when two or more players
//   play the same part (sub_820D26B8 sets bit 1, 2 or 4 of [manager + 3140]), a crossfade table of their states. Other
//   scripts mute with PlayerSetVolume too (Freeplay's players sitting out, practice, the first note's window), so a
//   miss is known by the thread's last "$" reader, the miss's script (its $is_network_game just before; nothing between
//   reads a global), and by the entry's flag stored on. Then the flag is passed on (the "on" target) and the target
//   times the percentage at the two stores, with the down ramp's time. Two players on the same part: only 100 % (the
//   flag on). The drums mute through SetAllDrumStates: not changed.

#include "mods.h"

#include "gem_colors.h"
#include "guest_call.h"

#include "settings.h"
#include <rex/kernel/title_runtime.h>
#include <rex/logging/log_category.h>
#include <rex/ppc/context.h>
#include <rex/ppc/hook.h>

#include <algorithm>
#include <chrono>
#include <atomic>
#include <cmath>
#include <cstring>
#include <initializer_list>
#include <mutex>
#include <string>
#include <vector>

#include "highway_images.h"
#include "lyrics.h"
#include "script_globals.h"

REX_IMPORT(__imp__sub_823CC0B0, FindElement, uint32_t(uint32_t, uint32_t));  // the manager, an id: the element

namespace ghwor::mods {
namespace {

// The console's highway (guitar_tweaks.qb's highway_guitar1, freeplay_data.qb's highway_scale_chart), as floats.
constexpr double kPlayline = 655.0;
constexpr double kScreenBottom = 720.0;  // the point the highway's scale keeps still
constexpr double kHeight = 350.0;
constexpr double kTopWidth = 160.0;
constexpr double kBottomWidth = 512.0;  // 160 x (1 + 2.2)
constexpr int kRows = 1024;             // real_highway_lines
constexpr double kHighestTop = 50.0;    // the far end no higher than this (of 720)

struct Projection {
  double f;  // perspectivefact
  double e;  // perspectiveexp
};

double AsFloat(double v) { return double(float(v)); }

// highway_scale_chart's rows: one to four players' projections and the bottom's narrowing.
const Projection kChart[4] = {{AsFloat(1.00108), AsFloat(1.00125)},
                              {AsFloat(1.00158), AsFloat(1.0005)},
                              {AsFloat(1.00168), AsFloat(1.00027)},
                              {AsFloat(1.00144), AsFloat(1.00028)}};
const double kChartOffset[4] = {0.0, -0.4, -0.5, -0.9};

double Exponent(const Projection& p) { return p.e * std::log(p.f) / (p.e - 1.0); }

// The projection with its compression times `perspective` and its time window times `length`.
Projection Transform(const Projection& in, double perspective, double length) {
  const double a = Exponent(in) * perspective * std::pow(in.e, kRows * (1.0 - length));
  const double e = std::pow(in.e, length);
  return {std::exp(a * (e - 1.0) / e), e};
}

// The place from the far end (0) to the strike line (1) of a fractional row, as GeneratePosTable makes them.
double Place(const Projection& p, double row) {
  std::vector<double> h(kRows + 1);
  h[0] = 1.0;
  for (int i = 1; i <= kRows; ++i) {
    h[i] = std::pow(h[i - 1] * p.f, p.e);
  }
  double sum = 0.0;
  for (int i = 0; i < kRows; ++i) {
    sum += h[i];
  }
  const int whole = std::clamp(int(std::floor(row)), 0, kRows - 1);
  double place = 0.0;
  for (int i = 0; i < whole; ++i) {
    place += h[i];
  }
  place += h[whole] * (row - whole);
  return place / sum;
}

// The notes' speed in pixels at the strike line with the perspective p, against the console's: the last row's share of
// the highway (the same for every length: the length continues the projection beyond the far end).
double StrikeLineSpeed(double p) {
  const auto last_row = [](const Projection& projection) { return 1.0 - Place(projection, kRows - 1); };
  return last_row(Transform(kChart[0], p, 1.0)) / last_row(kChart[0]);
}

struct Shape {
  Projection one_player;  // highway_guitar1's and the chart's first row
  double height;          // highway_height
  double top_width;       // highway_top_width
};

// The highway for a perspective p and a length k (1, 1 = the console's).
Shape Make(double p, double k) {
  Shape out;
  out.one_player = Transform(kChart[0], p, k);
  // The console's far end, at the time T, is the new row 1024 (1 - 1/k); it stays at y = 305.
  out.height = k == 1.0 ? kHeight : kHeight / (1.0 - Place(out.one_player, kRows * (1.0 - 1.0 / k)));
  // The top width a camera gives with this compression, at the console's far end (the width goes with the square root of
  // the rows' heights: the console's near rows are R = exp(A (e^1024 - 1)) = 9.4 times its far ones, its top 160 =
  // 512 / 3.2, sqrt(R) = 3.06); beyond it on the same side lines.
  const double sqrt_r = std::exp(Exponent(kChart[0]) * (std::pow(kChart[0].e, kRows) - 1.0) / 2.0);
  const double top_at_305 = std::min(kBottomWidth, kTopWidth * std::pow(sqrt_r, 1.0 - p));
  out.top_width = top_at_305 + (kBottomWidth - top_at_305) * (kHeight - out.height) / kHeight;
  return out;
}

// The highway times s (all of it) and times w more (what sits in the lanes), after the length's and the perspective's
// changes. `shape` is the highway those leave (the console's without them).
void ResizeHighway(double s, double w, const Shape& shape) {
  const double lanes = s * w;
  // The rails lie along the side lines: their length with the side's (as for the perspective, below).
  const auto side = [&](double width) {
    return std::hypot(shape.height, width * (kBottomWidth - shape.top_width) / 2.0);
  };
  const double rails = s * side(w) / side(1.0);
  // highway_guitar1's sizes in pixels and its sprites' scales (the console's in local_docs/46 and 47).
  const auto scale = [](std::initializer_list<const char*> fields, double factor) {
    for (const char* field : fields) {
      script::Scale(std::string("highway_guitar1.") + field, factor);
    }
  };
  scale({"highway_height", "highway_fade", "fretbar_start_scale[1]", "sidebar_x_scale", "string_scale_y",
         "prepass_border_top", "prepass_border_bottom", "prepass_border_x", "rockmeter_pos[0]", "rockmeter_pos[1]",
         "rockmeter_scale", "ns_meter_pos[0]", "ns_meter_pos[1]", "ns_meter_scale"},
        s);
  scale({"highway_top_width", "gem_start_scale[*]", "fretbar_start_scale[0]", "whammy_top_width",
         "whammy_top_width_open_note", "drum_fill_scale_x", "starpower_fx_scale", "nowbar_scale_x", "nowbar_scale_y",
         "string_scale_x"},
        lanes);
  scale({"sidebar_y_scale"}, rails);
  // The buttons' necks: the neck's height is neck_lip_add / neck_sprite_size (16 / 16) and its foot neck_lip_base (5)
  // above the strike line, integers in the game.
  script::ScaleAsFloat("neck_lip_add", lanes);
  script::ScaleAsFloat("neck_lip_base", lanes);
  // The strike line, toward the bottom of the screen, and its glow, at (0, 650) in the buttons' container: 5 px above.
  script::Set("highway_guitar1.highway_playline", HighwayPlayline());
  script::Set("nowbar_glow_pos[1]", HighwayPlayline() - (kPlayline - 650.0) * lanes);
  // How far a fret's button rises while its note is held (20 px), and where a drum's sustain tail starts (-32 px).
  script::Scale("button_up_pixels", lanes);
  script::Scale("whammy_bottom_tweak", s);
  // The strike line's sparks (NoteFX and WhammyFXOn emit into systems made from these): their sizes and speeds in
  // pixels, and the sustain sparks' place above their sprite.
  script::Scale("button_fx_offset", lanes);
  for (const char* params : {"hit_particle_params", "star_hit_particle_params", "drum_accent1_hit_particle_params",
                             "drum_accent2_hit_particle_params", "drum_accent3_hit_particle_params",
                             "whammy_particle_params"}) {
    for (const char* field : {"start_scale[0]", "start_scale[1]", "end_scale[0]", "end_scale[1]", "emit_start_radius",
                              "emit_radius", "velocity", "friction[0]", "friction[1]"}) {
      script::Scale(std::string(params) + "." + field, lanes);
    }
  }
}

}  // namespace

double HighwayScale() { return std::clamp(ghwor::GetSettings().highway_scale.Get(), 40, 150) / 100.0; }

double HighwayWidth() { return std::clamp(ghwor::GetSettings().highway_width.Get(), 50, 150) / 100.0; }

double HighwayPlayline() { return std::round(kScreenBottom - (kScreenBottom - kPlayline) * HighwayScale()); }

// The highway's shape and look (scale, width, length, perspective, the notes' speed, style, opacity) as the game's
// script globals: the group "highway" of src/script_globals.cpp, made at the start (Configure) and again when the
// in-game menu changes one of them (ReapplyHighway). Returns the summary's words.
static std::string HighwayChanges() {
  std::string summary;
  const int32_t scale = std::clamp(ghwor::GetSettings().highway_scale.Get(), 40, 150);
  if (scale != 100) {
    summary += " highway scale " + std::to_string(scale) + " %";
  }
  const int32_t width = std::clamp(ghwor::GetSettings().highway_width.Get(), 50, 150);
  if (width != 100) {
    summary += " highway width " + std::to_string(width) + " %";
  }

  const int32_t perspective = std::clamp(ghwor::GetSettings().highway_perspective.Get(), 10, 200);
  const int32_t asked = std::clamp(ghwor::GetSettings().highway_length.Get(), 100, 300);
  // The length that fits: the far end, with the scale, no higher than y = 50.
  int32_t length = asked;
  const double larger = std::max(1.0, scale / 100.0);
  const double room = (kScreenBottom - (kScreenBottom - kPlayline) * larger - kHighestTop) / larger;
  while (length > 100 && Make(perspective / 100.0, length / 100.0).height > room) {
    length -= 5;
  }
  if (length != asked) {
    REXLOG_INFO("[mods] highway length {} % with perspective {} % and scale {} %: {} %, the most that fits", asked,
                perspective, scale, length);
  }
  if (perspective != 100 || length != 100) {
    const double p = perspective / 100.0;
    const double k = length / 100.0;
    const Shape highway = Make(p, k);
    const double c = highway.top_width / kTopWidth;  // the far end's sizes
    const double width_offset = kBottomWidth / highway.top_width - 1.0;
    script::Set("highway_guitar1.highway_height", std::round(highway.height));
    script::Set("highway_guitar1.perspectivefact", highway.one_player.f);
    script::Set("highway_guitar1.perspectiveexp", highway.one_player.e);
    script::Set("highway_guitar1.highway_top_width", highway.top_width);
    script::Set("highway_guitar1.widthoffsetfactor", width_offset);
    script::Set("highway_guitar1.whammy_width_offset", width_offset);
    script::Scale("highway_guitar1.gem_start_scale[*]", c);
    script::Scale("highway_guitar1.fretbar_start_scale[0]", c);
    script::Scale("highway_guitar1.fretbar_start_scale[1]", c);
    script::Scale("highway_guitar1.whammy_top_width", c);
    script::Scale("highway_guitar1.whammy_top_width_open_note", c);
    // The sidebars' sprites lie along the slanted sides (their angle generate_pos_table's own): their length with
    // the side's (the console's sqrt(350^2 + 176^2) = 392), not with the height (at 25 % perspective the sides are
    // almost upright: the height's ratio left them 60 px past the far end).
    const auto side = [](double height, double top) { return std::hypot(height, (kBottomWidth - top) / 2.0); };
    script::Scale("highway_guitar1.sidebar_y_scale",
                  side(highway.height, highway.top_width) / side(kHeight, kTopWidth));
    script::Scale("highway_guitar1.ghighwaytiling", k);
    for (int row = 0; row < 4; ++row) {
      const Projection projection = Transform(kChart[row], p, k);
      const std::string at = "highway_scale_chart[" + std::to_string(row) + "].";
      script::Set(at + "perspectivefact", projection.f);
      script::Set(at + "perspectiveexp", projection.e);
      if (row > 0) {
        script::Set(at + "extra_offset_factor", kChartOffset[row] / c);
      }
    }
    // The times on the highway: the length's, and with ghwor_highway_keep_speed the perspective's speed.
    const double speed = perspective != 100 ? StrikeLineSpeed(p) : 1.0;
    const bool keep_speed = perspective != 100 && ghwor::GetSettings().highway_keep_speed.Get();
    const double time = k * (keep_speed ? speed : 1.0);
    if (time != 1.0) {
      script::Scale("difficulty_list_props.*.scroll_time", time);
      script::Scale("destroy_time", time);
    }
    if (perspective != 100) {
      summary += " highway perspective " + std::to_string(perspective) + " %";
      // Expert's 2.5 s scroll time less the 1 s destroy time, without Hyperspeed.
      const double expert = 1.5 * time;
      if (keep_speed) {
        summary += " (notes at the console's speed)";
        REXLOG_INFO("[mods] highway perspective {} %: the notes reach the strike line at the console's speed "
                    "(ghwor_highway_keep_speed: the times on the highway x {:.3f}, {:.2f} s on Expert instead of "
                    "{:.2f})",
                    perspective, speed, expert, 1.5 * k);
      } else {
        REXLOG_INFO("[mods] highway perspective {} %: the notes reach the strike line at {:.2f} of the console's "
                    "speed ({:.2f} s on Expert; ghwor_highway_keep_speed off)",
                    perspective, speed, expert);
      }
    }
    if (length != 100) {
      summary += " highway length " + std::to_string(length) + " %";
    }
    REXLOG_INFO("[mods] the highway: {:.0f} high (far end at y = {:.0f}), {:.0f} wide at the top, perspective {:.7f} "
                "{:.7f}",
                highway.height, kPlayline - highway.height, highway.top_width, highway.one_player.f,
                highway.one_player.e);
  }

  // After the length's and the perspective's values are set: the scale and the width multiply them.
  if (scale != 100 || width != 100) {
    ResizeHighway(scale / 100.0, width / 100.0, Make(perspective / 100.0, length / 100.0));
  }

  const std::string style = ghwor::GetSettings().highway_style.Get();
  if (style == "dark") {
    for (int i = 0; i < 3; ++i) {
      script::Set("highway_normal[" + std::to_string(i) + "]", 0);
    }
    script::Set("highway_starpower[1]", 0);
    script::Set("highway_starpower[2]", 0);
    summary += " highway style dark";
  } else {
    gem_colors::TintHighway();  // Star Power's tint in the notes' colours (src/gem_colors.cpp)
    if (style != "original" && !style.empty()) {
      REXLOG_WARN("[mods] ghwor_highway_style \"{}\": not a style (original, dark); the original", style);
    }
  }
  // The highway's opacity: the alpha of its colors (the normal one, Star Power's after a miss, a miss's flash), and
  // the game's cut-out of the venue under it left out (GHWoRHighwayPrepassHook).
  const int32_t opacity = std::clamp(ghwor::GetSettings().highway_opacity.Get(), 0, 100);
  if (opacity < 100) {
    const double alpha = std::round(255.0 * opacity / 100.0);
    script::Set("highway_normal[3]", alpha);
    script::Set("highway_starpower[3]", alpha);
    script::Set("highway_pulse[3]", alpha);
    summary += " highway opacity " + std::to_string(opacity) + " %";
  }
  return summary;
}

// The game's C keeps the highway's colors (highway_normal, highway_starpower and the other colors and times it reads
// with them) once a session: sub_821E8880, which sets the highway's color as Star Power goes on and off, reads them
// the first time and sets this byte (0x821E9084), then uses its copies. Cleared, its next call reads them again.
constexpr uint32_t kHighwayColorsRead = 0x828B9A90;

bool ReapplyHighway() {
  const auto start = std::chrono::steady_clock::now();
  const bool done = script::ReplaceGroup("highway", [] { HighwayChanges(); });
  if (done) {
    if (rex::kernel::TitleRuntime* runtime = REX_RUNTIME()) {
      if (uint8_t* base = runtime->GetMembase().GetBase()) base[kHighwayColorsRead] = 0;
    }
  }
  const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
  REXLOG_INFO("[mods] the highway's shape and look {} ({:.1f} ms)",
              done ? "made again from the settings" : "not changed (the scripts not loaded)", ms);
  return done;
}

// The cut-out's window and sprite (create_highway_prepass), a pair a player. The window keeps viewportrenderpre (the
// hook GHWoRHighwayPrepassHook), and the sprite's draw object a copy of it, taken when the sprite is made (sub_824BB3E8:
// [[sprite + 584] + 40] + 28); the draw lists are chosen by that copy at every draw (sub_824D82F0). So the opacity
// changed in a song needs both written: with the window's alone, the venue stayed cut out (black under a see-through
// highway) until the song was started again.
constexpr uint32_t kElementManager = 0x829A8854;  // a pointer (sub_823CC310)
constexpr uint32_t kWindowRenderPre = 604;
constexpr uint32_t kSpriteDrawable = 584, kDrawableObject = 40, kObjectRenderPre = 28;

static bool SeeThrough() { return std::clamp(ghwor::GetSettings().highway_opacity.Get(), 0, 100) < 100; }

void UpdateHighwayCutout(PPCRegister& r1) {
  rex::kernel::TitleRuntime* runtime = REX_RUNTIME();
  uint8_t* base = runtime ? runtime->GetMembase().GetBase() : nullptr;
  if (!base) return;
  const auto load = [base](uint32_t address) {
    uint32_t value;
    std::memcpy(&value, base + address, 4);
    return __builtin_bswap32(value);
  };
  const uint32_t manager = load(kElementManager);
  GuestCall call(r1);
  if (!manager || !call) return;
  const uint8_t cut_out = SeeThrough() ? 0 : 1;
  for (int player = 1; player <= 4; ++player) {
    const std::string number = std::to_string(player);
    const uint32_t window = call(FindElement, manager, script::QbKey("prepass_windowp" + number));
    const uint32_t sprite = call(FindElement, manager, script::QbKey("prepass_spritep" + number));
    const uint32_t drawable = sprite ? load(sprite + kSpriteDrawable) : 0;
    const uint32_t object = drawable ? load(drawable + kDrawableObject) : 0;
    if (!window || !object) continue;
    base[window + kWindowRenderPre] = cut_out;
    if (base[object + kObjectRenderPre] == cut_out) continue;
    base[object + kObjectRenderPre] = cut_out;
    REXLOG_INFO("[mods] player {}: the highway's cut-out of the venue {} (ghwor_highway_opacity)", player,
                cut_out ? "back" : "left out");
  }
}

void Configure() {
  static std::once_flag once;
  std::call_once(once, [] {
    std::string summary;
    script::BeginGroup("highway");
    summary += HighwayChanges();
    script::EndGroup();
    if (!ghwor::GetSettings().crowd.Get()) {
      script::ReadAs("options_cheats_set_soundcheck", "cheat_soundcheckmode", 1);
      summary += " crowd off";
    }
    if (!ghwor::GetSettings().whammy_sound.Get()) {
      summary += " whammy sound off";
    }
    const int32_t miss =
        ghwor::GetSettings().miss_lower.Get() ? std::clamp(ghwor::GetSettings().miss_volume.Get(), 0, 100) : 100;
    if (miss > 0) {
      script::TrackReaders();
      summary += " instrument on a miss " + std::to_string(miss) + " %";
    }
    if (!summary.empty()) {
      REXLOG_INFO("[mods]{}", summary);
    }
    // The game's timing with Dolby Digital whatever speakers it is told (Gustavo, 2026-11-18: "siempre sí lo quiero").
    // Its scripts' setlagoffsets adds default_lag_settings, then default_lag_settings_dolbydigital when
    // IsDolbyDigitalEnabled; on xenon -45 / -61 / +53 and -30 / -30 / -30 ms (gem, input, drum MIDI). The base takes the
    // Dolby offsets and the Dolby set adds nothing: -75 / -91 / +23 with 5.1, stereo and mono alike, the timing every
    // player had while the SDK always answered Dolby Digital (docs/technical/speakers-and-dolby.md).
    if (ghwor::GetSettings().dolby_timing.Get()) {
      script::Set("default_lag_settings.xenon.gem_lag_ms", -45 - 30);
      script::Set("default_lag_settings.xenon.input_lag_ms", -61 - 30);
      script::Set("default_lag_settings.xenon.drum_midi_lag_ms", 53 - 30);
      script::Set("default_lag_settings_dolbydigital.xenon.gem_lag_ms", 0);
      script::Set("default_lag_settings_dolbydigital.xenon.input_lag_ms", 0);
      script::Set("default_lag_settings_dolbydigital.xenon.drum_midi_lag_ms", 0);
      REXLOG_INFO("[speakers] the Dolby Digital timing (-30 ms) whatever the speakers (ghwor_dolby_timing)");
    }
    highway::Configure();  // the highway's picture (src/highway_images.cpp)
    lyrics::Configure();   // the lyrics on screen while playing (src/lyrics.cpp)
  });
}

}  // namespace ghwor::mods

namespace {

bool WhammySound() {
  static const bool on = ghwor::GetSettings().whammy_sound.Get();
  return on;
}

// The launcher's switch off (3.30): never lowered, as at 100 %.
int32_t MissVolume() {
  static const int32_t volume =
      ghwor::GetSettings().miss_lower.Get() ? std::clamp(ghwor::GetSettings().miss_volume.Get(), 0, 100) : 100;
  return volume;
}

uint8_t* GuestBase() {
  rex::kernel::TitleRuntime* runtime = REX_RUNTIME();
  return runtime ? runtime->GetMembase().GetBase() : nullptr;
}

uint32_t Load32(const uint8_t* base, uint32_t address) {
  uint32_t value;
  std::memcpy(&value, base + address, 4);
  return __builtin_bswap32(value);
}

float LoadFloat(const uint8_t* base, uint32_t address) {
  const uint32_t bits = Load32(base, address);
  float value;
  std::memcpy(&value, &bits, 4);
  return value;
}

constexpr uint32_t kMissedNote = 0x8D14D919;       // GuitarEvent_MissedNote
constexpr uint32_t kUnnecessaryNote = 0x1D649F39;  // GuitarEvent_UnnecessaryNote
constexpr uint32_t kStreamEntries = 3156;          // the players' stream entries in the audio manager, 40 bytes each
constexpr uint32_t kSharedParts = 3140;            // bit 1 / 2 / 4: two or more players on that part
constexpr uint32_t kRampDownTime = 3148;           // instrument_missed_note_ramp_down_time

// The part of the "on" target a miss leaves in this call (1 = no change), set at the ramp's entry for its stores.
thread_local double t_miss_part = 1.0;

std::atomic<int> g_whammy_logged{0};
std::atomic<int> g_miss_logged{0};

// The target times the part a miss leaves, ramped down in the console's time (the "on" target would ramp up in 0 s).
void MissVolumeStore(PPCRegister& r30, PPCRegister& f1, PPCRegister& f31) {
  if (t_miss_part >= 1.0) {
    return;
  }
  if (uint8_t* base = GuestBase()) {
    f31.f64 = LoadFloat(base, r30.u32 + kRampDownTime);
  }
  if (g_miss_logged.load() <= 4) {
    REXLOG_INFO("[mods] a miss's target {:.3f} -> {:.3f} in {:.3f} s", f1.f64, f1.f64 * t_miss_part, f31.f64);
  }
  f1.f64 *= t_miss_part;
}

}  // namespace

// [[midasm_hook]] 0x82581C7C (sub_82581BC0, a window element made: after it read viewportrenderpre into +604): r30 =
// the element. Only create_highway_prepass's windows set it (the one script that names it): a highway-shaped sprite
// drawn into bg_viewport before the venue, so the venue is never drawn under the highway (black behind a see-through
// one). With the highway's opacity below 100 the flag is cleared: the window is an ordinary one of bg_viewport. The
// opacity changed while a highway is on screen (the in-game menu): UpdateHighwayCutout.
void GHWoRHighwayPrepassHook(PPCRegister& r30) {
  if (!ghwor::mods::SeeThrough()) {
    return;
  }
  if (uint8_t* base = GuestBase(); base && base[r30.u32 + 604]) {
    base[r30.u32 + 604] = 0;
    static std::atomic<bool> logged{false};
    if (!logged.exchange(true)) {
      REXLOG_INFO("[mods] the highway's cut-out of the venue left out (ghwor_highway_opacity)");
    }
  }
}

// [[midasm_hook]] 0x8218CB3C (sub_8218C8A8, bl sub_820D6CE0: the local player's whammy bend): f1 = the pitch.
void GHWoRWhammySoundHook(PPCRegister& f1) {
  if (WhammySound()) {
    return;
  }
  if (f1.f64 != 1.0 && g_whammy_logged.fetch_add(1) < 2) {
    REXLOG_INFO("[mods] the whammy's bend {:.3f} held at 1 (ghwor_whammy_sound off)", f1.f64);
  }
  f1.f64 = 1.0;
}

// [[midasm_hook]] 0x820D2A88 (the entry of sub_820D2A88, the instrument's volume ramp): r3 = the audio manager's
// stream state (+1824), r4 = the player - 1, r5 = the flag (the player's guitar_volume > 0).
void GHWoRMissVolumeHook(PPCRegister& r3, PPCRegister& r4, PPCRegister& r5) {
  t_miss_part = 1.0;
  const int32_t volume = MissVolume();
  if (volume <= 0 || (r5.u32 & 0xFF) != 0 || r4.u32 >= 4) {
    return;
  }
  const uint32_t reader = ghwor::script::LastReader();
  if (reader != kMissedNote && reader != kUnnecessaryNote) {
    return;
  }
  uint8_t* base = GuestBase();
  if (!base) {
    return;
  }
  const uint32_t entry = r3.u32 + kStreamEntries + r4.u32 * 40;
  const uint32_t type = Load32(base, entry);
  // Guitar or bass (the function's own test), and on until now: the game's own mute (a Freeplay player sitting out) is
  // not a miss.
  if ((type != 1 && type != 2) || base[entry + 8] == 0) {
    return;
  }
  const bool shared = base[entry + 32] != 0 && (Load32(base, r3.u32 + kSharedParts) & type) != 0;
  if (shared && volume < 100) {
    return;
  }
  r5.u64 = 1;
  t_miss_part = volume / 100.0;
  if (g_miss_logged.fetch_add(1) < 4) {
    REXLOG_INFO("[mods] a miss (script {:08X}, player {}): the instrument kept at {} %", reader, r4.u32 + 1, volume);
  }
}

// [[midasm_hook]] 0x820D2B70 (sub_820D2A88's one stream: before bl sub_820D9940): r30 = the manager's stream state,
// f1 = the target, f31 = the ramp's time.
void GHWoRMissVolumeSingleHook(PPCRegister& r30, PPCRegister& f1, PPCRegister& f31) { MissVolumeStore(r30, f1, f31); }

// [[midasm_hook]] 0x820D2D50 (sub_820D2A88's several streams: before the target is stored at +28): the same registers.
void GHWoRMissVolumeMultiHook(PPCRegister& r30, PPCRegister& f1, PPCRegister& f31) { MissVolumeStore(r30, f1, f31); }
