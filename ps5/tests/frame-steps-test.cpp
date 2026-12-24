// The sums of rex/frame_steps.h with known times. Run: ps5/tests/frame-steps-test.sh
#include <rex/frame_steps.h>

#include <cstdio>

using namespace rex::frame_steps;

static int g_bad = 0;
static void Check(const char* what, bool good) {
  std::printf("%s %s\n", good ? "ok " : "BAD", what);
  g_bad += good ? 0 : 1;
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
  std::printf("%s\n", g_bad ? "FAILED" : "all checks passed");
  return g_bad ? 1 : 0;
}
