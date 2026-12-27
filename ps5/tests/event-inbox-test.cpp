// The controllers' event inbox (rexglue-sdk/src/hid/sdl3/event_inbox.h) with several posters and readers. The old order,
// kept here as `Old`, must fail: the test then shows that it can.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>

#include "hid/sdl3/event_inbox.h"

using namespace std::chrono_literals;

int g_failed = 0;
void Check(bool ok, const char* what) {
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
  g_failed += !ok;
}

struct New {
  std::mutex state;
  std::atomic<uint64_t> revision{0};
  rex::hid::EventInbox<int> inbox;
  void Post(int event) { inbox.Post(event, true, revision); }
  std::unique_lock<std::mutex> Drain(auto&& apply) {
    std::unique_lock guard(state);
    for (int event : inbox.Take(guard)) apply(event);
    return guard;
  }
};
struct Old {
  std::mutex state, event_mutex;
  std::atomic<uint64_t> revision{0};
  std::vector<int> pending;
  void Post(int event) {
    ++revision;
    std::lock_guard guard(event_mutex);
    pending.push_back(event);
  }
  std::unique_lock<std::mutex> Drain(auto&& apply) {
    std::vector<int> events;
    {
      std::lock_guard guard(event_mutex);
      events.swap(pending);
    }
    std::unique_lock guard(state);
    for (int event : events) apply(event);
    return guard;
  }
};

// One poster, two readers. A reader notes the revision, then drains: all events up to it must be applied, in order.
template <typename Box>
bool Race(std::chrono::milliseconds time) {
  Box box;
  std::atomic<bool> stop{false}, wrong{false};
  uint64_t applied = 0;  // under box.state: event n is the nth
  const auto read = [&] {
    while (!stop) {
      const uint64_t seen = box.revision.load();
      const auto guard = box.Drain([&](int event) {
        if (uint64_t(event) != applied + 1) wrong = true;
        applied = uint64_t(event);
      });
      if (applied < seen) wrong = true;
    }
  };
  std::thread first(read), second(read);
  const auto end = std::chrono::steady_clock::now() + time;
  for (int event = 1; std::chrono::steady_clock::now() < end && !wrong; ++event) box.Post(event);
  stop = true;
  first.join();
  second.join();
  return !wrong;
}

int main() {
#ifndef NO_CONTROL
  Check(!Race<Old>(5s), "the old order fails: the test can see the fault");
#endif
  Check(Race<New>(2s), "every announced controller is found, and events are applied in their order");
  std::printf("%d failed\n", g_failed);
  return g_failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
