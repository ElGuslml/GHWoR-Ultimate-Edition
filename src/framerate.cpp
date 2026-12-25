// ghwor - frame rates above 60: the emulated vertical blank at the chosen rate.
//
// No patch for a higher frame rate exists for any Guitar Hero (Xenia Canary's game patches, RPCS3's patches,
// 2026-10-25): they run at 60 on the consoles. The game's own pacing (sub_825840F0, the render thread presenting a
// frame) is all vertical blanks:
// - one frame in flight: it waits until the swap counter 0x8298C1F0 (sub_8239FDC0; the swap callback sub_8239FB98
//   adds one when a frame is shown) passes the previous frame's;
// - then the present interval, from the global 0x828590A0 (1: each frame sub_823DC808, through sub_823DD7B0 from the
//   main thread's frame, stores in it the script global 0x7C22B645, an integer 1 in the scripts): 1 = every vertical
//   blank (the vblank callback sub_8239FB20 counts them at 0x8298C1E0), 2 = every second one, 0 = immediate.
// The engine's clock is real time: the main thread measures each frame with the time base (sub_8242C450) and the
// game scales by the frame's duration in seconds. So with the SDK's emulated vblank at a higher rate
// (ui.video_mode_refresh_rate, which src/options.cpp sets from ghwor_frame_rate) the game presents at that rate
// and keeps its speed (GH Metallica, the same engine: at 120 Hz it ran at 120 FPS, 8.33 ms per frame in a song, and the
// career's first song took as long from its start to the bot's failure as at 60, 74.5 s and 75.8 s; with vsync off,
// the vblank every millisecond, about 660 FPS in the menus: the game has no cap of its own).
//
// The waits of src/thread_waits.cpp follow the vblank's rate (VblankPeriod).

#include "custom_settings.h"
#include "ingame_menu.h"
#include "framerate.h"
#include "keyboard.h"
#include "phone_page.h"
#include "player_gem_colors.h"

#include <native_x_renderer/native_x_renderer.h>
#include "settings.h"
#include "settings_menu.h"
#include "thread_places.h"
#include <rex/frame_parts.h>
#include <rex/frame_trace.h>
#include <rex/frame_steps.h>
#include <rex/logging/log_category.h>
#include <rex/ppc/call.h>
#include <rex/ppc/context.h>
#include <rex/kernel/thread_state.h>
#include <rex/kernel/title_runtime.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <ctime>
#include <iterator>
#include <mutex>
#include <thread>
#include <unordered_map>

// src/song_sync.cpp's: begin_song_after_intro (below) runs every frame with it.



// The engine keeps its vertical blanks per second in the global 0x82860438: 60, or 50 for a PAL video mode
// (sub_82403098, sub_824AD5E0; a script can set it, sub_824FFAB0). Some of its clocks count vertical blanks and
// divide by it, so they would run as many times faster as the vblank's rate is above 60 (no visible case known: the
// star and the calibration Gustavo saw run fast were the loading screen and script waits, below). Those divisions use
// the global times the vblank's rate over 60. The global itself is left alone: other code compares it with 60
// (sub_821BDFC0 takes a 50 Hz branch otherwise) or uses it as the console's 60ths for per-frame steps measured in real
// time.
namespace {

// The emulated vertical blanks per second (the SDK's vblank thread): with gpu.vsync, gpu.vblank_rate, or the video
// mode's refresh rate (ui.video_mode_refresh_rate) when it is 0; one a millisecond without. Read once a second.
double VblankRate() {
  thread_local double rate = 60.0;
  thread_local std::chrono::steady_clock::time_point read;
  const auto now = std::chrono::steady_clock::now();
  if (read == std::chrono::steady_clock::time_point{} || now - read > std::chrono::seconds(1)) {
    read = now;
    if (ghwor::SettingValue<bool>("gpu.vsync", true)) {
      const double vblank = ghwor::SettingValue<double>("gpu.vblank_rate", 0.0);
      rate = std::clamp(vblank > 0.0 ? vblank : ghwor::SettingValue<double>("ui.video_mode_refresh_rate", 60.0), 24.0,
                        1000.0);
    } else {
      rate = 1000.0;
    }
  }
  return rate;
}

// The script waits counted in game frames: "Wait N gameframe(s)" (named in 534 of the game's 9287 scripts; the script
// function Wait, sub_820EE5C0, sets type 1 through sub_8256B2A0, or type 8 through sub_8256B250), and the type 1
// waits of this game's waitonegameframe (sub_822A06A8 -> sub_820EE520, in 30 scripts) and waitgameframes
// (sub_822A66D8 -> sub_820EE548, in 1), of Yield (sub_821E19D0: 1 frame while ResetYieldInfo's flag 0x8281A784 is
// set, as GH5's; GH Van Halen's did nothing), and of the 98 scripts the game runs compiled to native code (the boot
// enables each of the list 0x1D723C11 with EnableCompiledScript; they wait through sub_820EE520 / sub_820EE548, on
// their own script, where GH5's called Wait): when each began and its count.
struct FrameWait {
  std::chrono::steady_clock::time_point start;  // when it would begin at 60 frames a second
  std::chrono::steady_clock::time_point end;    // start + frames / 60 s
};
std::mutex g_frame_waits_mutex;
std::unordered_map<uint32_t, FrameWait> g_frame_waits;  // by the wait's guest address (the script + 184)

bool HighRate() { return ghwor::GetSettings().frame_rate_fix.Get() && VblankRate() != 60.0; }

// A frame at the chosen rate: one vertical blank.
double FrameSeconds() { return 1.0 / VblankRate(); }

// The frames as they come, measured on the main thread (GHWoRMainFrameHook, once a frame): the last one and an average
// of about the last ten. A frame lasts one vertical blank only while the game keeps the chosen rate; when it falls below
// it (at 240 Hz a frame that takes 5 ms is shown for 8.3), what is counted in frames below keeps the console's time by
// these, as the game's own clock does, not by a frame of 1 / the chosen rate (GH5's c0cb7b0).
std::atomic<double> g_last_frame{0.0};     // seconds
std::atomic<double> g_average_frame{0.0};  // seconds

// The next frame's length, as far as it can be told: the recent average (a frame at the chosen rate until one is
// measured).
double FrameInterval() {
  const double average = g_average_frame.load(std::memory_order_relaxed);
  return average > 0.0 ? average : FrameSeconds();
}

// The length of the frame that just ended.
double LastFrameSeconds() {
  const double last = g_last_frame.load(std::memory_order_relaxed);
  return last > 0.0 ? last : FrameSeconds();
}

// The calling thread's processor time, in nanoseconds.
uint64_t ThreadProcessorTime() {
#ifdef _WIN32
  return 0;
#else
  timespec time{};
  clock_gettime(CLOCK_THREAD_CPUTIME_ID, &time);
  return uint64_t(time.tv_sec) * 1000000000ull + uint64_t(time.tv_nsec);
#endif
}

// A part's processor time since its last frame, for the log's [parts]. `last` is the calling thread's own.
void PublishProcessorTime(rex::frame_parts::Part part, uint64_t& last) {
  if (!rex::frame_parts::Enabled()) {
    return;
  }
  const uint64_t time = ThreadProcessorTime();
  rex::frame_parts::Publish(part, last && time > last ? time - last : 0);
  last = time;
}

// The game's vertical blanks per second scaled to the emulated rate (unchanged at 60 Hz).
void ScaleVblankRate(PPCRegister& rate) {
  if (!ghwor::GetSettings().frame_rate_fix.Get()) {
    return;
  }
  const double vblank_rate = VblankRate();
  if (vblank_rate != 60.0) {
    rate.u64 = uint64_t(int64_t(std::lround(double(int32_t(rate.u32)) * vblank_rate / 60.0)));
  }
}

// Where the two threads are (src/thread_places.h). Each gives its context and the top of its stack at its own hook; the
// thread that looks starts with the first frame. What it sees while no player's song is played (the menus, the game's own
// songs) is kept apart: LogOutside.
struct Watched {
  std::atomic<const PPCContext*> context{nullptr};
  std::atomic<uint32_t> top{0};
};
Watched g_watched[2];  // main, render
std::mutex g_places_mutex;
ghwor::thread_places::Places g_places[2];          // under g_places_mutex
ghwor::thread_places::Places g_outside_places[2];  // the same
rex::frame_trace::Song g_outside_trace;            // only the render thread

uint32_t StackWord(const uint8_t* base, uint32_t address) {
  return __builtin_bswap32(__atomic_load_n(reinterpret_cast<const uint32_t*>(base + address), __ATOMIC_RELAXED));
}

const uint8_t* StackBase() {
  rex::kernel::TitleRuntime* runtime = REX_RUNTIME();
  return runtime ? runtime->GetMembase().GetBase() : nullptr;
}

void LookForPlaces() {
  while (true) {
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
    const uint8_t* base = StackBase();
    for (size_t thread = 0; base && thread < 2; ++thread) {
      const PPCContext* context = g_watched[thread].context.load(std::memory_order_acquire);
      if (!context) {
        continue;
      }
      const uint32_t lr = uint32_t(__atomic_load_n(&context->lr, __ATOMIC_RELAXED));
      const uint32_t sp = __atomic_load_n(&context->r1.u32, __ATOMIC_RELAXED);
      const auto chain = ghwor::thread_places::Walk(lr, sp, g_watched[thread].top.load(std::memory_order_relaxed),
                                                    [&](uint32_t address) { return StackWord(base, address); });
      std::lock_guard lock(g_places_mutex);
      (ghwor::PlayingSong() ? g_places : g_outside_places)[thread].Add(chain);
    }
  }
}

void LogPlaces(const ghwor::thread_places::Places (&places)[2], size_t most, const char* where) {
  for (size_t thread = 0; thread < 2; ++thread) {
    for (const std::string& line : places[thread].Lines(thread ? "render" : "main", most)) {
      REXLOG_INFO("[places] {}{}", where, line);
    }
  }
}

// A frame while no player's song is played: a summary each 7,200 of them. By the render thread.
void TraceOutside(uint64_t took) {
  static uint64_t frames = 0;
  g_outside_trace.Add(rex::frame_trace::Last(), took, uint64_t(1e9 / VblankRate()));
  if (++frames % 7200) {
    return;
  }
  for (const std::string& line : g_outside_trace.Lines(uint64_t(1e9 / VblankRate()))) {
    if (!line.starts_with("around")) {
      REXLOG_INFO("[trace] outside a song, {}", line);
    }
  }
  g_outside_trace = {};
  ghwor::thread_places::Places places[2];
  {
    std::lock_guard lock(g_places_mutex);
    std::swap(places, g_outside_places);
  }
  LogPlaces(places, 12, "outside a song, ");
}

// By the thread itself, at its frame's end.
void WatchThisThread(size_t thread) {
  if (!rex::frame_trace::Enabled() || g_watched[thread].context.load(std::memory_order_relaxed)) {
    return;
  }
  rex::kernel::ThreadState* state = rex::kernel::ThreadState::Get();
  const PPCContext* context = state ? state->GetContext() : nullptr;
  const uint8_t* base = StackBase();
  if (!context || !base || !context->r1.u32) {
    return;
  }
  // In a hook the context's r1 stands the red zone below the function's own (src/hit_engine.cpp's LiveContext).
  g_watched[thread].top.store(
      ghwor::thread_places::Top(context->r1.u32 + uint32_t(rex::ppc::kRedZone), [&](uint32_t address) { return StackWord(base, address); }),
      std::memory_order_relaxed);
  g_watched[thread].context.store(context, std::memory_order_release);
  static std::once_flag once;
  std::call_once(once, [] { std::thread(LookForPlaces).detach(); });
}

}  // namespace

// [[midasm_hook]] 0x8242C57C (sub_8242C450, the main thread's frame, at its end: "addi r1,r1,128"; GH5's 0x82413BCC
// in sub_82413AA0). A sample is kept between a 4000th and a 20th of a second: a load that stops the main thread is not
// a frame.
void GHWoRMainFrameHook() {
  static uint64_t last_processor_time = 0;  // only the main thread
  PublishProcessorTime(rex::frame_parts::kMain, last_processor_time);
  rex::frame_trace::EndFrame(rex::frame_trace::kMain);
  WatchThisThread(0);
  rex::frame_steps::g_paused.store(!ghwor::PlayingSong(), std::memory_order_relaxed);
  static std::chrono::steady_clock::time_point last;  // only the main thread
  const auto now = std::chrono::steady_clock::now();
  if (last != std::chrono::steady_clock::time_point{}) {
    const double seconds = std::clamp(std::chrono::duration<double>(now - last).count(), 0.00025, 0.05);
    g_last_frame.store(seconds, std::memory_order_relaxed);
    const double average = g_average_frame.load(std::memory_order_relaxed);
    g_average_frame.store(average > 0.0 ? average + 0.1 * (seconds - average) : seconds, std::memory_order_relaxed);
  }
  last = now;
  // NativeXRenderer's summary line counts a song's frames apart (its D181): a player's log then measures the play.
  native_x_renderer::SetMainActivity(ghwor::PlayingSong());
  static bool playing = false;  // only the main thread
  if (ghwor::PlayingSong() != playing) {
    playing = !playing;
    if (playing) {
      ghwor::phone_page::LogStage();
      // A pause ends in the same song: its sums go on.
      if (rex::frame_parts::Enabled() && !rex::frame_steps::g_active.load(std::memory_order_relaxed)) {
        rex::frame_steps::g_steps.Start();
        rex::frame_steps::g_active.store(true, std::memory_order_relaxed);
      }
    }
  }
  ghwor::ingame_menu::OnMainFrame();
  ghwor::player_gem_colors::OnMainFrame();
  custom_settings::OnMainFrame();
  ghwor::settings_menu::OnMainFrame();
}

// The frames of a song by the vertical blanks each took, for the log: at a fixed rate a frame that misses its blank waits
// a whole one more, so the frames that took two or more are the ones the player saw twice. sub_825840F0, the render
// thread presenting a frame, waits for its blank (the present interval, 1 in this game) and then stores the blank
// count (sub_8239FDD0, the counter 0x8298C1E0) at 0x82AA1CE0; every call with an interval reaches that store once, and
// the difference from the last frame's count is the blanks this frame took. With an interval of 0 the game skips the
// store, and with the blank every millisecond (the launcher's Unlimited, or the SDK's vsync off) a blank is no display
// refresh: nothing is counted then. A line every 3,000 of a song's frames and one at its end (the music's stop).
namespace {

struct FrameBlanks {
  uint64_t frames = 0;  // the song's frames counted
  uint64_t two = 0;     // of them, those that took two blanks
  uint64_t more = 0;    // three or more
  uint64_t next_line = 3000;
};
std::mutex g_blanks_mutex;
FrameBlanks g_blanks;
// The same frames by the work of each part (rex/frame_parts.h): which one made the late frames late. The main thread's
// and the render thread's are their processor time (the main thread waits in places no hook here sees, and the jobs that
// other threads do for it are not in it), the renderer's its time less its waits, and the graphics chip's comes from timestamps (the presenter's own pass,
// the sharpening, is not in it).
rex::frame_parts::Song g_parts;  // under g_blanks_mutex
rex::frame_trace::Song g_trace;  // under g_blanks_mutex

void LogParts(const rex::frame_parts::Song& parts, const char* when) {
  if (!rex::frame_parts::Enabled()) {
    return;
  }
  REXLOG_INFO("[parts] {}, too long is over {:.1f} ms, in time: {}", when, 1000.0 / VblankRate(), parts.Text(false));
  REXLOG_INFO("[parts] {}, late: {}", when, parts.Text(true));
}

uint64_t g_last_blank = 0;  // the last frame's count (only the render thread, the hook's caller)

void LogFrameBlanks(const FrameBlanks& blanks, const char* when) {
  const uint64_t missed = blanks.two + blanks.more;
  REXLOG_INFO("[frames] {}: {} frames at {:.0f} Hz, {} took two vertical blanks and {} three or more ({:.3f} % two or "
              "more)",
              when, blanks.frames, VblankRate(), blanks.two, blanks.more,
              blanks.frames ? 100.0 * double(missed) / double(blanks.frames) : 0.0);
}

}  // namespace

// [[midasm_hook]] 0x82584304 (sub_825840F0, loc_82584300: before "std r3,7392(r29)", r3 = the blank count when this
// frame is presented). hooks/perf_measure.toml.
void GHWoRFrameBlanksHook(PPCRegister& r3) {
  const uint64_t blank = r3.u64;
  const uint64_t last = g_last_blank;
  g_last_blank = blank;
  static uint64_t last_processor_time = 0;  // only the render thread
  PublishProcessorTime(rex::frame_parts::kRender, last_processor_time);
  rex::frame_trace::EndFrame(rex::frame_trace::kRender);
  WatchThisThread(1);
  if (last == 0 || blank <= last || VblankRate() >= 1000.0) {
    return;
  }
  const uint64_t took = blank - last;
  if (!ghwor::PlayingSong()) {
    if (rex::frame_trace::Enabled()) {
      TraceOutside(took);
    }
    return;
  }
  FrameBlanks line;
  rex::frame_parts::Song parts;
  bool log = false;
  {
    std::lock_guard lock(g_blanks_mutex);
    ++g_blanks.frames;
    if (rex::frame_parts::Enabled()) {
      rex::frame_parts::Song::Times times;
      for (size_t part = 0; part < times.size(); ++part) {
        times[part] = rex::frame_parts::g_last[part].load(std::memory_order_relaxed);
      }
      g_parts.Add(times, took >= 2, uint64_t(1e9 / VblankRate()));
    }
    if (rex::frame_trace::Enabled()) {
      g_trace.Add(rex::frame_trace::Last(), took, uint64_t(1e9 / VblankRate()));
    }
    if (took == 2) {
      ++g_blanks.two;
    } else if (took > 2) {
      ++g_blanks.more;
    }
    if (g_blanks.frames >= g_blanks.next_line) {
      g_blanks.next_line += 3000;
      line = g_blanks;
      parts = g_parts;
      log = true;
    }
  }
  if (log) {
    LogFrameBlanks(line, "the song so far");
    LogParts(parts, "the song so far");
  }
}

namespace ghwor {

void FrameBlanksSongEnded() {
  FrameBlanks song;
  rex::frame_parts::Song parts;
  rex::frame_trace::Song trace;
  {
    std::lock_guard lock(g_blanks_mutex);
    song = g_blanks;
    g_blanks = {};
    parts = g_parts;
    g_parts = {};
    trace = std::move(g_trace);
    g_trace = {};
  }
  // The frames after the music's stop still have the players' updates until the results screen: the next of the three
  // hooks (SAP_Unload when the results are left) found about a fifth of a second of them and logged them as another
  // "song". A count under a second's frames is no song (local_docs/71, step 1.0).
  if (song.frames >= uint64_t(VblankRate())) {
    LogFrameBlanks(song, "the song");
    LogParts(parts, "the song");
    for (const std::string& line : trace.Lines(uint64_t(1e9 / VblankRate()))) {
      REXLOG_INFO("[trace] {}", line);
    }
    ghwor::thread_places::Places places[2];
    if (rex::frame_trace::Enabled()) {
      std::lock_guard places_lock(g_places_mutex);
      std::swap(places, g_places);
    }
    LogPlaces(places, 12, "");
    // The steps of a frame that cost the graphics chip most (rex/frame_steps.h).
    if (rex::frame_steps::g_active.exchange(false, std::memory_order_relaxed)) {
      for (const std::string& line : rex::frame_steps::g_steps.Lines(24)) {
        REXLOG_INFO("[steps] {}", line);
      }
    }
  }
}

}  // namespace ghwor

// [[midasm_hook]] 0x82629360 and 0x82629588 (sub_826291F8): before "extsw r8,r30" / "extsw r11,r30", r30 = the
// game's vertical blanks per second, which divides a clock counted in vertical blanks (the vblank counter
// sub_8239FDD0 less the clock's start and its time paused, kept by sub_82627750) into seconds, and turns seconds back
// into vertical blanks. The clock is advanced by sub_8262C0E0 for an object's virtual update (sub_824DB2E8).
void GHWoRVblankClockHook(PPCRegister& r30) { ScaleVblankRate(r30); }

// GH Van Halen also scaled the frame's time (sub_822E2A80: the frame's vertical blanks over vertical blanks per
// second). This game's (sub_823A0518) needs nothing, as GH5's: the vblank callback sub_8239FB20 keeps each vertical
// blank's interval in time base ticks, and the frame's time (+52 and +64 of the timing block 0x8298BFA8) is their sum
// in seconds (summed in the function itself; GH5's called sub_823B0668 for it).

// Script waits in game frames: sub_8256B5A0, each frame, takes one from the count at +4 of a type 1 or 8 wait and ends
// the wait in the frame after it reaches 0; its first update comes in the frame the script set the wait (the
// interpreter and the compiled scripts call it through sub_823A2178 after each step), so "Wait N gameframes" lasts N
// frames: N / 60 s on the console, half that at 120 FPS (Gustavo in GH Metallica: the calibration's beeps and targets
// ran fast; the calibration's beeps are 64 waits of 1 game frame each, 1.066 s).
// Above 60 Hz the count is held above 0 and let reach 0 in the frame before the one nearest the wait's end at 60
// frames a second, so the wait ends within half a frame of it. A wait set right as the previous one on the same script
// ended (a loop) begins at that one's end at 60 frames a second, not at the frame it was set in, so a loop keeps the
// console's pace on average whatever the frame rate (at 160 Hz a 1-frame wait can only last 12.5 or 18.75 ms).
// Measured with a temporary probe of PlaySound: the calibration's beeps every 1.066 s at 60; 0.533 s at 120 without
// this; 1.33 to 1.46 s with its first version, which ended each wait in the first frame after its end (late by up to a
// frame, and by a whole one whenever a frame came a little early).
namespace {

// The scripts that measure their own time by the frame's (below), and the name of the script a wait belongs to (+60 of
// the wait).
constexpr uint32_t kSelfTimedScripts[] = {
    0x74B936AB,  // star power's drain: current_deltatime off the meter each pass
    // button_checker: ButtonCheckerPerFrame (sub_8216A210), the player's input object (sub_821402D0 or sub_8213E688) and
    // sub_8218BF88, which takes 20 pixels * the frame's time / 0.1 s off each fret's height after a hit. Held to 60
    // passes a second the frets fell back in 266 ms at 160 FPS (measured in GH5), 100 ms every frame, as at 60.
    0x716BADDC,
    // GetFrameLength each pass:
    0xC8580B17, 0xD1260990,  // Transition_Play's timer and the events it spawns, with use_song_time = 0
    0x473164C7, 0x06913019,  // compiled; 0x473164C7's step is two frames' length measured across a waitonegameframe
    0xCF931794, 0x17D365CC, 0xEE68B834, 0x3D11F8E9, 0xA947584A,  // compiled (one file, 0xB438B63B)
    0x75DBE425,
    // GetDeltaTime each pass (GH5 runs its five of these every frame too). Left held, as in GH5: 0xCFDDF140, the jam
    // studio's arrows, which also adds 0.1 a pass to the time that speeds the scroll up (thresholds 0.2 to 5): every
    // frame it would speed up 2.67 times as soon at 160 FPS; held it scrolls at 60 / the rate of its speed.
    0xEC23DF7E, 0xE66D1DA1, 0x4E850682, 0xE20DF41E, 0x6742F67A, 0xE5C4CFDD, 0x3E4FDDAF,
};

bool SelfTimed(uint32_t script) {
  return std::find(std::begin(kSelfTimedScripts), std::end(kSelfTimedScripts), script) != std::end(kSelfTimedScripts);
}

// The camera cuts and the band's moves (GH5's 722e5c0). The game draws the stage and the crowd in one frame and the band
// in the next (IsPrimaryFrame, 0x316A336A), and two scripts align what follows to one kind of frame: 0xCAD261DF waits a
// game frame in the other kind ("if IsPrimaryFrame else Wait 1 gameframes"), 0x6506F6C8 in a primary one (GH5's
// 0xCAD261DF waited 2 or 1). The 22 scripts that call them go on in whole frames: the band's clips (Band_PlayClip,
// 0x01DE43A7: wait 2, the clip, wait 1, the finish), a musician changed and changed back a frame later, the four
// musicians changed at a time of the song (0xF1C14221, a loop on GetSongTimeMs). Each is one shot (no other loop than 0x0DA14A2E's four passes without a
// wait) or a loop testing the song's time, so running every frame does not speed them up. Held to 60 passes a second a
// wait of 1 lasted 3 frames at 160 FPS and fell in either kind: in GH5 each cut showed 1 to 5 frames with no scene, then
// the stage from a camera not yet placed (18 such runs in 8000 frames, none with this). Here the cut itself
// (0xA5BB57BB) calls neither, and Party Play at 160 FPS showed no frame without a scene with or without this (19,500
// frames each, a per-frame trace); there 0xF1C14221 polls every frame and 0xF93E0168 waits through 0xCAD261DF.
constexpr uint32_t kFrameExactScripts[] = {
    0xCAD261DF, 0x6506F6C8,
    // Their callers: of 0xCAD261DF,
    0x9A8F399F, 0xC09883B8, 0xF1C14221, 0xF93E0168,
    // and of 0x6506F6C8.
    0x0050D48F, 0x01DE43A7, 0x094DD2E1, 0x0DA14A2E, 0x309DB495, 0x3B948900, 0x44DDB52D, 0x45233C61, 0x4F4822E4,
    0x57EA03DA, 0x679800B9, 0x80E45206, 0x883F7786, 0x9AFA7534, 0x9FFB805D, 0xBF51BD3C, 0xC1CA119A, 0xE4DE9864,
};

bool FrameExact(uint32_t script) {
  return std::find(std::begin(kFrameExactScripts), std::end(kFrameExactScripts), script) !=
         std::end(kFrameExactScripts);
}

// begin_song_after_intro (src/song_sync.cpp, with ghwor_song_start_sync): a loop of "GetSongTimeMS, if time >=
// starttimeafterintro break, wait 1 gameframe" that starts the song's music in its first pass with the clock at the
// song's start. Held to 60 passes a second the music started 0 to 16.7 ms after it at any frame rate; every frame,
// within a frame (6.25 ms at 160 FPS). A poll of the clock: running it every frame does not speed anything up.
constexpr uint32_t kSongStartPoll = 0x647F97EE;

bool SongStartPoll(uint32_t script) {
  return script == kSongStartPoll && ghwor::GetSettings().song_start_sync.Get();
}

uint32_t WaitingScript(uint32_t wait) {
  rex::kernel::TitleRuntime* runtime = REX_RUNTIME();
  const uint8_t* base = runtime ? runtime->GetMembase().GetBase() : nullptr;
  if (!base) {
    return 0;
  }
  uint32_t name;
  std::memcpy(&name, base + wait + 60, 4);
  return __builtin_bswap32(name);
}

}  // namespace

// [[midasm_hook]] at the entry of sub_8256B2A0 and sub_8256B250 (setting a game-frame wait): r3 = the wait, r4 = N.
void GHWoRFrameWaitSetHook(PPCRegister& r3, PPCRegister& r4) {
  if (!HighRate()) {
    return;
  }
  // A script that measures its own time runs every frame, as the game wrote it. The star power's drain (script
  // 0x74B936AB) waits one game frame per pass and takes current_deltatime (the frame's time) off the meter each pass:
  // held to 60 passes a second it drained 60 frames' time a second, and at 160 FPS star power lasted 160 / 60 times as
  // long (Gustavo, in GH Metallica and GH Van Halen). This game has the same script (without GH5's GetFrameLength
  // band). Of its 9287 scripts 18 more wait in game frames and add or take the frame's time (GetFrameLength or
  // GetDeltaTime) each pass, timers counted by it, 7 of them compiled; 17 of them run every frame too (GH5's drummer,
  // 0x473164C7, measured across a timed wait there and needed a hook of its own; here it waits a game frame). The
  // scripts that align to a kind of frame (kFrameExactScripts) run every frame as well. The waiting script's name is at
  // +60 of its wait (+244 of the script, as in GH5; GH Van Halen's +48, +216), a compiled script's too (sub_823A4090
  // stores it either way).
  const uint32_t waiting = WaitingScript(r3.u32);
  if (SelfTimed(waiting) || FrameExact(waiting) || SongStartPoll(waiting)) {
    std::lock_guard lock(g_frame_waits_mutex);
    g_frame_waits.erase(r3.u32);
    return;
  }
  const auto now = std::chrono::steady_clock::now();
  const auto frame = std::chrono::duration<double>(FrameInterval());
  std::lock_guard lock(g_frame_waits_mutex);
  FrameWait& wait = g_frame_waits[r3.u32];
  const bool follows = wait.end != std::chrono::steady_clock::time_point{} &&
                       std::chrono::abs(std::chrono::duration<double>(now - wait.end)) <= 1.5 * frame;
  wait.start = follows ? wait.end : now;
  wait.end = wait.start + std::chrono::duration_cast<std::chrono::steady_clock::duration>(
                              std::chrono::duration<double>(double(int32_t(r4.u32)) / 60.0));
}

// [[midasm_hook]] 0x8256B5E4 (sub_8256B5A0, a game-frame wait's count above 0): before "addi r11,r11,-1" and its
// store to +4, r3 = the wait, r11 = the count. Set to 1 (it becomes 0, the wait ends next frame) once the wait's end is
// less than a frame and a half away, so that next frame is the one nearest to it; else to 2 (it stays waiting). A frame
// is the frames' recent length (FrameInterval), so the nearest frame is still chosen when the rate falls below the
// chosen one.
void GHWoRFrameWaitCountHook(PPCRegister& r3, PPCRegister& r11) {
  if (!HighRate()) {
    return;
  }
  std::chrono::steady_clock::time_point end;
  {
    std::lock_guard lock(g_frame_waits_mutex);
    auto it = g_frame_waits.find(r3.u32);
    if (it == g_frame_waits.end()) {
      return;
    }
    end = it->second.end;
  }
  static std::atomic<bool> logged{false};
  if (!logged.exchange(true)) {
    REXLOG_INFO("[frame rate] script waits in game frames last as at 60 FPS (vblank at {:.0f} Hz)", VblankRate());
  }
  const double left = std::chrono::duration<double>(end - std::chrono::steady_clock::now()).count();
  r11.u64 = left < 1.5 * FrameInterval() ? 1 : 2;
}

// Button presses polled by scripts: the script function ControllerMake (sub_824D58C8; GuitarControllerMake,
// sub_82180278, calls it; 5 of this game's scripts call it, 3 of them in a loop of 1 game frame) tests the bits of the
// buttons pressed since the previous update (+52 of a controller's input state; sub_824CD3D8 updates the four
// controllers' once a frame, +48 = held, +52 = pressed, +56 = released), so a press shows for one frame. A script whose
// game-frame waits are held (above) runs only every second frame or so at 120 Hz and missed the presses of the frames
// between (Gustavo in GH Metallica: the video calibration's strums counted only sometimes; a probe at 160: the
// calibration's script polled every 2 or 3 frames and 3 of 7 strums fell in frames between, 7 of 7 seen with this; the
// audio calibration polls the same way). Each script is given the presses of the updates since its previous run that
// it did not see, once, from the last 60th of a second and a frame (of the frames' recent length): they are added to the
// state's pressed bits while its ControllerMake runs, then the bits are put back.
// Star Power by Select (Back) is read the same way, not through ControllerMake: start_gem_scroller (script 0xEF72FEDF)
// spawns for each local player the script check_for_star_power (0xB1330633, interpreted), a loop that calls
// check_for_star_power_CFunc (sub_821E77B0) once a pass and waits 1 game frame. Its check of Select is
// sub_824D5480(pad, 0xB40D153F = 'select') at 0x821E7BE4, bit 0x100 of the pressed bits at +52, the same one-frame
// edge. That wait is held too, so at 120 FPS the script runs every second frame and about half of the presses fell in a
// frame it did not look at (the Star Power needed several presses of Select; derived from the code and a simulation of
// these hooks, 50 % of the frames looked at at 120 Hz, 42 % at 144, 25 % at 240, not measured in a run). It is given
// the skipped presses the same way while sub_821E77B0 runs, with its own record of what was patched. Tried in songs
// at 120 FPS: each press started Star Power.
namespace {

// Enough for the updates between two runs of a script held to 60 a second at up to 1000 frames a second (16); with
// 8, presses were lost above about 480 (local_docs/56).
constexpr int kKeptUpdates = 32;

struct InputUpdates {
  uint32_t state = 0;  // the input state's guest address
  uint32_t seq = 0;    // updates so far
  uint32_t pressed[kKeptUpdates] = {};
  std::chrono::steady_clock::time_point when[kKeptUpdates] = {};
};

struct ScriptPolls {
  uint32_t run_seq = 0;   // the state's update at the script's current run
  uint32_t prev_seq = 0;  // and at its previous run
  std::chrono::steady_clock::time_point last;
};

struct PatchedState {
  uint32_t state, written, original;
};

std::mutex g_input_mutex;
InputUpdates g_input[4];
std::unordered_map<uint64_t, ScriptPolls> g_script_polls;  // by script << 32 | state
thread_local PatchedState g_patched[4];
thread_local int g_patched_count = 0;
thread_local PatchedState g_star_patched[4];
thread_local int g_star_patched_count = 0;

uint8_t* GuestBase() {
  rex::kernel::TitleRuntime* runtime = REX_RUNTIME();
  return runtime ? runtime->GetMembase().GetBase() : nullptr;
}

uint32_t LoadWord(const uint8_t* base, uint32_t address) {
  uint32_t value;
  std::memcpy(&value, base + address, 4);
  return __builtin_bswap32(value);
}

void StoreWord(uint8_t* base, uint32_t address, uint32_t value) {
  value = __builtin_bswap32(value);
  std::memcpy(base + address, &value, 4);
}

}  // namespace

// [[midasm_hook]] 0x824CD5B0 (sub_824CD3D8, after the input state's held, pressed and released bits are stored):
// r30 = the state, r9 = the pressed bits.
void GHWoRInputUpdateHook(PPCRegister& r30, PPCRegister& r9) {
  if (!HighRate()) {
    return;
  }
  std::lock_guard lock(g_input_mutex);
  for (InputUpdates& input : g_input) {
    if (input.state == r30.u32 || input.state == 0) {
      input.state = r30.u32;
      const int slot = int(++input.seq % kKeptUpdates);
      input.pressed[slot] = r9.u32;
      input.when[slot] = std::chrono::steady_clock::now();
      return;
    }
  }
}

namespace {

// A script polling the pressed bits (r4 at its script function's entry) is given the presses of the updates since its
// previous run that it did not see: they are added to the states' bits at +52 and recorded in patched. Returns the bits
// given.
uint32_t GiveSkippedPresses(uint32_t script, PatchedState* patched, int& count) {
  count = 0;
  uint8_t* base = GuestBase();
  if (!HighRate() || !base) {
    return 0;
  }
  const auto now = std::chrono::steady_clock::now();
  const auto window = std::chrono::duration<double>(1.0 / 60.0 + FrameInterval());
  std::lock_guard lock(g_input_mutex);
  if (g_script_polls.size() > 256) {
    std::erase_if(g_script_polls, [&](const auto& entry) { return now - entry.second.last > std::chrono::seconds(1); });
  }
  uint32_t given = 0;
  for (const InputUpdates& input : g_input) {
    if (input.state == 0) {
      continue;
    }
    ScriptPolls& polls = g_script_polls[uint64_t(script) << 32 | input.state];
    if (polls.last == std::chrono::steady_clock::time_point{} || now - polls.last > window * 4) {
      polls.run_seq = polls.prev_seq = input.seq;  // a script new to polling: only the current update
    } else if (polls.run_seq != input.seq) {
      polls.prev_seq = polls.run_seq;
      polls.run_seq = input.seq;
    }
    polls.last = now;
    uint32_t missed = 0;
    const uint32_t kept = polls.run_seq >= kKeptUpdates ? polls.run_seq - kKeptUpdates + 1 : 1;
    for (uint32_t seq = std::max(polls.prev_seq + 1, kept); seq < polls.run_seq; ++seq) {
      const int slot = int(seq % kKeptUpdates);
      if (now - input.when[slot] <= window) {
        missed |= input.pressed[slot];
      }
    }
    const uint32_t original = LoadWord(base, input.state + 52);
    if (missed & ~original) {
      StoreWord(base, input.state + 52, original | missed);
      patched[count++] = {input.state, original | missed, original};
      given |= missed & ~original;
    }
  }
  return given;
}

// At the script function's exit: the pressed bits recorded in patched put back.
void TakeBackPresses(const PatchedState* patched, int& count) {
  uint8_t* base = GuestBase();
  for (int i = 0; i < count && base; ++i) {
    if (LoadWord(base, patched[i].state + 52) == patched[i].written) {
      StoreWord(base, patched[i].state + 52, patched[i].original);
    }
  }
  count = 0;
}

}  // namespace

// [[midasm_hook]] at the entry of sub_824D58C8 (ControllerMake): r4 = the script.
void GHWoRButtonPollHook(PPCRegister& r4) { GiveSkippedPresses(r4.u32, g_patched, g_patched_count); }

// [[midasm_hook]] 0x824D5988 (sub_824D58C8's exit, every path): the pressed bits put back.
void GHWoRButtonPollEndHook() { TakeBackPresses(g_patched, g_patched_count); }

// [[midasm_hook]] at the entry of sub_821E77B0 (check_for_star_power_CFunc): r4 = the script. Its own record, so a
// ControllerMake between its entry and its exit would not lose it.
void GHWoRStarPowerPollHook(PPCRegister& r4) {
  const uint32_t given = GiveSkippedPresses(r4.u32, g_star_patched, g_star_patched_count);
  static std::atomic<int> logged{0};
  if ((given & 0x100) && logged.fetch_add(1) < 20) {
    REXLOG_INFO("[frame rate] star power: a Back press from a frame check_for_star_power skipped was given to it");
  }
}

// [[midasm_hook]] 0x821E7DC8 and 0x821E7F10 (sub_821E77B0's two exits, addi r1,r1,1568): the pressed bits put back.
void GHWoRStarPowerPollEndHook() { TakeBackPresses(g_star_patched, g_star_patched_count); }

// The whammy on a sustain (the note hold update sub_8218ED00 -> sub_8218E9A0, run every frame for each player:
// sub_82180BA0 -> sub_82190058 -> sub_8218F988, 120 calls a second at 120 FPS): sub_82186FF8 (the whammy bar;
// sub_82186E08 for the touch strip) compares the bar's position (0 at rest to 1) with the previous frame's and, if it
// moved more than 0.03, sets a countdown at +98756 to 5 (and, new here, every frame for a bot that whammies: bot_play
// and bot_whammy, +216 and +244 of the player info); sub_8218E9A0 takes one from it each frame and, while above 0, the
// player is whammying (star power grows by the frame's time); after 5 frames in a row of whammying or not (+98760,
// +98764) it tells the held frets (sub_82177430, six lanes here, GH5's five), and a star power sustain turns blue or
// back. Above 60 Hz a frame's movement is smaller and 5 frames are shorter (Gustavo at 120 in GH Metallica: the blue
// came and went while he moved the bar). The position is compared with the one from a 60th of a second before, and
// the 5 frames are 5 / 60 s: as many frames as fit in it at the frames' recent length (FrameInterval), not at the chosen
// rate, so that they keep 5 / 60 s when the rate falls below it. The count of frames in a row is compared with 5 for
// equality, so each run of frames keeps the number it began with: one that changed as the rate moved could jump past it.
namespace {

// A 60th of a second back at up to 1000 frames a second: 17 samples (8 reached it up to about 480).
constexpr int kWhammySamples = 32;

struct WhammySamples {
  std::chrono::steady_clock::time_point when[kWhammySamples] = {};
  float position[kWhammySamples] = {};
  int next = 0;
};

std::mutex g_whammy_mutex;
std::unordered_map<uint64_t, WhammySamples> g_whammy;  // by the note hold object << 1 | axis

// The position the previous frame's is replaced by: the sample nearest a 60th of a second before (the newest at
// least that less half a frame old, if not more than a frame and a half over it); else the game's own.
void CompareWhammyOverSixtieth(int axis, uint32_t object, PPCRegister& position, PPCRegister& previous) {
  if (!HighRate()) {
    return;
  }
  const auto now = std::chrono::steady_clock::now();
  const double frame = FrameInterval();
  std::lock_guard lock(g_whammy_mutex);
  WhammySamples& samples = g_whammy[uint64_t(object) << 1 | uint64_t(axis)];
  for (int i = 1; i <= kWhammySamples; ++i) {
    const int slot = (samples.next - i) & (kWhammySamples - 1);
    const double age = std::chrono::duration<double>(now - samples.when[slot]).count();
    if (age >= 1.0 / 60.0 - 0.5 * frame) {
      if (age <= 1.0 / 60.0 + 1.5 * frame) {
        previous.f64 = samples.position[slot];
      }
      break;
    }
  }
  samples.when[samples.next] = now;
  samples.position[samples.next] = float(position.f64);
  samples.next = (samples.next + 1) & (kWhammySamples - 1);
}

// The console's frames (60ths of a second) in frames of the recent length.
int WhammyFrames(int frames) { return std::max(1, int(std::lround(frames / 60.0 / FrameInterval()))); }

// A run of frames in a row of whammying or not, by its count's guest address: the count last seen and the number of
// frames its 5 / 60 s were given when it began.
struct WhammyRun {
  int32_t last = 0;
  int frames = 0;
};
std::unordered_map<uint32_t, WhammyRun> g_whammy_runs;  // under g_whammy_mutex

int WhammyRunFrames(uint32_t count_address, int32_t count) {
  std::lock_guard lock(g_whammy_mutex);
  WhammyRun& run = g_whammy_runs[count_address];
  if (run.frames == 0 || count <= run.last) {  // the first seen, or a new run (the count went back)
    run.frames = WhammyFrames(5);
  }
  run.last = count;
  return run.frames;
}

}  // namespace

// [[midasm_hook]] 0x82187120 and 0x82187244 (sub_82186FF8) and 0x82186F94 (sub_82186E08): before "fsubs" of the
// position and the previous frame's: r31 = the note hold object (the bar's in r31 here, GH5's in r30), f30 / f0 = the
// position, f0 / f13 = the previous.
void GHWoRWhammyHook(PPCRegister& object, PPCRegister& position, PPCRegister& previous) {
  CompareWhammyOverSixtieth(0, object.u32, position, previous);
}

// [[midasm_hook]] 0x82187258 (sub_82186FF8, a controller's second axis): r31, f29 = the position, f0 = the previous.
void GHWoRWhammy2Hook(PPCRegister& object, PPCRegister& position, PPCRegister& previous) {
  CompareWhammyOverSixtieth(1, object.u32, position, previous);
}

// [[midasm_hook]] 0x82187140, 0x82187278 (r29) and 0x82186FC0 (r9): the countdown of 5 frames before it is stored (the
// first two before the threshold's "lfs f13,16216(r11)", r29 = 5 for the stores after it: the guitar's and a bot's,
// then both axes' of another controller; GH5's guitar hook was at its one store).
void GHWoRWhammyCountdownHook(PPCRegister& frames) {
  if (HighRate()) {
    frames.u64 = uint64_t(WhammyFrames(int32_t(frames.u32)));
  }
}

// [[midasm_hook]] 0x8218EB24 and 0x8218EC10 (sub_8218E9A0): before "cmpwi cr6,r11,5", r11 = the frames in a row of
// whammying or not (dead after the comparison), r30 / r10 = that count's address (+98760 / +98764 of the note hold
// object, the same registers as GH5's): 5 when they reach 5 / 60 s.
void GHWoRWhammyStateHook(PPCRegister& count_address, PPCRegister& r11) {
  if (HighRate()) {
    const int32_t count = int32_t(r11.u32);
    r11.u64 = count == WhammyRunFrames(count_address.u32, count) ? 5 : 0;
  }
}

// The loading screen (sub_825F9F70, drawn every frame while the byte 0x829C38A4 is set: sub_82432EC0 ->
// sub_824312F8) animates by the frame, not by time:
// - the spinning star (sub_825F9D10: the four vertices of the mesh at [0x82B204CC + 80] turned about their center by
//   0.175 radians times DisplayLoadingScreen's speed each frame, 10.5 a second at 60 at the speed of 1 the global
//   0x82861510 starts with; GH5's turned by a constant 0.175, GH Van Halen's 0.06);
// - the icon the script function DisplayLoadingScreen (sub_824C1280) can give it (sub_824318C0, its state at
//   0x82861540, set through sub_82431448) turns by a whole number of degrees each frame (+48, added to the angle at
//   +44; not seen);
// - in its mode 2 (not seen) a grid waves with two phases that advance by constants each frame.
// Above 60 Hz each step is scaled by the frame's length in 60ths of a second; the icon's fraction of a degree is carried
// to the next frame. The render thread draws it while the main thread loads, so each animation measures its own frames
// (sub_825F9F70 steps each once a frame); a step after more than a 10th of a second without one is a frame at the chosen
// rate (the screen shown again), and none is longer than a 20th. (Its flipbook, sub_825F9220, already runs on the time
// base.)
namespace {

enum LoadingStep { kLoadingStar, kLoadingIcon, kLoadingWave, kLoadingWave2, kLoadingSteps };

double FrameStepScale(LoadingStep step) {
  static std::chrono::steady_clock::time_point last[kLoadingSteps];  // only the render thread draws the loading screen
  const auto now = std::chrono::steady_clock::now();
  double seconds = FrameSeconds();
  if (last[step] != std::chrono::steady_clock::time_point{}) {
    const double since = std::chrono::duration<double>(now - last[step]).count();
    if (since <= 0.1) {
      seconds = std::min(since, 0.05);
    }
  }
  last[step] = now;
  return 60.0 * seconds;
}

}  // namespace

// [[midasm_hook]] 0x825F9E30 (sub_825F9D10): after "fmuls f31,f13,f12" (the speed times 0.175; GH5 loaded the
// constant, "lfd f31,-24376(r10)"), f31 = the star's turn in radians each frame.
void GHWoRLoadingStarHook(PPCRegister& f31) {
  if (HighRate()) {
    f31.f64 *= FrameStepScale(kLoadingStar);
  }
}

// [[midasm_hook]] 0x8243190C (sub_824318C0): before "add r11,r10,r11", r10 = the icon's step in degrees, r11 = its angle.
void GHWoRLoadingSpinnerHook(PPCRegister& r10) {
  if (!HighRate()) {
    return;
  }
  static double carry = 0.0;  // only the render thread draws the loading screen
  const double step = double(int32_t(r10.u32)) * FrameStepScale(kLoadingIcon) + carry;
  const double whole = std::floor(step);
  carry = step - whole;
  r10.u64 = uint64_t(int64_t(whole));
}

// [[midasm_hook]] 0x825FA198 and 0x825FA1A8 (sub_825F9F70's mode 2): before "fadds f0,f0,f29" and "fadds f0,f13,f0",
// f29 / f0 = the step each wave phase advances by.
void GHWoRLoadingWaveHook(PPCRegister& step) {
  if (HighRate()) {
    step.f64 = double(float(step.f64 * FrameStepScale(kLoadingWave)));
  }
}
void GHWoRLoadingWave2Hook(PPCRegister& step) {
  if (HighRate()) {
    step.f64 = double(float(step.f64 * FrameStepScale(kLoadingWave2)));
  }
}

// The strings' vibration, GH5's fix. This game reads the script globals once (sub_821005F0, a musician's instrument)
// and keeps them: each frame sub_82101190 fades each string's amplitude (sub_82100910: by the 0.99 of +68, the script
// global 0xB70CCCA3) and places it displaced by amplitude * sin(2 pi * 62 Hz (+76, 0xFD146572) * timer). At 60 FPS a 62 Hz
// vibration sampled 60 times a second shows as a slow wobble of 62 - 60 = 2 Hz, what the console shows; above 60 the
// real 62 Hz would show, and the 0.99 a frame fades it faster. Above 60 Hz they are kept as the frequency 60 FPS shows
// and the fade per 60th of a second. There is no script placing them here (GH5's 0x02B91F04), nor Havok (GH5's
// GH5PhysicsStepHook has nothing to change). The fade is applied where each frame uses it, by that frame's own length
// (LastFrameSeconds), not to the factor kept: a factor for a frame at the chosen rate fades slower whenever the game
// falls below it (GH5's c0cb7b0; the factor stored once, as this hook did first, could only know the chosen rate).
// [[midasm_hook]] 0x82100950 (sub_82100910, each string each frame: before "fmuls f11,f12,f0", the amplitude times the
// factor; f12 is loaded again for each string): f12 = the amplitude's factor each frame (+68).
void GHWoRStringFadeHook(PPCRegister& f12) {
  if (HighRate() && f12.f64 > 0.0) {
    f12.f64 = double(float(std::pow(f12.f64, 60.0 * LastFrameSeconds())));
  }
}

// [[midasm_hook]] 0x821008E8 (sub_821005F0: before "stfs f1,76(r30)"): f1 = Hz.
void GHWoRStringFrequencyHook(PPCRegister& f1) {
  if (HighRate()) {
    f1.f64 -= 60.0 * std::round(f1.f64 / 60.0);
  }
}
