// The queue that hands command buffers to the console (src/ps5/submit_queue.h), with a console made here.
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>

#include "submit_queue.h"

using namespace std::chrono_literals;

namespace {
int g_failed = 0;
void Check(bool ok, const char* what) {
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
  g_failed += !ok;
}
struct Work {
  int number;
};
using Queue = ghwor::ps5::SubmitQueue<Work, 4>;
bool Has(const std::string& line, const char* text) { return line.find(text) != std::string::npos; }
double Ms(auto&& call) {
  const auto start = std::chrono::steady_clock::now();
  call();
  return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
}
}  // namespace

int main() {
  const auto quiet = [](const std::string&) {};
  {
    std::vector<int> seen;  // only the queue's thread writes, read after it ended
    std::thread::id caller = std::this_thread::get_id(), worker;
    {
      Queue queue(true, [&](Work& w) { worker = std::this_thread::get_id(); seen.push_back(w.number); return 0; },
                  [] { return 0; }, quiet);
      for (int i = 0; i < 20000; ++i) {
        Work work{i};
        queue.Push(work);
        work.number = -1;  // the driver's description lives on its stack
      }
    }
    bool order = seen.size() == 20000;
    for (size_t i = 0; order && i < seen.size(); ++i) order = seen[i] == int(i);
    Check(order, "20,000 submissions arrive once each, in order, also those left at the end");
    Check(worker != caller, "on another thread");
  }
  {
    std::atomic<bool> open{false};
    std::atomic<int> done{0};
    Queue queue(true, [&](Work&) { while (!open) std::this_thread::sleep_for(1ms); ++done; return 0; },
                [] { return 0; }, quiet);
    const double ms = Ms([&] { for (int i = 0; i < 4; ++i) queue.Push({i}); });
    Check(ms < 50 && done == 0, "a console that blocks does not hold the caller");
    std::atomic<bool> fifth{false};
    std::thread caller([&] { queue.Push({4}); fifth = true; });
    std::this_thread::sleep_for(50ms);
    Check(!fifth, "a full queue holds the caller");
    open = true;
    caller.join();
    Check(fifth, "and lets it go on when there is room");
  }
  {
    std::atomic<int> done{0};
    int at_suspend = -1;
    Queue queue(true, [&](Work&) { std::this_thread::sleep_for(5ms); ++done; return 0; },
                [&] { at_suspend = done; return 7; }, quiet);
    for (int i = 0; i < 3; ++i) queue.Push({i});
    Check(queue.SuspendPoint() == 7 && at_suspend == 3, "a suspend point comes after the submissions before it");
  }
  {
    // As in the driver: one thread submits, another makes suspend points.
    std::atomic<int> pushed{0}, done{0};
    std::atomic<bool> early{false}, stop{false};
    Queue queue(true, [&](Work&) { ++done; return 0; }, [] { return 0; }, quiet);
    std::thread kick([&] {
      while (!stop) {
        const int before = pushed;
        queue.SuspendPoint();
        if (done < before) early = true;
      }
    });
    for (int i = 0; i < 5000; ++i) { queue.Push({i}); ++pushed; }
    stop = true;
    kick.join();
    Check(!early, "also with both threads at work");
  }
  {
    std::atomic<int> calls{0};
    Queue queue(true, [&](Work& w) { ++calls; return w.number == 1 ? int32_t(0x80000001) : 0; }, [] { return 0; }, quiet);
    queue.Push({0});
    queue.Push({1});
    queue.SuspendPoint();
    Check(queue.Push({2}) == int32_t(0x80000001) && calls == 2, "an error reaches the next submission, which is not made");
    Check(Ms([&] { queue.SuspendPoint(); }) < 1000, "and nothing waits for ever after it");
  }
  {
    // The last submission fails: nothing comes after it that could get the error.
    std::atomic<int> told{0};
    Queue queue(true, [](Work& w) { return w.number == 1 ? int32_t(0x80000001) : 0; }, [] { return 0; }, quiet,
                [&] { ++told; });
    queue.Push({0});
    queue.Push({1});
    queue.SuspendPoint();
    Check(told == 1, "the last submission's error is told at once");
    for (int i = 2; i < 200; ++i) queue.Push({i});
    Check(told == 1, "and once, however many follow");
  }
  {
    // Work is queued behind the one that fails, and the queue is full.
    std::atomic<bool> open{false};
    std::atomic<int> calls{0}, told{0};
    Queue queue(true, [&](Work&) { ++calls; while (!open) std::this_thread::sleep_for(1ms); return int32_t(0x80000001); },
                [] { return 0; }, quiet, [&] { ++told; });
    int32_t last = 0;
    std::thread caller([&] { for (int i = 0; i < 100; ++i) last = queue.Push({i}); });
    std::this_thread::sleep_for(20ms);
    open = true;
    caller.join();
    queue.SuspendPoint();
    Check(calls == 1 && told == 1 && last == int32_t(0x80000001), "a loss frees a caller held by a full queue");
  }
  {
    std::thread::id worker;
    Queue queue(false, [&](Work& w) { worker = std::this_thread::get_id(); return w.number; }, [] { return 3; }, quiet);
    Check(queue.Push({5}) == 5 && worker == std::this_thread::get_id() && queue.SuspendPoint() == 3,
          "switched off: the caller's own call and its answer");
  }
  {
    std::vector<std::string> lines;
    {
      Queue queue(true, [&](Work& w) { std::this_thread::sleep_for(w.number * 1ms); return 0; }, [] { return 0; },
                  [&](const std::string& line) { lines.push_back(line); }, {}, 20'000'000);
      queue.Push({3});
      queue.SuspendPoint();
      queue.Push({30});
    }
    Check(lines.size() == 1 && Has(lines[0], "own thread: 2 submissions") && Has(lines[0], "2 over 1 ms (0 of them") &&
              Has(lines[0], "1 suspend points"), "the times are reported");
  }
  std::printf("%d failed\n", g_failed);
  return g_failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
