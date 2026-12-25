// The steps of the renderer's thread with known times (rex/translate_trace.h).
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>

#include <rex/translate_trace.h>

using namespace rex::translate_trace;

namespace {
int g_failed = 0;
void Check(bool ok, const char* what) {
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
  g_failed += !ok;
}
constexpr std::uint64_t kMs = 1'000'000;
constexpr std::uint64_t kBudget = 8'341'675;

Frame Made(std::uint64_t draw, std::uint64_t wait, std::uint64_t draws) {
  Frame frame;
  frame.ns[kDraw] = draw;
  frame.ns[kWait] = wait;
  frame.counts[kDraws] = draws;
  return frame;
}
bool Has(const std::string& line, const char* text) { return line.find(text) != std::string::npos; }
}  // namespace

int main() {
  // A step inside another stops the outer one's clock.
  Recorder recorder;
  Frame frame;
  Check(!recorder.EndFrame(100 * kMs, frame), "the first frame has no beginning");
  const Step outer = recorder.Switch(kDraw, 101 * kMs);    // 1 ms of packets
  const Step inner = recorder.Switch(kUpload, 103 * kMs);  // 2 ms of the draw
  recorder.Switch(inner, 106 * kMs);                       // 3 ms of upload
  recorder.Switch(outer, 107 * kMs);                       // 1 ms more of the draw
  recorder.Switch(kWait, 108 * kMs);                       // 1 ms more of packets
  recorder.Add(kDraws, 7);
  Check(recorder.EndFrame(112 * kMs, frame), "the second frame is whole");
  Check(frame.ns[kPackets] == 2 * kMs && frame.ns[kDraw] == 3 * kMs && frame.ns[kUpload] == 3 * kMs,
        "each moment counts for one step");
  Check(frame.ns[kWait] == 4 * kMs && frame.Work() == 8 * kMs, "a wait is not work");
  Check(frame.counts[kDraws] == 7, "the draws are counted");
  recorder.EndFrame(115 * kMs, frame);
  Check(frame.ns[kWait] == 3 * kMs && frame.Work() == 0 && frame.counts[kDraws] == 0,
        "a step goes on over the end of a frame, the counts begin again");
  recorder.Switch(kDraw, 114 * kMs);
  recorder.EndFrame(116 * kMs, frame);
  Check(frame.ns[kDraw] == 1 * kMs && frame.ns[kWait] == 0, "a clock that goes back adds nothing");

  // Frames over the budget apart from the others.
  Summary summary;
  for (int i = 0; i < 3; ++i) summary.Add(Made(4 * kMs, 4 * kMs, 1000), kBudget);
  summary.Add(Made(10 * kMs, 0, 2000), kBudget);
  summary.Add(Made(12 * kMs, 1 * kMs, 3000), kBudget);
  summary.Add(Made(300 * kMs, 0, 9), kBudget);
  summary.Add(Made(6 * kMs, 200 * kMs, 1000), kBudget);
  const auto lines = summary.Lines(kBudget);
  Check(lines.size() == 4, "a line for the count, each group and the longest");
  Check(Has(lines[0], "7 frames, 2 over 8.34 ms, 1 over 100 ms"), "frames counted, a load apart");
  Check(Has(lines[1], "in time: work 4.50 ms: draw 4.50. Waits 53.00. 1000 draws"), "a long wait does not make a frame late");
  Check(Has(lines[2], "too long: work 11.00 ms: draw 11.00. Waits 0.50. 2500 draws"), "the slow frames' means");
  Check(Has(lines[3], "the longest: work 12.00 ms") && Has(lines[3], "3000 draws"), "the longest frame");
  Check(Summary().Lines(kBudget).size() == 1, "no frames: the count alone");

  // The renderer's thread only, and nothing while off.
  std::vector<std::string> out;
  Check(!EndFrame(2, out) && t_recorder == nullptr, "off: no recorder");
  { const StepScope scope(kDraw); Add(kDraws, 1); }
  g_enabled = true;
  g_budget_ns = kBudget;
  EndFrame(2, out);
  Check(t_recorder != nullptr, "on: the renderer's thread has a recorder");
  bool other = true;
  std::thread([&] { const StepScope scope(kDraw); other = t_recorder != nullptr; }).join();
  Check(!other, "another thread has none");
  { StepScope scope(kDraw); scope.Next(kTextures); Add(kDraws, 5); }
  Check(!EndFrame(2, out), "not each frame prints");
  Check(EndFrame(2, out) && Has(out[0], "2 frames"), "the second does");
  Check(!EndFrame(2, out), "and the sums begin again");
  std::printf("%d failed\n", g_failed);
  return g_failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
