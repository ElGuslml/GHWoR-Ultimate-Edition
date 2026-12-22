// Where a frame's time goes, in klog every 10 s: the SDK's sums (rex/ps5_profile.h) and the busiest threads.
#include "ps5_profile_log.h"

#include <rex/ps5_profile.h>

#include <pthread.h>
#include <sys/resource.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>

namespace {

namespace profile = rex::ps5_profile;

uint64_t ProcessNs() {
  rusage usage{};
  if (getrusage(RUSAGE_SELF, &usage) != 0) {
    return 0;
  }
  return uint64_t(usage.ru_utime.tv_sec + usage.ru_stime.tv_sec) * 1000000000ull +
         uint64_t(usage.ru_utime.tv_usec + usage.ru_stime.tv_usec) * 1000ull;
}

void Run() {
  uint64_t last = profile::Now();
  uint64_t last_process = ProcessNs();
  for (;;) {
    std::this_thread::sleep_for(std::chrono::seconds(10));
    const uint64_t now = profile::Now();
    const double elapsed = double(now - last);
    last = now;

    char line[400];
    int used = std::snprintf(line, sizeof line, "[profile] frames <9ms %u <13 %u <18 %u <26 %u <51 %u more %u, longest %.1f ms",
                             profile::g_frames[0].exchange(0), profile::g_frames[1].exchange(0),
                             profile::g_frames[2].exchange(0), profile::g_frames[3].exchange(0),
                             profile::g_frames[4].exchange(0), profile::g_frames[5].exchange(0),
                             double(profile::g_longest_frame_ns.exchange(0)) / 1e6);
    std::fprintf(stderr, "%s\n", line);

    used = std::snprintf(line, sizeof line, "[profile] renderer");
    for (int i = 0; i < profile::kSectionCount && used < int(sizeof line) - 48; ++i) {
      const uint64_t ns = profile::g_sums[i].ns.exchange(0);
      const uint64_t count = profile::g_sums[i].count.exchange(0);
      used += std::snprintf(line + used, sizeof line - used, " %s %.1f%%/%llu", profile::kSectionNames[i],
                            double(ns) * 100.0 / elapsed, static_cast<unsigned long long>(count));
    }
    std::fprintf(stderr, "%s\n", line);

    struct Busy {
      double percent;
      std::string name;
    };
    std::vector<Busy> busy;
    {
      std::lock_guard lock(profile::g_threads_mutex);
      for (profile::ThreadEntry& entry : profile::g_threads) {
        clockid_t clock{};
        timespec time{};
        if (pthread_getcpuclockid(entry.thread, &clock) != 0 || clock_gettime(clock, &time) != 0) {
          continue;
        }
        const uint64_t ns = uint64_t(time.tv_sec) * 1000000000ull + uint64_t(time.tv_nsec);
        if (entry.last_ns != 0) {
          busy.push_back({double(ns - entry.last_ns) * 100.0 / elapsed, entry.name.empty() ? "?" : entry.name});
        }
        entry.last_ns = ns;
      }
    }
    std::sort(busy.begin(), busy.end(), [](const Busy& a, const Busy& b) { return a.percent > b.percent; });
    const uint64_t process = ProcessNs();
    used = std::snprintf(line, sizeof line, "[profile] cpu all %.0f%% of %zu threads:",
                         double(process - last_process) * 100.0 / elapsed, busy.size());
    last_process = process;
    for (size_t i = 0; i < busy.size() && i < 10 && used < int(sizeof line) - 48; ++i) {
      used += std::snprintf(line + used, sizeof line - used, " %.24s %.0f%%,", busy[i].name.c_str(), busy[i].percent);
    }
    std::fprintf(stderr, "%s\n", line);
  }
}

}  // namespace

namespace ghwor::ps5 {

void StartProfileLog() { std::thread(Run).detach(); }

}  // namespace ghwor::ps5
