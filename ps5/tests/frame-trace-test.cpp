// rex/frame_trace.h with known times. Run: ps5/tests/frame-trace-test.sh
#include <rex/frame_trace.h>

#include <cstdio>
#include <thread>

using namespace rex::frame_trace;

static int g_bad = 0;
static void Check(const char* what, bool good) {
  std::printf("%s %s\n", good ? "ok " : "BAD", what);
  g_bad += good ? 0 : 1;
}
constexpr std::uint64_t kMs = 1000000, kUs = 1000;

int main() {
  {
    Recorder recorder;
    std::uint64_t processor = 0;
    const auto read = [&] { return processor; };
    Check("the first frame has no beginning", recorder.EndFrame(100 * kMs, 7 * kMs).count == 0);
    processor = 7 * kMs;
    // 3 ms of work, then a wait of 2 ms checked three times: 0.1 ms on the processor in all, then 1 ms of work.
    processor += 3 * kMs;
    recorder.Begin(kGpu, 103 * kMs, read);
    processor += 60 * kUs;
    recorder.End(103 * kMs + 60 * kUs, read);
    recorder.Begin(kGpu, 103 * kMs + 70 * kUs, read);  // 10 us later: the same wait
    recorder.Begin(kKernel, 103 * kMs + 80 * kUs, read);  // inside it: not counted twice
    recorder.End(104 * kMs, read);
    processor += 40 * kUs;
    recorder.End(105 * kMs, read);
    processor += 1 * kMs;
    FrameTimes frame = recorder.EndFrame(107 * kMs, processor);
    Check("wall, processor", frame.count == 1 && frame.wall == 7 * kMs && frame.processor == 4 * kMs + 100 * kUs);
    Check("one wait of 2 ms with the gap in it", frame.waits[kGpu] == 2 * kMs && frame.waits[kKernel] == 0);
    Check("the checking is not work", frame.processor_in_waits == 100 * kUs && frame.Work() == 4 * kMs);
    Check("the rest is other", frame.Other() == 1 * kMs);
    // Two waits with work between them, and the jobs' checks, which never merge.
    recorder.Begin(kSwap, 108 * kMs, read);
    recorder.End(109 * kMs, read);
    recorder.Begin(kSwap, 110 * kMs, read);
    recorder.End(111 * kMs, read);
    recorder.Begin(kJobs, 112 * kMs, read);
    recorder.End(112 * kMs + 20 * kUs, read);
    recorder.Begin(kJobs, 112 * kMs + 40 * kUs, read);
    recorder.End(112 * kMs + 60 * kUs, read);
    frame = recorder.EndFrame(115 * kMs, processor);
    Check("work between two waits is not a wait", frame.waits[kSwap] == 2 * kMs && frame.waits[kJobs] == 40 * kUs);
    Check("a new frame starts empty", frame.count == 2 && frame.waits[kGpu] == 0 && frame.processor == 0);
    recorder.End(116 * kMs, read);
    Check("an end without a begin does nothing", recorder.EndFrame(117 * kMs, processor).Waited() == 0);
  }
  Check("off: no recorder and no frame", EndFrame(kMain).count == 0 && t_recorder == nullptr);
  g_enabled = true;
  std::thread([] {
    EndFrame(kRender);
    { const WaitScope wait(kKernel); std::this_thread::sleep_for(std::chrono::milliseconds(5)); }
    const FrameTimes frame = EndFrame(kRender);
    Check("on: a real wait on a named thread", frame.count == 1 && frame.waits[kKernel] >= 5 * kMs && frame.wall >= frame.waits[kKernel]);
    Check("a sleep is not work", frame.Work() < 2 * kMs);
  }).join();
  { const WaitScope wait(kKernel); }
  Check("another thread is not recorded", t_recorder == nullptr && Last()[kRender].count == 1 && Last()[kMain].count == 0);

  constexpr std::uint64_t kPeriod = 8341667;
  Song song;
  Check("no lines without a frame", song.Lines(kPeriod).empty());
  std::uint64_t count = 0;
  std::uint64_t main_count = 0;
  const auto add = [&](std::uint64_t work, std::uint64_t swap, std::uint64_t other, std::uint64_t blanks, std::uint64_t skip = 0, std::uint64_t steps = 1) {
    std::array<FrameTimes, kThreadCount> threads;
    ++count;
    FrameTimes& render = threads[kRender];
    render.count = count;
    render.wall = blanks * kPeriod;
    render.processor = work;
    render.waits[kSwap] = swap;
    render.waits[kBlank] = render.wall - work - swap - other;
    main_count += steps;
    threads[kMain] = {.count = main_count, .wall = render.wall, .processor = 5 * kMs, .waits = {}};
    threads[kTranslate] = {.count = count + skip, .wall = render.wall, .processor = 6 * kMs, .waits = {}};
    threads[kTranslate].waits[kIdle] = 1 * kMs;
    song.Add(threads, blanks, kPeriod);
  };
  for (int i = 0; i < 700; ++i) add(4 * kMs, 1 * kMs, 0, 1);
  add(4 * kMs, 6 * kMs, 0, 2);           // the swap came late
  add(9 * kMs, 1 * kMs, 0, 2);           // too much work
  add(2 * kMs, 1 * kMs, 6 * kMs, 2);     // off the processor somewhere
  add(3 * kMs, 1 * kMs, 0, 2, 1);        // ready, and still late. The renderer's count jumps
  for (int i = 0; i < 6; ++i) add(4 * kMs, 1 * kMs, 0, 1, 0, i == 2 ? 0 : i == 3 ? 2 : 1);  // one drawn again, then two at once
  const auto lines = song.Lines(kPeriod);
  for (const auto& line : lines) std::printf("    %s\n", line.c_str());
  Check("the frames in time", lines[0] == "in time, render: 706 frames, mean 8.34 ms: work 4.00 (longest 4.00), waits for blank 3.34, "
                                          "waits for swap 1.00, other 0.00. Processor time while waiting 0.00");
  Check("the late frames", lines[3].starts_with("late, render: 4 frames, mean 16.68 ms: work 4.50 (longest 9.00)"));
  Check("the reasons", lines[6] == "late frames: 3 longer than 8.34 ms themselves, 1 shorter but begun after a blank. The render thread's longest part: "
                                   "swap 1 work 2 other 1");
  Check("new frames and frames drawn again", lines[7] == "6.0 s: the render thread's frames 119.2 a second, the main thread's 119.0. "
                                                        "With a new one: 709, 4 late, render work 4.00 ms. Without: 1, 0 late, render work 4.00 ms.");
  Check("the joins are checked", lines[8] == "frame counts that did not go up by one: main 2, render 0, translate 2");
  Check("7 frames before the first late one, 4 after", lines.size() == 9 + 12 && lines[9 + 7].starts_with("around a late frame: 2 blanks") &&
                                                          lines[9 + 6].starts_with("around a late frame: 1 blanks"));
  std::printf("%s\n", g_bad ? "FAILED" : "all checks passed");
  return g_bad ? 1 : 0;
}
