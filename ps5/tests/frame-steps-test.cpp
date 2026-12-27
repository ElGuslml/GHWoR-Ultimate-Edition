// The sums of rex/frame_steps.h with known times. Run: ps5/tests/frame-steps-test.sh
#include <rex/frame_steps.h>

#include <cmath>
#include <cstdio>

using namespace rex::frame_steps;

static int g_bad = 0;
static void Check(const char* what, bool good) {
  std::printf("%s %s\n", good ? "ok " : "BAD", what);
  g_bad += good ? 0 : 1;
}

static bool Near(double a, double b) { return std::abs(a - b) < 1e-9; }
static double Of(const TracedFrame& frame, Kind kind) { return frame.kinds[static_cast<std::size_t>(kind)]; }

// gpu.xenos.trace_swap. One tick is 10 ns: 100,000 are 1 ms.
static void TraceTests() {
  Check("one frame in 61", SampleEvery(false) == 61 && SampleEvery(true) == 61);
  int even = 0, odd = 0;
  for (std::uint64_t frame = 1; frame <= 61 * 40; ++frame) {
    if (frame % SampleEvery(true) == 0) ++((frame + 1) & 1 ? odd : even);  // armed at the end of the frame before
  }
  Check("both parities in turn", even == 20 && odd == 20);
  {
    Steps steps;
    steps.Start();
    const Key convert = MemoryKey(Kind::kTextureLoad, 0x1F2A0000, 6, 1280, 720, false, true);
    const Key copy = MemoryKey(Kind::kTextureLoad, 0x1F2A0000, 6, 1280, 720, true, true);
    steps.Add({{convert, 1, 0}, {copy, 1, 0}}, {0, 200000, 300000}, 10.0);
    steps.EndFrame();
    const auto lines = steps.Lines(4);
    Check("a load by its memory, conversion and copy apart",
          lines.size() == 3 &&
              lines[1] == "1. 2.00 ms (67 %) texture load 1F2A0000, format 6, 1280x720, drawn by the game, 1.0 a frame" &&
              lines[2] ==
                  "2. 1.00 ms (33 %) texture load copy 1F2A0000, format 6, 1280x720, drawn by the game, 1.0 a frame");
  }

  const Key draw{Kind::kDraw, 0xABCD, 2560, 1440, 2, 3, true, false};
  const Key load{.kind = Kind::kTextureLoad}, transition{.kind = Kind::kSwapTransition}, gamma{.kind = Kind::kGamma},
      fxaa{.kind = Kind::kFxaa}, fallback{.kind = Kind::kFallbackDraw}, tail{.kind = Kind::kSwapTail};
  // Draw 2 ms and load 1 ms in one submission of 3.5 ms. Then load 1, transition 0.1, gamma 0.4, transition 0.1,
  // FXAA 0.8, tail 0.1 ms in one of 3 ms.
  const auto first = [&](std::uint64_t frame) {
    return TracedSubmission{frame, true, false, false, 0, 1000000, 1350000, {{draw, 3, 9}, {load, 0, 0}},
                            {1020000, 1220000, 1320000}};
  };
  const auto last = [&](std::uint64_t frame) {
    return TracedSubmission{frame, false, true, false, 0, 1400000, 1700000,
                            {{load, 0, 0}, {transition, 0, 0}, {gamma, 0, 0}, {transition, 0, 0}, {fxaa, 0, 0}, {tail, 0, 0}},
                            {1410000, 1510000, 1520000, 1560000, 1570000, 1650000, 1660000}};
  };
  Steps steps;
  steps.AddTraced(first(62), 10.0);
  Check("a frame with a submission still to come does not count", steps.traced_frames().empty());
  steps.AddTraced(last(62), 10.0);
  steps.AddTraced(first(123), 10.0);
  steps.AddTraced(last(123), 10.0);
  auto frames = steps.traced_frames();
  Check("two submissions, one frame, with its own number", frames.size() == 2 && frames[0].frame == 62 && frames[1].frame == 123);
  const TracedFrame& a = frames[0];
  Check("first and last tick, marks", a.first_tick == 1000000 && a.last_tick == 1700000 && a.marks == 8);
  Check("the spans of both submissions, not the gap between", Near(a.total, 6.5));
  Check("the split parts", Near(Of(a, Kind::kTextureLoad), 2.0) && Near(Of(a, Kind::kGamma), 0.4) &&
                               Near(Of(a, Kind::kFxaa), 0.8) && Near(Of(a, Kind::kSwapTransition), 0.2) &&
                               Near(Of(a, Kind::kSwapTail), 0.1) && Of(a, Kind::kFallbackDraw) == 0.0);
  Check("the old label holds the swap", Near(a.old_load, 3.5) && Near(a.swap_in_load, 1.5));
  Check("old and split sums agree, the rest is unmarked",
        Near(a.old_sum, 5.5) && Near(a.split_sum, 5.5) && Near(a.unmarked, 1.0));
  Check("the label before the swap", a.swap_labelled && a.before_swap == Kind::kTextureLoad);
  const auto lines = steps.Lines(1);
  for (const auto& line : lines) std::printf("    %s\n", line.c_str());
  // The same frame's marks as the old code sets them, through the old path.
  Steps old;
  for (int i = 0; i < 2; ++i) {
    old.Add({{draw, 3, 9}, {load, 0, 0}}, {1020000, 1220000, 1320000}, 10.0);
    old.Add({{load, 0, 0}}, {1410000, 1660000}, 10.0);
    old.EndFrame();
  }
  Check("on: the old report is made again", old.Lines(24)[0] == steps.Lines(24)[0] && old.Lines(24)[1] == steps.Lines(24)[1]);
  Check("off: no trace lines", old.Lines(24).size() == 3);

  // The fallback: transition 0.1 after a draw, the draw 0.3, tail 0.1.
  steps.Start();
  steps.AddTraced({184, true, true, false, 0, 0, 100000, {{draw, 1, 3}, {transition, 0, 0}, {fallback, 0, 0}, {tail, 0, 0}},
                   {10000, 30000, 40000, 70000, 80000}}, 10.0);
  frames = steps.traced_frames();
  Check("fallback draw: its own part, nothing in the loads", frames.size() == 1 && Near(Of(frames[0], Kind::kFallbackDraw), 0.3) &&
                                                                 frames[0].old_load == 0.0 && frames[0].before_swap == Kind::kDraw);
  Check("fallback draw: draw and finish in the old report",
        steps.Lines(24)[0] == "1 frames timed, 0.70 ms a frame in 2 steps: draw 0.30 finish 0.40");
  // A swap alone in its submission had no label before it.
  steps.Start();
  steps.AddTraced({184, true, true, false, 0, 0, 100000, {{transition, 0, 0}, {gamma, 0, 0}, {tail, 0, 0}},
                   {10000, 20000, 60000, 70000}}, 10.0);
  Check("no label before the swap", !steps.traced_frames()[0].swap_labelled && steps.traced_frames()[0].swap_in_load == 0.0);

  // What must not count, and never as zero.
  steps.Start();
  const auto add = [&](auto change) {
    TracedSubmission bad = last(245);
    change(bad);
    steps.AddTraced(first(245), 10.0);
    steps.AddTraced(bad, 10.0);
  };
  add([](TracedSubmission& s) { s.read_failed = true; });
  add([](TracedSubmission& s) { s.dropped = 7; });
  add([](TracedSubmission& s) { s.begin = s.end = 0; });
  add([](TracedSubmission& s) { s.ticks[2] = 5; });
  steps.AddTraced(first(306), 10.0);
  steps.AddTraced(last(306), 0.0);
  steps.AddTraced(last(367), 10.0);  // its first was never seen
  steps.CountSkipped();
  const auto counts = steps.counts();
  Check("each fault is counted", counts.read_failed == 1 && counts.dropped == 1 && counts.dropped_marks == 7 &&
                                     counts.no_span == 1 && counts.bad_ticks == 1 && counts.no_period == 1 &&
                                     counts.partial == 1 && counts.skipped == 1);
  Check("and none is a sample", steps.traced_frames().empty() && steps.Lines(1).size() == 1);
  std::printf("    %s\n", steps.Lines(1)[0].c_str());
  steps.AddTraced(first(428), 10.0);
  steps.AddTraced(last(428), 10.0);
  Check("a good frame after them counts", steps.traced_frames().size() == 1);
  steps.Start();
  Check("a new song starts empty, with the trace too", steps.Lines(5).empty() && steps.counts().partial == 0);
}

int main() {
  Steps steps;
  Check("nothing without a frame", steps.Lines(5).empty());
  const Key crowd{Kind::kDraw, 0xABCD, 2560, 1440, 2, 3, true, false};
  const Key stage{Kind::kDraw, 0x1234, 2560, 1440, 2, 5, false, true};
  const Key resolve{.kind = Kind::kResolve};
  // Two frames, 10 ns a tick. A frame: the crowd 4 ms, a resolve 1 ms, the stage 6 ms, the crowd again 3 ms in a second
  // submission.
  for (int frame = 0; frame < 2; ++frame) {
    steps.Add({{crowd, 10, 300}, {resolve, 0, 0}, {stage, 2, 5000}}, {0, 400000, 500000, 1100000}, 10.0);
    steps.Add({{crowd, 5, 150}}, {2000000, 2300000}, 10.0);
    steps.EndFrame();
  }
  const auto lines = steps.Lines(2);
  for (const auto& line : lines) std::printf("    %s\n", line.c_str());
  Check("the whole and two steps", lines.size() == 3);
  Check("the frame's time and kinds",
        lines[0] == "2 frames timed, 14.00 ms a frame in 3 steps: draw 13.00 resolve 1.00");
  Check("the longest first, both of its parts together",
        lines[1] == "1. 7.00 ms (50 %) draw 000000000000ABCD, 3 textures, 2560x1440 2x, blended, 15.0 draws, 450 vertices");
  Check("the next", lines[2] == "2. 6.00 ms (43 %) draw 0000000000001234, 5 textures, 2560x1440 2x, solid, writes depth, "
                                "2.0 draws, 5000 vertices");
  steps.Add({{stage, 1, 1}}, {500, 400}, 10.0);
  Check("a counter that goes back adds nothing", steps.Lines(1)[0].find("14.00 ms") != std::string::npos);
  steps.Start();
  Check("a new song starts empty", steps.Lines(5).empty());
  TraceTests();
  std::printf("%s\n", g_bad ? "FAILED" : "all checks passed");
  return g_bad ? 1 : 0;
}
