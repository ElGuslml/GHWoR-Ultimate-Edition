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
    std::thread::id worker;
    Queue queue(false, [&](Work& w) { worker = std::this_thread::get_id(); return w.number; }, [] { return 3; }, quiet);
    Check(queue.Push({5}) == 5 && worker == std::this_thread::get_id() && queue.SuspendPoint() == 3,
          "switched off: the caller's own call and its answer");
  }
  {
    std::vector<std::string> lines;
    {
      Queue queue(true, [&](Work& w) { std::this_thread::sleep_for(w.number * 1ms); return 0; }, [] { return 0; },
                  [&](const std::string& line) { lines.push_back(line); }, 20'000'000);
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
