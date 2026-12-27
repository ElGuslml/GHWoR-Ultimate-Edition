// ghwor - the hit window drawn on the note highway (ghwor.hit_window_band, off;
// docs/technical/hit-engine.md, local_docs/160).
//
// A gray band under the notes, from where a note is when its window opens to where it is when the window closes: the
// engine's own window (src/hit_engine.cpp) of the next note to hit, so with a dynamic window it shrinks and grows with
// the notes' gaps. The highway is 2D: the game places each beat line and gem, in every frame, from the player's position
// tables (GeneratePosTable: 1152 rows, row 1024 the strike line), a note t ms from the strike line at row
// 1024 (1 + t / T), T its time on the highway (scroll_time - destroy_time). The band reads the same tables, so the
// highway's scale, width, length and perspective, the game's Hyperspeed and more than one player are followed.
//
// It is kStrips flat white sprites, made by our script ghwor_hit_window_make (src/imported_scripts.cpp, called by the
// game's setup_highway) in the beat lines' container, between the highway's picture and them, and placed here with the
// game's own setters right after it placed the gems (0x8219F2E0), and after a reshape of the in-game menu, in whose pause no
// game frame passes (Place, from src/ingame_menu.cpp). Each strip is as wide as the highway at its middle; its
// ends lie under the rails. The edges between strips stay on even lines of the game's 720, whole pixels at every internal
// resolution, so two strips never share or leave out a line.
//
// With two to four players the game makes each highway smaller in three ways (update_highway_scale): all of it narrower by
// hw_x_scale, which it sets on that container; its near end narrower still (extra_offset_factor), read here; and lower
// (hw_y_scale), which cuts the near end off: the sides keep their slope, and the strike line is only that share of the
// way (0.77 with two) from the far end's width to the near end's. A beat line's width goes by the table of those shares.

#include "hit_window_band.h"

#include "guest_call.h"
#include "guest_qb.h"
#include "hit_engine.h"
#include "settings.h"

#include <rex/kernel/title_runtime.h>
#include <rex/logging/log_category.h>
#include <rex/ppc/context.h>
#include <rex/ppc/hook.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <format>
#include <vector>

REX_IMPORT(__imp__sub_823CC0B0, FindElement, uint32_t(uint32_t, uint32_t));               // the manager, an id: the element
REX_IMPORT(__imp__sub_823D3CC0, SetElementPos, uint32_t(uint32_t, float, float, uint32_t));
REX_IMPORT(__imp__sub_823D41C8, SetElementScale, uint32_t(uint32_t, float, float, uint32_t, uint32_t));
REX_IMPORT(__imp__sub_823D4398, SetElementAlpha, uint32_t(uint32_t, float, uint32_t));

namespace {

using ghwor::hit_window_band::kStrips;

constexpr uint32_t kElementManager = 0x829A8854;  // a pointer (sub_823CC310)
constexpr uint32_t kPlayerTable = 0x828BC514;
constexpr uint32_t kScrollTime = 1216;            // a player's, s
constexpr uint32_t kDestroyTime = 0x828B1EE4;     // the global's copy for the highways, s
constexpr uint32_t kRowsY = 0x828B11E0;           // the position tables' heights, a pointer per player
constexpr uint32_t kRowsShare = 0x828B12B0;       // the same rows' share of the way from the far end to the near one (1 at the strike line with one player)
constexpr uint32_t kBottomScale = 0x18C5C;        // a highway object's: its near end's narrowing (extra_bottom_x_scale; 1 with one player)
constexpr int kStrikeRow = 1024, kLastRow = 1152;
constexpr float kStripWidth = 100, kStripHeight = 10;  // ghwor_hit_window_make's dims
constexpr float kAlpha = 0.18f;                        // a light gray over the board, by eye
constexpr float kInsideRails = 0.985f;
// The game's pictures of a gem and of a button have their base this share of the highway's width above the point they
// are placed at (measured on a shot against the gems' places: 12 of 435 at the strike line): the band goes with them, so
// a note is in it when its base is.
constexpr float kLift = 0.028f;
constexpr double kEaseMs = 45;                         // a dynamic window's changes of size

float LoadF(const uint8_t* base, uint32_t a) {
  const uint32_t v = guest_qb::L32(base, a);
  float f;
  std::memcpy(&f, &v, 4);
  return f;
}

float Number(const uint8_t* base, uint32_t s, uint32_t key) {
  const uint32_t c = guest_qb::Component(base, s, key);
  if (!c) return 0;
  if (base[c + 2] == guest_qb::kTypeFloat) return LoadF(base, c + 8);
  if (base[c + 2] == guest_qb::kTypeInteger) return float(int32_t(guest_qb::L32(base, c + 8)));
  return 0;
}

float FloatGlobal(const uint8_t* base, uint32_t key) {
  const uint32_t node = guest_qb::GlobalNode(base, key);
  if (!node) return 0;
  if (base[node + 2] == guest_qb::kTypeFloat) return LoadF(base, node + 12);
  if (base[node + 2] == guest_qb::kTypeInteger) return float(int32_t(guest_qb::L32(base, node + 12)));
  return 0;
}

struct Band {
  std::array<uint32_t, kStrips> ids{};
  float top_width = 0, bottom_width = 0;  // the highway's, at its far end and at the strike line
  uint32_t frames = 0;
  bool shown = false;                     // the easing has a start
  double early = 0, late = 0;             // the window drawn, ms
  double last_ms = 0;
  uint32_t element = 0;                   // the first strip when last placed, and what was placed
  float y0 = 0, y1 = 0, bottom_scale = 0, whole = 0, placed_top = 0, placed_bottom = 0;
  bool logged = false;
};
std::array<Band, 4> g_bands;

double NowMs() {
  using namespace std::chrono;
  return duration<double, std::milli>(steady_clock::now().time_since_epoch()).count();
}

// The highway's widths (highway_pos_table[player - 1], generate_pos_table's copy of the player's highway).
void ReadWidths(const uint8_t* base, uint32_t player, Band& band) {
  static const uint32_t kTop = guest_qb::QbKey("highway_top_width"), kOffset = guest_qb::QbKey("widthoffsetfactor");
  const uint32_t table = guest_qb::GlobalArray(base, "highway_pos_table");
  if (!table) return;
  const std::vector<uint32_t> rows = guest_qb::ArrayStructs(base, table);
  if (player > rows.size()) return;
  band.top_width = Number(base, rows[player - 1], kTop);
  band.bottom_width = band.top_width * (1.0f + Number(base, rows[player - 1], kOffset));
}

// The height of a row of the player's position table, between two of them by their share.
float RowY(const uint8_t* base, uint32_t table, double row) {
  const double at = std::clamp(row, 0.0, double(kLastRow) - 0.001);
  const int i = int(at);
  const float a = LoadF(base, table + 4 * uint32_t(i)), b = LoadF(base, table + 4 * uint32_t(i + 1));
  return a + float(at - i) * (b - a);
}

// `reshaped`: the highway's shape has just changed, so its widths are read again now.
void PlaceBand(PPCRegister& r1, uint32_t highway, bool reshaped) {
  if (!highway || !ghwor::hit_window_band::Enabled()) return;
  uint8_t* base = guest_qb::GuestBase();
  if (!base) return;
  const uint32_t player = guest_qb::L32(base, highway + 4);
  if (player < 1 || player > g_bands.size()) return;
  const ghwor::hit_engine::ShownWindow* window = ghwor::hit_engine::WindowOf(player);
  const uint32_t manager = guest_qb::L32(base, kElementManager);
  if (!window || !manager) return;
  ghwor::GuestCall call(r1);
  if (!call) return;

  Band& band = g_bands[player - 1];
  if (!band.ids[0]) {
    for (int i = 0; i < kStrips; ++i) band.ids[i] = guest_qb::QbKey(std::format("ghwor_hit_windowp{}_{}", player, i));
  }
  const uint32_t first = call(FindElement, manager, band.ids[0]);
  if (!first) {  // a drummer's highway, or none of ours on it
    band.element = 0;
    return;
  }
  const bool fresh = first != band.element;
  if (fresh || reshaped || band.frames++ % 32 == 0) ReadWidths(base, player, band);

  const double now = NowMs();
  const double passed = std::clamp(now - band.last_ms, 0.0, 100.0);
  band.last_ms = now;
  const double step = !band.shown || fresh ? 1.0 : 1.0 - std::exp(-passed / kEaseMs);
  band.shown = true;
  band.early += (window->early - band.early) * step;
  band.late += (window->late - band.late) * step;
  if (std::abs(window->early - band.early) < 0.25) band.early = window->early;
  if (std::abs(window->late - band.late) < 0.25) band.late = window->late;

  const uint32_t info = guest_qb::L32(base, guest_qb::L32(base, kPlayerTable) + 4 * (player - 1));
  const uint32_t rows = guest_qb::L32(base, kRowsY + 4 * (player - 1));
  const uint32_t shares = guest_qb::L32(base, kRowsShare + 4 * (player - 1));
  const double crossing = info ? (LoadF(base, info + kScrollTime) - LoadF(base, kDestroyTime)) * 1000.0 : 0.0;
  const float bottom_scale = LoadF(base, highway + kBottomScale);
  if (!rows || !shares || crossing <= 1.0 || band.bottom_width <= 0 || bottom_scale <= 0) return;
  // The notes are drawn at the clock + the gems' offset and judged at the clock + the input's: the two differ by the
  // game's own 16 ms (0 with ghwor.hit_window_centered; the video calibration more), so the band sits where the notes are when they can be hit.
  static const uint32_t kGemOffset = guest_qb::QbKey("time_gem_offset_with_lag");
  const double apart = FloatGlobal(base, kGemOffset) - window->input_offset;
  const float far_y = LoadF(base, rows), strike_y = LoadF(base, rows + 4 * kStrikeRow);
  const float strike_share = LoadF(base, shares + 4 * kStrikeRow);
  if (strike_y <= far_y || !(strike_share > 0.01f)) return;
  // The highway's width at a height of the screen (its sides are straight), as the game's of a beat line.
  const float bottom_width = band.bottom_width * bottom_scale;
  const float whole = (strike_y - far_y) / strike_share;  // the highway's height with one player
  const auto width_at = [&](float at) {
    return band.top_width + (bottom_width - band.top_width) * (at - far_y) / whole;
  };
  const auto y = [&](double ms) {
    const float place = RowY(base, rows, kStrikeRow * (1.0 + (ms + apart) / crossing));
    return place - kLift * width_at(place);
  };
  const float y0 = y(-band.early), y1 = y(band.late);
  const bool same = !fresh && std::abs(y0 - band.y0) < 0.05f && std::abs(y1 - band.y1) < 0.05f &&
                    bottom_scale == band.bottom_scale && whole == band.whole && band.top_width == band.placed_top &&
                    band.bottom_width == band.placed_bottom;
  if (same) return;
  band.element = first;
  band.y0 = y0, band.y1 = y1, band.bottom_scale = bottom_scale, band.whole = whole;
  band.placed_top = band.top_width, band.placed_bottom = band.bottom_width;

  // The edges between strips on multiples of an even step, so that kStrips are enough.
  const float length = std::max(y1 - y0, 0.0f);
  const float spacing = std::max(4.0f, 2.0f * std::ceil(length / float(kStrips - 2) / 2.0f));
  float from = y0;
  for (int i = 0; i < kStrips; ++i) {
    const uint32_t element = i ? call(FindElement, manager, band.ids[i]) : first;
    if (!element) continue;
    const float to = std::min(y1, (std::floor(from / spacing + 1e-3f) + 1.0f) * spacing);
    const bool used = to - from > 0.01f;
    if (used) {
      const float width = width_at((from + to) / 2) * kInsideRails;
      call(SetElementPos, element, 0.0f, from, 0u);
      call(SetElementScale, element, width / kStripWidth, (to - from) / kStripHeight, 0u, 0u);
      from = to;
    }
    call(SetElementAlpha, element, used ? kAlpha : 0.0f, 0u);
  }
  if (!band.logged) {
    band.logged = true;
    REXLOG_INFO("[hit window band] player {}: {:.0f} ms before to {:.0f} after the note, drawn from y {:.1f} to {:.1f} "
                "(the buttons at {:.1f}, the highway {:.1f} wide there; a note crosses in {:.0f} ms and is drawn {:+.0f} ms from where it is judged)",
                player, window->early, window->late, y0, y1, strike_y - kLift * width_at(strike_y), width_at(strike_y), crossing,
                apart);
  }
}

}  // namespace

// [[midasm_hook]] 0x8219F2E0 (hooks/hit_window_band.toml; sub_8219F240, a player's highway in a frame, its gems and beat
// lines just placed): r31 = the highway object, +4 its player.
void GHWoRHitWindowBandHook(PPCRegister& r1, PPCRegister& r31) { PlaceBand(r1, r31.u32, false); }

namespace ghwor::hit_window_band {

bool Enabled() { return ghwor::GetSettings().hit_window_band.Get(); }

void Place(PPCRegister& r1, uint32_t highway) { PlaceBand(r1, highway, true); }

}  // namespace ghwor::hit_window_band
