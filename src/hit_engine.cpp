// ghwor - how the game judges a guitar's or bass's notes, by preset (docs/technical/hit-engine.md, local_docs/153, 154): Default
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
//   early side lacks of check_time_early, so the window is [note - early, note + late] (a hammer's too).
// - The window's centre (ghwor.hit_window_centered, off; any preset). The game draws a note at the clock + time_gem_offset
//   and judges it at the clock + time_input_offset (the calibration added to both), 16 ms later on the Xbox 360's
//   values: the window's centre comes 16 ms after the note crosses the buttons. On, the reference is moved by the two's
//   difference, so a note is judged where it is drawn (the video calibration, which moves only the drawing, left out).
// - Strum leniency: a strum with a note in the window waits strum_before_forming (34 ms, cached at 0x828B1FD8) for its
//   frets. With no note in the window the game makes it an overstrum at once (0x82181FF4); with a "no note" leniency it
//   waits that long for the note to enter (half the strum leniency, as in YARG's presets). A strum that waited and hit nothing is no overstrum in the game; with
//   ghwor.strum_miss_overstrum it is (GHWoRStrumExpiredHook, the game's own overstrum, sub_821887D0).
// - HOPO leniency. The game's (+0x180D4, ms, stored at 0x821821B0): after a note hit without a strum, for what is left
//   of that note's window or until the next note enters it, a strum starts no strum leniency (0x82181408) and its
//   frets leave the HOPO's pattern out (0x82181320), and with no note in the window a strum of the HOPO's frets is no
//   overstrum (0x82181D98). Always kept: its cap keeps a strummed note of the same frets right after the HOPO
//   hittable (replacing it with a flat 80 ms made such notes missed, local_docs/157). A preset's HOPO leniency adds
//   YARG's: the first strum within that time of the later of the hit and the note's own time (a HOPO hit early by the
//   infinite front-end keeps it all) is never an overstrum: not when its wait for frets ends (GHWoRStrumExpiredHook),
//   not with no note in the window (0x82181FF4, 0x82181D98), not when a note leaves the window while it waits
//   (OnMiss), and a strum inside its wait is no double strum (0x821813B4). Unlike YARG's it keeps its strum leniency,
//   so it still hits a note whose frets come, or which enters the window, inside it: cutting that wait (YARG's) made
//   the bot miss strummed notes it strummed just before their window opened.
// - HOPO and tap chords (YARG's rules, in every preset but Default; src/clonehero_notes.cpp has
//   the hooks, which read the notes). The game hits a HOPO chord by a strum only in the strum's own frame and with its
//   exact frets: a chord completed 6 ms after the strum was missed. A strum waiting for its frets hits one now, and a
//   fret lower than the chord's may stay down (ChordHeld), also while the chord is held.
// - A strum that skips notes. The game gives a strum to any note in the window its frets match, and the ones before it
//   are missed at once (0x82181B54). With a window as wide as Casual's two close notes are in it together: a strum 10 ms
//   before a blue with the last yellow still held went to the next yellow, 114 ms away, and the blue was missed. While
//   the streak is alive such a strum now passes the note by unless it came nearer to it than to the first note not hit
//   (StrumPassesBy): it goes on waiting for the first one's frets. YARG's rule is the first note only; nearer keeps
//   a strum meant for the second note after a first one left out. Every preset but Default.
// - Anti-ghosting (YARG's CheckForGhostInput): a fret pressed in this frame that takes the highest fret held above the
//   last frame's, while the first note in the window is a HOPO or tap none of whose frets is held, keeps that note
//   from being hit without a strum until it is hit or missed. Never the chart's first note, never a fret let go, never a
//   fret pressed with none held. The
//   game only counts such candidates (allowable_hammer_on_fails is read and dropped).
// - The infinite front-end is src/gameplay.cpp's, its value from the preset. With it a note is hit without a strum
//   only as the first note in the window (YARG's rule), unless the streak is broken: the game lets a hammer-on hit a
//   later note and counts the ones before it missed (0x82181B54), which the front-end's made-up fret changes turned
//   from a rare frame into every frame.

#include "hit_engine.h"

#include "guest_qb.h"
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
#include <bit>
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
constexpr double kWorWindowMs = 216;      // the game's window when no gap shortens it: 116 ms before, 100 after
constexpr float kWorCheckTimeEarly = 0.116f;  // guitar_tweaks.qb's check_time_early
constexpr uint32_t kLastHit = 0x180C8;        // the player's last hit pattern, 0 after a miss
constexpr uint32_t kPendingStrum = 0x180CC;   // ms left of a strum waiting for its frets, < 0 none
constexpr uint32_t kFrets = 0x11111;  // green 0x10000, red 0x1000, yellow 0x100, blue 0x10, orange 0x1 (no open note)

// The highest fret of a pattern (toward orange: the lowest bit), 0 for none.
uint32_t HighestFret(uint32_t frets) { return frets & (0u - frets); }

enum class Window { kWor, kFull, kFixed, kYarg };
constexpr uint32_t kHeadNote = 0x180F0;      // the first note of the chart still in the window, hit or not
constexpr uint32_t kHitNotes = 0x20B38;      // the notes hit last (16 of them), those still in the window among them
constexpr uint32_t kReferenceOffset = 0x180E8;  // what the reference adds to the clock: check_time_early + the lags, ms
constexpr uint32_t kHopoLeniency = 0x180D4;   // ms left of the game's own HOPO leniency, < 0 none

struct Config {
  Window window = Window::kWor;
  double max_ms = 140, min_ms = 40;  // kFixed / kYarg: the whole window, half of it before the note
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
    c.max_ms = 120, c.min_ms = 40;
    c.strum_ms = 40, c.no_note_ms = 20, c.hopo_ms = 80, c.punish = true, c.anti_ghost = true;
  } else if (c.name == "custom") {
    c.window = WindowNamed(s.hit_window.Get());
    c.max_ms = std::clamp(s.hit_window_ms.Get(), 40, 400);
    c.min_ms = std::clamp(s.hit_window_min_ms.Get(), 20, int(c.max_ms));
    // 216 ms is the game's whole window, Casual's: its own 116 before the note and 100 after.
    if (c.window == Window::kFixed && c.max_ms == kWorWindowMs) c.window = Window::kFull;
    c.strum_ms = std::clamp(s.strum_leniency_ms.Get(), 0, 200);
    c.no_note_ms = c.strum_ms / 2, c.hopo_ms = 80;  // as in each of YARG's presets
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
             next.min_ms == config.min_ms && next.strum_ms == config.strum_ms &&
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
                    ? std::format(" ({} ms{})", config.max_ms,
                                  config.window == Window::kYarg ? std::format(" to {} ms", config.min_ms) : "")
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

thread_local double g_centre_ms = 0;  // added to the reference this frame (CentreShift)
thread_local double g_shift_ms = 0;  // taken from the reference this frame (GHWoRHitReferenceHook)
// The reference's lead over the player's time this frame: a note is on the beat at reference = its time + this, ms.
thread_local double g_lead_ms = kWorCheckTimeEarly * 1000.0;
// The player's time this frame, in the notes' time (the reference less its lead), ms.
thread_local double g_player_ms = 0;

struct PlayerState {
  uint32_t object = 0;
  bool ghosted = false;       // a ghost since the head note was hit or missed
  bool raised = false;        // this frame a fret press took the highest fret held above the last frame's
  uint32_t held = 0;          // this frame's frets
  bool hopo_strum = false;    // a hit without a strum since the last strum: the HOPO leniency may take one
  bool strum_eaten = false;   // the last strum, and its wait for frets, were the HOPO leniency's
  double strum_ms = 0;        // the player's time at the last strum
  double hopo_until = 0;      // the player's time (ms) the preset's HOPO leniency lasts to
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

// Each player's window as it is drawn (src/hit_window_band.cpp); early = 0 before the first.
std::array<ghwor::hit_engine::ShownWindow, 8> g_shown;

std::atomic<int> g_passed_logs{0};
std::atomic<int> g_ghost_logs{0}, g_expired_logs{0}, g_no_note_logs{0}, g_eaten_logs{0}, g_skip_logs{0};

// How much earlier the notes are judged with ghwor.hit_window_centered, ms: what the game judges them after drawing them.
double CentreShift(const uint8_t* base) {
  if (!ghwor::GetSettings().hit_window_centered.Get()) return 0;
  static const uint32_t kGem = guest_qb::QbKey("time_gem_offset"), kInput = guest_qb::QbKey("time_input_offset");
  const auto number = [&](uint32_t key) {
    const uint32_t node = guest_qb::GlobalNode(base, key);
    if (!node) return 0.0;
    if (base[node + 2] == guest_qb::kTypeFloat) return double(LoadF(base, node + 12));
    return base[node + 2] == guest_qb::kTypeInteger ? double(int32_t(Load32(base, node + 12))) : 0.0;
  };
  const double shift = std::clamp(number(kGem) - number(kInput), -100.0, 100.0);
  static std::atomic<bool> logged{false};
  if (!logged.exchange(true)) {
    REXLOG_INFO("[hit engine] the window centered on the buttons: the notes judged {:.0f} ms earlier than the game's "
                "(ghwor.hit_window_centered)", shift);
  }
  return shift;
}

// A strum with no note in the window, about to be an overstrum: true = it waits for the head note (note_ms), which
// enters the window within the "no note" leniency.
bool WaitForNote(uint32_t player, double reference_ms, double note_ms) {
  const Config& c = Current();
  uint8_t* base = Base();
  if (c.no_note_ms <= 0 || !base) return false;
  const double until_open = note_ms - reference_ms;  // a note opens as the reference reaches its time
  if (until_open > c.no_note_ms) return false;
  StoreF(base, player + kPendingStrum, float(c.no_note_ms));
  if (g_no_note_logs.fetch_add(1) < 4) {
    REXLOG_INFO("[hit engine] a strum {:.0f} ms before the note's window waits for it (no-note leniency {} ms)",
                until_open, c.no_note_ms);
  }
  return true;
}

}  // namespace

namespace ghwor::hit_engine {

bool InfiniteFrontEnd() { return Current().front_end; }

const ShownWindow* WindowOf(uint32_t player) {
  return player >= 1 && player <= g_shown.size() && g_shown[player - 1].early > 0 ? &g_shown[player - 1] : nullptr;
}

bool YargRules() {
  const Config& c = Current();
  return c.name != "wor";
}

uint32_t ChordHeld(uint32_t held, uint32_t chord) {
  const uint32_t frets = chord & kFrets;
  if ((frets & (frets - 1)) == 0 || !YargRules()) return held;
  // Green is the highest bit: the frets lower than the chord's lowest one are the bits above its highest.
  return (held & ((std::bit_floor(frets) << 1) - 1)) == chord ? chord : held;
}

void OnInputFrame(uint32_t player, uint32_t held, uint32_t last, bool strum) {
  uint8_t* base = Base();
  if (!base || !player) return;
  PlayerState& p = StateFor(player);
  const uint32_t now = held & kFrets, before = last & kFrets;
  p.held = now;
  // YARG's hammer-on: the highest fret held above the one before. With nothing held before there is none: its mask
  // then holds the open note, above every fret, so a fret put down from an empty neck is never a ghost (local_docs/160).
  p.raised = before != 0 && (now & ~before) != 0 && HighestFret(now) < HighestFret(before);
  if (!strum) return;
  p.strum_ms = g_player_ms;
  const Config& c = Current();
  const bool eaten = c.hopo_ms >= 0 && p.hopo_strum && g_player_ms <= p.hopo_until;
  p.hopo_strum = false;  // YARG: a HOPO leniency takes one strum
  p.strum_eaten = eaten;
  if (eaten && g_eaten_logs.fetch_add(1) < 4) {
    REXLOG_INFO("[hit engine] a strum {:.0f} ms before the HOPO leniency's end: no overstrum ({} ms)",
                p.hopo_until - g_player_ms, c.hopo_ms);
  }
}

void OnHit(uint32_t player, bool fretted, double note_ms, double reference_ms) {
  if (!player) return;
  PlayerState& p = StateFor(player);
  p.ghosted = false;
  p.strum_eaten = false;
  if (fretted) {
    p.hopo_strum = true;
    p.hopo_until = std::max(reference_ms - g_lead_ms, note_ms) + Current().hopo_ms;
  }
}

void OnMiss(uint32_t player) {
  if (!player) return;
  PlayerState& p = StateFor(player);
  p.ghosted = false;
  // A note leaving the window while the HOPO leniency's strum waits for its frets: no overstrum for that strum (the
  // game's, 0x82180EDC, reads the wait next).
  if (p.strum_eaten) {
    if (uint8_t* base = Base()) StoreF(base, player + kPendingStrum, -1.0f);
    p.strum_eaten = false;
  }
}

}  // namespace ghwor::hit_engine

void GHWoRHitWindowHook(PPCRegister& r1, PPCRegister& r20, PPCRegister& r27, PPCRegister& f28, PPCRegister& f29,
                        PPCRegister& f30, PPCRegister& f31) {
  g_shift_ms = 0;
  g_centre_ms = 0;
  g_lead_ms = kWorCheckTimeEarly * 1000.0;
  uint8_t* base = Base();
  if (!base || !r27.u32) return;
  const Config& c = Current();
  StoreF(base, kStrumBeforeForming, float(c.strum_ms / 1000.0));
  const uint32_t table = Load32(base, kPlayerTable);
  const uint32_t number = Load32(base, r27.u32 + 4);
  if (!table || number < 1 || number > 8) return;
  const uint32_t info = Load32(base, table + 4 * (number - 1));
  if (!info) return;
  const double full_early = LoadF(base, info + kCheckTimeEarly);
  const double full_late = LoadF(base, info + kCheckTimeLate);
  g_lead_ms = full_early * 1000.0;  // the reference = the player's time + check_time_early + the lag offsets
  ghwor::hit_engine::ShownWindow& shown = g_shown[number - 1];
  g_centre_ms = CentreShift(base);
  shown.input_offset = LoadF(base, r27.u32 + kReferenceOffset) - full_early * 1000.0 + g_centre_ms;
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
      early = hammer_early = window_ms / 2 * speed / 1000.0;
      late = hammer_late = window_ms / 2 * speed / 1000.0;
      break;
    }
  }
  f30.f64 = double(float(early));
  f28.f64 = double(float(late));
  f31.f64 = double(float(hammer_early));
  f29.f64 = double(float(hammer_late));
  g_shift_ms = (full_early - early) * 1000.0;
  g_lead_ms = early * 1000.0;
  shown.early = early * 1000.0;
  shown.late = late * 1000.0;
}

void GHWoRHitReferenceHook(PPCRegister& f29) {
  if (g_shift_ms != 0 || g_centre_ms != 0) f29.f64 = double(float(f29.f64 - g_shift_ms + g_centre_ms));
  g_player_ms = f29.f64 - g_lead_ms;
}

void GHWoRStrumExpiredHook(PPCRegister& r1, PPCRegister& r27, PPCRegister& f7, PPCRegister& f9, PPCRegister& f29) {
  if (!r27.u32 || !(f9.f64 >= 0.0 && f7.f64 < 0.0)) return;
  PlayerState& player = StateFor(r27.u32);
  if (player.strum_eaten) {  // the HOPO leniency's strum
    player.strum_eaten = false;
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

// [[midasm_hook]] 0x82181A70: a hammer candidate that is not the pattern (r26) of the note r23 of the window, r20 notes
// before it not hit; r27 the player.
void GHWoRGhostHook(PPCRegister& r1, PPCRegister& r20, PPCRegister& r23, PPCRegister& r26, PPCRegister& r27) {
  if (!r27.u32 || r20.u32 != 0 || !Current().anti_ghost) return;  // YARG judges the first note in the window only
  PlayerState& p = StateFor(r27.u32);
  const uint32_t note = r26.u32;
  if (p.ghosted || !p.raised || (p.held & note) != 0) return;
  uint8_t* base = Base();
  PPCContext* ctx = LiveContext(r1);
  if (!base || !ctx) return;
  {
    GuestCall call(*ctx);
    const uint32_t gems = Load32(base, r27.u32 + 24);
    if (int32_t(r23.u32) <= int32_t(call(GemFirst, base, gems))) return;  // the chart's first note: nothing before
  }
  p.ghosted = true;
  if (g_ghost_logs.fetch_add(1) < 6) {
    REXLOG_INFO("[hit engine] a ghost ({:05X} pressed for {:05X}): the note needs a strum (ghwor.anti_ghosting)",
                p.held, note);
  }
}

// [[midasm_hook]] 0x82181A90 / 0x82181AAC: a note about to be hit without a strum, r20 notes before it in the window
// not hit. True = not hit.
bool RefuseFrettedHit(PPCRegister& r20, PPCRegister& r27) {
  if (!r27.u32) return false;
  const Config& c = Current();
  if (c.anti_ghost && StateFor(r27.u32).ghosted) return true;
  // The infinite front-end: YARG's first note in the window, unless the streak is broken (the last hit is 0 after a
  // miss or an overstrum: catching up in a tap run).
  if (c.front_end && r20.u32 != 0) {
    const uint8_t* base = Base();
    if (base && Load32(base, r27.u32 + kLastHit) != 0) {
      if (g_skip_logs.fetch_add(1) < 4) {
        REXLOG_INFO("[hit engine] frets held for a later note: it waits for the {} before it (infinite front-end)",
                    r20.u32 == 1 ? std::string("note") : std::format("{} notes", r20.u32));
      }
      return true;
    }
  }
  return false;
}

// A strum about to hit the note r23 (f30 its time, ms) with r20 notes before it in the window not hit; r27 the player.
// True = the strum passes it by.
bool StrumPassesBy(PPCRegister& r1, PPCRegister& r20, PPCRegister& r23, PPCRegister& r27, PPCRegister& f30) {
  if (int32_t(r20.u32) <= 0 || !r27.u32 || !ghwor::hit_engine::YargRules()) return false;
  uint8_t* base = Base();
  PPCContext* ctx = LiveContext(r1);
  if (!base || !ctx || Load32(base, r27.u32 + kLastHit) == 0) return false;  // the streak broken: as the game does
  // The first note of the window not hit.
  uint32_t first = Load32(base, r27.u32 + kHeadNote);
  const auto hit = [&](uint32_t index) {
    for (uint32_t i = 0; i < 16; ++i) {
      if (Load32(base, r27.u32 + kHitNotes + 4 * i) == index) return true;
    }
    return false;
  };
  while (first < r23.u32 && hit(first)) ++first;
  if (first >= r23.u32) return false;
  int32_t first_ms;
  {
    GuestCall call(*ctx);
    first_ms = NoteTime(call, base, Load32(base, r27.u32 + 24), first);
  }
  if (first_ms == INT32_MIN) return false;
  const double strum = StateFor(r27.u32).strum_ms;
  if (std::abs(strum - f30.f64) < std::abs(strum - first_ms)) return false;
  if (g_passed_logs.fetch_add(1) < 4) {
    REXLOG_INFO("[hit engine] a strum {:+.0f} ms from the first note and {:+.0f} from a later one its frets match: it waits "
                "for the first one's", strum - first_ms, strum - f30.f64);
  }
  return true;
}

// [[midasm_hook]] 0x82181C78: a note of the window tested, r22 = 1 when a strum matched it (a single note; the hit
// follows), and no hit without a strum. A strum that passes it by leaves r22 = 0: the loop goes on.
void GHWoRStrumSkipHook(PPCRegister& r1, PPCRegister& r20, PPCRegister& r22, PPCRegister& r23, PPCRegister& r27,
                        PPCRegister& f30) {
  if (r22.u32 == 1 && StrumPassesBy(r1, r20, r23, r27, f30)) r22.u64 = 0;
}

// [[midasm_hook]] 0x82181AB0: a chord hit by a strum (r17 = 0), or any note without one (r17 = 1, from 0x82181AAC).
// True = the strum passes it by (0x82181C78).
bool GHWoRStrumSkipChordHook(PPCRegister& r1, PPCRegister& r17, PPCRegister& r20, PPCRegister& r23, PPCRegister& r27,
                             PPCRegister& f30) {
  return r17.u32 == 0 && StrumPassesBy(r1, r20, r23, r27, f30);
}

bool GHWoRHammerHitHook(PPCRegister& r20, PPCRegister& r27) { return RefuseFrettedHit(r20, r27); }

bool GHWoRHammerChordHitHook(PPCRegister& r20, PPCRegister& r27) { return RefuseFrettedHit(r20, r27); }

bool GHWoRStrumNoNoteHook(PPCRegister& r27, PPCRegister& f29, PPCRegister& f30) {
  if (!r27.u32) return false;
  if (StateFor(r27.u32).strum_eaten) return true;  // the HOPO leniency's strum: no overstrum
  return WaitForNote(r27.u32, f29.f64, f30.f64);
}

// [[midasm_hook]] 0x82181D98: a strum of the last HOPO's frets with no note in the window, the game's HOPO leniency
// next (an overstrum once it is over). True = the preset's HOPO leniency took the strum, or the strum waits for the
// note about to enter the window, as any other (GHWoRStrumNoNoteHook): no overstrum.
bool GHWoRStrumHopoFretsHook(PPCRegister& r27, PPCRegister& f29, PPCRegister& f30) {
  if (!r27.u32) return false;
  if (StateFor(r27.u32).strum_eaten) return true;
  const uint8_t* base = Base();
  if (!base || LoadF(base, r27.u32 + kHopoLeniency) >= 0.0f) return false;  // the game's own: no overstrum
  return WaitForNote(r27.u32, f29.f64, f30.f64);
}

// [[midasm_hook]] 0x821813B4: a strum while the last one still waits for its frets: the game misses the first note in
// the window (disallow_tolerance_strums). True = that wait was the HOPO leniency's strum: no double strum.
bool GHWoRDoubleStrumHook(PPCRegister& r27) { return r27.u32 && StateFor(r27.u32).strum_eaten; }
