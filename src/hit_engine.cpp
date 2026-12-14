// ghwor - how the game judges a guitar's or bass's notes, by preset (docs/hit-engine.md, local_docs/153, 154): Default
// (WoR), Casual, Precise (YARG's Casual and Precision) or Custom, ghwor.hit_preset; Custom takes each value from its
// own setting. All in sub_82180BA0, a player's input in each frame.
//
// - The hit window. Each frame the game makes the head note's windows, strum (early f30, late f28) and hammer (f31,
//   f29), in seconds: check_time_early / late (0.116 / 0.1, x current_speedfactor) and hammer_time_early / late (0.1),
//   each side made smaller by the gap to the note before (x split_early_percent, 1.15) and after (x
//   split_late_percent, 0.5), sub_821809B8 / sub_82180AB8 (not for a HOPO). The notes are compared with a reference
//   time, f29 = now + check_time_early + the lag offsets: a note is open from reference = its time and missed past
//   its time + early + late. So the window always opens a whole check_time_early before the note and a shortened early
//   side only closes it sooner: with notes 60 ms apart it closed 17 ms before the note (a probe in local_docs/154).
//   GHWoRHitWindowHook sets the four sides for the preset, GHWoRHitReferenceHook takes from the reference what the
//   early side lacks of check_time_early, so the window is [note - early, note + late] (a hammer's too). "console"
//   leaves both alone.
// - Strum leniency: a strum with a note in the window waits strum_before_forming (34 ms, cached at 0x828B1FD8) for its
//   frets. With no note in the window the game makes it an overstrum at once (0x82181FF4); with a "no note" leniency it
//   waits that long for the note to enter. A strum that waited and hit nothing is no overstrum in the game; with
//   ghwor.strum_miss_overstrum it is (GHWoRStrumExpiredHook, the game's own overstrum, sub_821887D0).
// - HOPO leniency: after a note hit without a strum, a strum of its pattern is ignored (+0x180D4, ms) for what is left
//   of that note's window, or until the next note enters; a preset's value replaces it (0x821821B4).
// - Anti-ghosting: a hammer candidate that is not the note's pattern only adds to a counter the game never reads
//   (allowable_hammer_on_fails is read and dropped). Here a wrong fret above the last note's (a ghost, YARG's rule)
//   keeps the note from being hit without a strum until it is hit or missed.
// - The infinite front-end is src/gameplay.cpp's, its value from the preset.

#include "hit_engine.h"

#include "settings.h"

#include <rex/kernel/thread_state.h>
#include <rex/kernel/title_runtime.h>
#include <rex/logging/log_category.h>
#include <rex/ppc/call.h>
#include <rex/ppc/context.h>
#include <rex/ppc/hook.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <format>
#include <string>

REX_IMPORT(__imp__sub_821918C0, GemNote, uint32_t(uint32_t, uint32_t));
REX_IMPORT(__imp__sub_82190FF0, GemFirst, uint32_t(uint32_t));
REX_IMPORT(__imp__sub_821887D0, Overstrum, uint32_t(uint32_t, uint32_t, uint32_t, uint32_t, double));

namespace ghwor::gameplay {
void DisarmFrontEnd(uint32_t player);
}

namespace {

constexpr uint32_t kPlayerTable = 0x828BC514;
constexpr uint32_t kCheckTimeEarly = 396;  // a player's check_time_early / late, s, x current_speedfactor
constexpr uint32_t kCheckTimeLate = 400;
constexpr uint32_t kHammerTimeEarly = 0x828B1FB4;  // hammer_time_early / late as sub_82187600 caches them, s
constexpr uint32_t kHammerTimeLate = 0x828B1FB0;
constexpr uint32_t kStrumBeforeForming = 0x828B1FD8;
constexpr float kWorCheckTimeEarly = 0.116f;  // guitar_tweaks.qb's check_time_early
constexpr uint32_t kLastHit = 0x180C8;        // the player's last hit pattern, 0 after a miss
constexpr uint32_t kPendingStrum = 0x180CC;   // ms left of a strum waiting for its frets, < 0 none
constexpr uint32_t kHopoLeniency = 0x180D4;   // ms a strum of the last HOPO's pattern is ignored
constexpr uint32_t kOpen = 0x100000;

enum class Window { kConsole, kWor, kFull, kFixed, kYarg };

struct Config {
  Window window = Window::kWor;
  double max_ms = 140, min_ms = 40, early = 0.5;  // kFixed / kYarg: the whole window, its early share
  double strum_ms = 34, no_note_ms = 0, hopo_ms = -1;
  bool punish = false, anti_ghost = false, front_end = false;
  std::string name = "wor";
};

uint8_t* Base() {
  rex::kernel::TitleRuntime* runtime = REX_RUNTIME();
  return runtime ? runtime->GetMembase().GetBase() : nullptr;
}
uint32_t Load32(const uint8_t* b, uint32_t a) {
  uint32_t v;
  std::memcpy(&v, b + a, 4);
  return __builtin_bswap32(v);
}
void Store32(uint8_t* b, uint32_t a, uint32_t v) {
  v = __builtin_bswap32(v);
  std::memcpy(b + a, &v, 4);
}
float LoadF(const uint8_t* b, uint32_t a) {
  const uint32_t v = Load32(b, a);
  float f;
  std::memcpy(&f, &v, 4);
  return f;
}
void StoreF(uint8_t* b, uint32_t a, float f) {
  uint32_t v;
  std::memcpy(&v, &f, 4);
  Store32(b, a, v);
}

Window WindowNamed(const std::string& name) {
  if (name == "console") return Window::kConsole;
  if (name == "full") return Window::kFull;
  if (name == "fixed") return Window::kFixed;
  if (name == "yarg") return Window::kYarg;
  return Window::kWor;
}

Config Resolve() {
  const ghwor::Settings& s = ghwor::GetSettings();
  Config c;
  c.name = s.hit_preset.Get();
  if (c.name == "casual") {  // YARG's Casual, with WoR's window
    c.window = Window::kFull;
    c.strum_ms = 60, c.no_note_ms = 30, c.hopo_ms = 80, c.front_end = true;
  } else if (c.name == "precise") {  // YARG's Precision
    c.window = Window::kYarg;
    c.max_ms = 120, c.min_ms = 40, c.early = 0.5;
    c.strum_ms = 40, c.no_note_ms = 20, c.hopo_ms = 80, c.punish = true, c.anti_ghost = true;
  } else if (c.name == "custom") {
    c.window = WindowNamed(s.hit_window.Get());
    c.max_ms = std::clamp(s.hit_window_ms.Get(), 40, 400);
    c.min_ms = std::clamp(s.hit_window_min_ms.Get(), 20, int(c.max_ms));
    c.early = std::clamp(s.hit_window_early_pct.Get(), 10, 90) / 100.0;
    c.strum_ms = std::clamp(s.strum_leniency_ms.Get(), 0, 200);
    c.no_note_ms = std::clamp(s.strum_leniency_no_note_ms.Get(), 0, 200);
    c.hopo_ms = std::clamp(s.hopo_leniency_ms.Get(), -1, 300);
    c.punish = s.strum_miss_overstrum.Get();
    c.anti_ghost = s.anti_ghosting.Get();
    c.front_end = s.infinite_front_end.Get();
  } else {
    c.name = "wor";
  }
  return c;
}

const char* WindowText(Window w) {
  switch (w) {
    case Window::kConsole: return "the console's (opens 116 ms early, a shortened side closes it sooner)";
    case Window::kWor: return "WoR's sizes around the note";
    case Window::kFull: return "WoR's whole window, never shortened";
    case Window::kFixed: return "fixed";
    case Window::kYarg: return "YARG's dynamic one";
  }
  return "";
}

// The settings, read again every few seconds (a later in-game menu may change them).
const Config& Current() {
  static Config config = Resolve();
  static uint32_t calls = 0;
  static bool logged = false;
  if (++calls % 1024 == 0) {
    Config next = Resolve();
    logged = logged && next.name == config.name && next.window == config.window && next.max_ms == config.max_ms &&
             next.min_ms == config.min_ms && next.early == config.early && next.strum_ms == config.strum_ms &&
             next.no_note_ms == config.no_note_ms && next.hopo_ms == config.hopo_ms && next.punish == config.punish &&
             next.anti_ghost == config.anti_ghost && next.front_end == config.front_end;
    config = std::move(next);
  }
  if (!logged) {
    logged = true;
    REXLOG_INFO("[hit engine] preset {}: window {}{}, strum leniency {} ms ({} ms with no note in the window){}, "
                "HOPO leniency {}, anti-ghosting {}, infinite front-end {}",
                config.name, WindowText(config.window),
                config.window == Window::kFixed || config.window == Window::kYarg
                    ? std::format(" ({} ms{}, {:.0f} % early)", config.max_ms,
                                  config.window == Window::kYarg ? std::format(" to {} ms", config.min_ms) : "",
                                  config.early * 100)
                    : "",
                config.strum_ms, config.no_note_ms, config.punish ? ", an unmatched strum is an overstrum" : "",
                config.hopo_ms < 0 ? std::string("the game's (the rest of the note's window)")
                                   : std::format("{} ms", config.hopo_ms),
                config.anti_ghost ? "on" : "off", config.front_end ? "on" : "off");
  }
  return config;
}

// The thread's own context, when the hook's r1 is it (src/imported_characters.cpp's).
PPCContext* LiveContext(const PPCRegister& r1) {
  rex::kernel::ThreadState* thread = rex::kernel::ThreadState::Get();
  PPCContext* ctx = thread ? thread->GetContext() : nullptr;
  return ctx && ctx->r1.u32 + rex::ppc::kRedZone == r1.u32 && r1.u32 > 0x80 ? ctx : nullptr;
}

// A call of the game's code from a hook (src/imported_characters.cpp's GuestCall).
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
    live_.r1.u64 = saved_.r1.u32 - 0x80;
    return function(live_, base, args...);
  }

 private:
  PPCContext& live_;
  PPCContext saved_;
};

// A note's time in the player's gem array (sub_82180BA0's reading of sub_821918C0's element 0), ms.
int32_t NoteTime(GuestCall& call, uint8_t* base, uint32_t gems, uint32_t index) {
  const uint32_t note = call(GemNote, base, gems, index);
  if (!note) return INT32_MIN;
  const uint32_t data = Load32(base, note + 8);
  return int32_t(Load32(base, note + 4) == 1 ? data : Load32(base, data));
}

// YARG's dynamic window (HitWindowSettings.Dark_Yarg_Impl with Precision's scale 1, slope 0.93, gamma 1.5) for the
// mean of the gaps to the notes either side (BaseEngine.GetAverageNoteDistance), ms.
double YargWindow(const Config& c, double distance) {
  const double gamma = std::pow(std::max(distance, 0.0) / c.max_ms, 1.5);
  const double floor = c.min_ms * 0.93;
  return std::clamp(gamma * (c.max_ms - floor) + floor, c.min_ms, c.max_ms);
}

thread_local double g_shift_ms = 0;  // taken from the reference this frame (GHWoRHitReferenceHook)

struct PlayerState {
  uint32_t object = 0;
  bool ghosted = false;   // a ghost since the head note was hit or missed
  bool forgiven = false;  // the pending strum is one a HOPO leniency forgave
};
std::array<PlayerState, 8> g_players;

PlayerState& StateFor(uint32_t object) {
  for (PlayerState& p : g_players) {
    if (p.object == object) return p;
  }
  for (PlayerState& p : g_players) {
    if (!p.object) {
      p.object = object;
      return p;
    }
  }
  g_players[0] = PlayerState{object};
  return g_players[0];
}

std::atomic<int> g_ghost_logs{0}, g_expired_logs{0}, g_no_note_logs{0};

}  // namespace

namespace ghwor::hit_engine {
bool InfiniteFrontEnd() { return Current().front_end; }
void OnHit(uint32_t player) {
  if (!player) return;
  PlayerState& p = StateFor(player);
  p.ghosted = p.forgiven = false;
}
void OnMiss(uint32_t player) { OnHit(player); }
}  // namespace ghwor::hit_engine

void GHWoRHitWindowHook(PPCRegister& r1, PPCRegister& r20, PPCRegister& r27, PPCRegister& f28, PPCRegister& f29,
                        PPCRegister& f30, PPCRegister& f31) {
  g_shift_ms = 0;
  uint8_t* base = Base();
  if (!base || !r27.u32) return;
  const Config& c = Current();
  StoreF(base, kStrumBeforeForming, float(c.strum_ms / 1000.0));
  if (c.window == Window::kConsole) return;
  const uint32_t table = Load32(base, kPlayerTable);
  const uint32_t number = Load32(base, r27.u32 + 4);
  if (!table || number < 1 || number > 8) return;
  const uint32_t info = Load32(base, table + 4 * (number - 1));
  if (!info) return;
  const double full_early = LoadF(base, info + kCheckTimeEarly);
  const double full_late = LoadF(base, info + kCheckTimeLate);
  const double speed = std::clamp(full_early / kWorCheckTimeEarly, 0.25, 4.0);
  double early = f30.f64, late = f28.f64, hammer_early = f31.f64, hammer_late = f29.f64;
  switch (c.window) {
    case Window::kWor:
      break;  // the game's sizes, placed around the note below
    case Window::kFull:
      early = full_early, late = full_late;
      hammer_early = LoadF(base, kHammerTimeEarly), hammer_late = LoadF(base, kHammerTimeLate);
      break;
    case Window::kFixed:
    case Window::kYarg: {
      double window_ms = c.max_ms;
      if (c.window == Window::kYarg) {
        PPCContext* ctx = LiveContext(r1);
        if (!ctx) return;
        GuestCall call(*ctx);
        const uint32_t gems = Load32(base, r27.u32 + 24);
        const uint32_t head = r20.u32;
        const int32_t now = NoteTime(call, base, gems, head);
        const int32_t next = NoteTime(call, base, gems, head + 1);
        const bool has_previous = int32_t(head) > int32_t(call(GemFirst, base, gems));
        const int32_t previous = has_previous ? NoteTime(call, base, gems, head - 1) : INT32_MIN;
        const double to_next = next > now ? (next - now) / 2.0 : c.max_ms / 2;
        const double from_previous = previous != INT32_MIN && previous < now ? (now - previous) / 2.0 : to_next;
        window_ms = YargWindow(c, from_previous + to_next);
      }
      early = hammer_early = window_ms * c.early * speed / 1000.0;
      late = hammer_late = window_ms * (1.0 - c.early) * speed / 1000.0;
      break;
    }
    case Window::kConsole:
      return;
  }
  f30.f64 = double(float(early));
  f28.f64 = double(float(late));
  f31.f64 = double(float(hammer_early));
  f29.f64 = double(float(hammer_late));
  g_shift_ms = (full_early - early) * 1000.0;
}

void GHWoRHitReferenceHook(PPCRegister& f29) {
  if (g_shift_ms != 0) f29.f64 = double(float(f29.f64 - g_shift_ms));
}

void GHWoRStrumExpiredHook(PPCRegister& r1, PPCRegister& r27, PPCRegister& f7, PPCRegister& f9, PPCRegister& f29) {
  if (!r27.u32 || !(f9.f64 >= 0.0 && f7.f64 < 0.0)) return;
  PlayerState& player = StateFor(r27.u32);
  if (player.forgiven) {
    player.forgiven = false;
    return;
  }
  if (!Current().punish) return;
  uint8_t* base = Base();
  PPCContext* ctx = LiveContext(r1);
  if (!base || !ctx) return;
  {
    GuestCall call(*ctx);
    call(Overstrum, base, r27.u32, 0u, 0u, 0u, f29.f64);
  }
  Store32(base, r27.u32 + kLastHit, 0);  // as the game's own overstrum (0x82181DD8)
  ghwor::gameplay::DisarmFrontEnd(r27.u32);
  ghwor::hit_engine::OnMiss(r27.u32);
  if (g_expired_logs.fetch_add(1) < 4) {
    REXLOG_INFO("[hit engine] a strum that hit nothing in its leniency made an overstrum (ghwor.strum_miss_overstrum)");
  }
}

void GHWoRGhostHook(PPCRegister& r9, PPCRegister& r26, PPCRegister& r27) {
  if (!r27.u32 || !Current().anti_ghost) return;
  const uint8_t* base = Base();
  if (!base) return;
  const uint32_t candidate = r9.u32, note = r26.u32;
  if (!candidate || (candidate & kOpen) || candidate == note) return;
  // A fret toward orange is a lower bit (green 0x10000 ... orange 0x1): a ghost is one above the last note's.
  const uint32_t last = Load32(base, r27.u32 + kLastHit) & ~kOpen;
  const uint32_t highest = candidate & (0u - candidate);
  if (last && highest >= (last & (0u - last))) return;
  StateFor(r27.u32).ghosted = true;
  if (g_ghost_logs.fetch_add(1) < 6) {
    REXLOG_INFO("[hit engine] a ghost ({:05X} for {:05X}): the note needs a strum (ghwor.anti_ghosting)", candidate,
                note);
  }
}

bool GHWoRHammerHitHook(PPCRegister& r27) {
  return r27.u32 && Current().anti_ghost && StateFor(r27.u32).ghosted;
}

bool GHWoRHammerChordHitHook(PPCRegister& r27) { return GHWoRHammerHitHook(r27); }

void GHWoRStrumForgivenHook(PPCRegister& r27) {
  if (r27.u32) StateFor(r27.u32).forgiven = true;
}

bool GHWoRStrumNoNoteHook(PPCRegister& r27, PPCRegister& f29, PPCRegister& f30) {
  const Config& c = Current();
  if (!r27.u32 || c.no_note_ms <= 0) return false;
  uint8_t* base = Base();
  if (!base) return false;
  const double until_open = f30.f64 - f29.f64;  // the head note's time - the reference (it opens at 0)
  if (until_open > c.no_note_ms) return false;
  StoreF(base, r27.u32 + kPendingStrum, float(c.no_note_ms));
  if (g_no_note_logs.fetch_add(1) < 4) {
    REXLOG_INFO("[hit engine] a strum {:.0f} ms before the note's window waits for it (no-note leniency {} ms)",
                until_open, c.no_note_ms);
  }
  return true;
}

void GHWoRHopoLeniencyHook(PPCRegister& r27) {
  const Config& c = Current();
  uint8_t* base = Base();
  if (base && r27.u32 && c.hopo_ms >= 0) StoreF(base, r27.u32 + kHopoLeniency, float(c.hopo_ms));
}
