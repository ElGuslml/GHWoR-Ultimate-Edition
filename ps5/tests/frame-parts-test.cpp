// The statistics of rex/frame_parts.h with known times. Run: ps5/tests/frame-parts-test.sh
#include <rex/frame_parts.h>

#include <cmath>
#include <cstdio>

using namespace rex::frame_parts;

static int g_bad = 0;
static void Check(const char* what, double got, double want, double slack = 0.0) {
  const bool good = std::fabs(got - want) <= slack;
  std::printf("%s %s: %.4f (expected %.4f)\n", good ? "ok " : "BAD", what, got, want);
  g_bad += good ? 0 : 1;
}

int main() {
  constexpr std::uint64_t ms = 1000000;
  WorkClock work;
  Check("first frame", double(work.EndFrame(100 * ms)), 0);
  work.AddWait(4 * ms);
  work.AddWait(3 * ms);
  Check("16 ms less 7 ms of waits", double(work.EndFrame(116 * ms)) / ms, 9);
  Check("the waits start again", double(work.EndFrame(126 * ms)) / ms, 10);
  work.AddWait(50 * ms);
  Check("waits longer than the frame", double(work.EndFrame(136 * ms)), 0);

  // 100 MHz: 10 ns a tick. Two submissions a frame, 5 ms and 6 ms, the second's first timestamp 2 ms too early.
  GraphicsClock graphics;
  std::uint64_t got = 0, frames = 0, wrong = 0;
  for (std::uint64_t frame = 1; frame <= 600; ++frame) {
    const std::uint64_t start = 5000000 + frame * 1600000;  // ticks
    const std::uint64_t now = (1000 + frame * 16) * ms;
    std::uint64_t ns = 0;
    if (graphics.Add(frame, start, start + 500000, now + 5 * ms, ns)) {
      ++frames;
      got = ns;
      wrong += std::llabs(static_cast<long long>(ns) - static_cast<long long>(11 * ms)) > 20000 ? 1 : 0;
    }
    graphics.Add(frame, start + 300000, start + 1100000, now + 11 * ms, ns);
  }
  Check("a tick in ns", graphics.period(), 10, 0.01);
  Check("a frame's graphics time in ms", double(got) / ms, 11, 0.02);
  Check("frames with a wrong time", double(wrong), 0);
  Check("frames before the tick is known", double(600 - frames), 126, 2);
  std::uint64_t ns = 0;
  Check("a counter that goes back", graphics.Add(601, 5, 6, 99999 * ms, ns), 0);

  // 1,000 frames: every 100th late, its graphics time 20 ms one frame later (the parts are not in step); one late
  // frame has no part too long.
  Song song;
  for (int i = 0; i < 1000; ++i) {
    const bool late = i % 100 == 50;
    const bool after = i % 100 == 51 && i != 951;
    song.Add({8 * ms, 5 * ms, 9 * ms, after ? 20 * ms : 12 * ms}, late, 16666667);
  }
  Check("late frames", double(song.frames(true)), 10);
  Check("all frames less the first and the last two", double(song.frames(true) + song.frames(false)), 997);
  Check("late: graphics too long", double(song.over(true, kGraphics)), 9);
  Check("late: main too long", double(song.over(true, kMain)), 0);
  Check("late: no part too long", double(song.none_over(true)), 1);
  Check("late: average graphics", song.average_ms(true, kGraphics), (9 * 20 + 12) / 10.0, 0.001);
  Check("late: average main", song.average_ms(true, kMain), 8, 0.001);
  std::printf("in time: %s\nlate: %s\n", song.Text(false).c_str(), song.Text(true).c_str());
  std::printf("%s\n", g_bad ? "FAILED" : "all checks passed");
  return g_bad ? 1 : 0;
}
