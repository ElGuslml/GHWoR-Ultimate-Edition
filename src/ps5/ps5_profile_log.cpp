// Where a frame's time goes. In klog every 10 s: the SDK's sums (rex/ps5_profile.h) and the busiest threads. In every
// third 10 s, when the file /app0/profile.on exists at the start, the busiest threads are also sampled, 500 times a second: SIGPROF interrupts a thread and its handler
// notes the instruction it was at (the method of the profiler in dragonscales123/rexglue-sdk-PS5). The samples go to
// /app0/profile-N.txt (N = 0 to 9, then over again) as offsets into the program: ps5/profile-report.py names them.
#include "ps5_profile_log.h"

#include <rex/ps5_profile.h>

#include <pthread.h>
#include <signal.h>
#include <sys/resource.h>
#include <ucontext.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <map>
#include <string>
#include <thread>
#include <utility>
#include <vector>

extern "C" {
extern const char __ehdr_start[] __attribute__((weak, visibility("hidden")));
// The read only data after the code: the title's linker layout has no etext.
extern const char __eh_frame_hdr_start[] __attribute__((weak));
// The Vulkan driver's (radv_ps5_winsys_public.h).
void radv_ps5_winsys_heap_usage(uint64_t* pool, uint64_t* available, uint64_t* driver) __attribute__((weak));
// The payload SDK's platform layer (ps5platform/memory.h and libc.h).
struct ps5_memory_stats {
  uint64_t total_bytes, free_bytes, largest_bytes, flexible_bytes;
  unsigned free_ranges;
};
bool ps5_memory_query(ps5_memory_stats* stats);
void ps5_thread_stacks(unsigned* live, unsigned* cached);
}

namespace {

namespace profile = rex::ps5_profile;

// One sample at a time. The handler answers with the request's number: a late one is never counted for another thread.
std::atomic<uint64_t> g_request{0};
std::atomic<uint64_t> g_answer{0};
std::atomic<uint64_t> g_rip{0};
constexpr size_t kCallers = 3;
std::array<std::atomic<uint64_t>, kCallers> g_callers{};
std::atomic<uint64_t> g_cpu_ns{0};
std::atomic<uint64_t> g_stack_top{0};
uint64_t g_text_begin = 0;
uint64_t g_text_end = 0;

bool InText(uint64_t address) { return address >= g_text_begin && address < g_text_end; }

void OnSample(int, siginfo_t*, void* context) {
  const int saved_errno = errno;
  const uint64_t request = g_request.load(std::memory_order_acquire);
  const auto& machine = static_cast<const ucontext_t*>(context)->uc_mcontext;
  const uint64_t rip = uint64_t(machine.mc_rip);
  std::array<uint64_t, kCallers> callers{};
  if (!InText(rip)) {
    // In a library or the system: the first addresses of the program on the stack are most likely the callers.
    const uint64_t sp = uint64_t(machine.mc_rsp);
    uint64_t end = g_stack_top.load(std::memory_order_relaxed);
    if (end <= sp || end - sp > (uint64_t{64} << 20)) {
      end = (sp | 0x3FFF) + 1;
    }
    const uint64_t words = std::min<uint64_t>(160, (end - sp) / 8);
    size_t found = 0;
    for (uint64_t i = 0; i < words && found < kCallers; ++i) {
      const uint64_t value = reinterpret_cast<const uint64_t*>(sp)[i];
      if (InText(value)) {
        callers[found++] = value;
      }
    }
  }
  timespec time{};
  clock_gettime(CLOCK_THREAD_CPUTIME_ID, &time);
  g_rip.store(rip, std::memory_order_relaxed);
  for (size_t i = 0; i < kCallers; ++i) {
    g_callers[i].store(callers[i], std::memory_order_relaxed);
  }
  g_cpu_ns.store(uint64_t(time.tv_sec) * 1000000000ull + uint64_t(time.tv_nsec), std::memory_order_relaxed);
  g_answer.store(request, std::memory_order_release);
  errno = saved_errno;
}

// With g_threads_mutex held, so the thread is still there.
bool Ask(const profile::ThreadEntry& entry) {
  g_stack_top.store(entry.stack_top, std::memory_order_relaxed);
  const uint64_t request = g_request.fetch_add(1, std::memory_order_acq_rel) + 1;
  if (pthread_kill(entry.thread, SIGPROF) != 0) {
    return false;
  }
  const uint64_t start = profile::Now();
  while (g_answer.load(std::memory_order_acquire) != request) {
    if (profile::Now() - start > 2000000) {
      return false;
    }
    sched_yield();
  }
  return true;
}

void UpdateThreads(double elapsed) {
  std::lock_guard lock(profile::g_threads_mutex);
  for (profile::ThreadEntry& entry : profile::g_threads) {
    entry.percent = 0.0;
    if (!Ask(entry)) {
      continue;
    }
    const uint64_t ns = g_cpu_ns.load(std::memory_order_relaxed);
    if (entry.last_ns != 0 && ns >= entry.last_ns) {
      entry.percent = double(ns - entry.last_ns) * 100.0 / elapsed;
    }
    entry.last_ns = ns;
  }
}

struct Samples {
  uint32_t total = 0;
  // Where, and who called when outside the program.
  std::map<std::array<uint64_t, kCallers + 1>, uint32_t> hits;
};

// The threads that used 5 % of a core or more in the last 10 s.
void SampleFor(std::chrono::seconds length, std::map<std::string, Samples>& samples) {
  const auto end = std::chrono::steady_clock::now() + length;
  while (std::chrono::steady_clock::now() < end) {
    {
      std::lock_guard lock(profile::g_threads_mutex);
      for (const profile::ThreadEntry& entry : profile::g_threads) {
        if (entry.percent < 5.0 || !Ask(entry)) {
          continue;
        }
        Samples& thread = samples[entry.name];
        ++thread.total;
        const uint64_t rip = g_rip.load(std::memory_order_relaxed);
        std::array<uint64_t, kCallers + 1> where{InText(rip) ? rip - g_text_begin : rip};
        for (size_t i = 0; i < kCallers; ++i) {
          const uint64_t caller = g_callers[i].load(std::memory_order_relaxed);
          where[i + 1] = caller ? caller - g_text_begin : 0;
        }
        ++thread.hits[where];
      }
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
}

void WriteSamples(const std::map<std::string, Samples>& samples) {
  static int number = 0;
  char path[48];
  std::snprintf(path, sizeof path, "/app0/profile-%d.txt", number++ % 10);
  std::FILE* file = std::fopen(path, "w");
  if (!file) {
    std::fprintf(stderr, "[profile] %s: errno %d\n", path, errno);
    return;
  }
  for (const auto& [name, thread] : samples) {
    std::fprintf(file, "thread %u %s\n", thread.total, name.c_str());
    for (const auto& [where, count] : thread.hits) {
      std::fprintf(file, "%u", count);
      for (const uint64_t address : where) {
        std::fprintf(file, " %llx", static_cast<unsigned long long>(address));
      }
      std::fputc('\n', file);
    }
  }
  std::fclose(file);
  std::fprintf(stderr, "[profile] samples in %s\n", path);
}

uint64_t ProcessNs() {
  rusage usage{};
  if (getrusage(RUSAGE_SELF, &usage) != 0) {
    return 0;
  }
  return uint64_t(usage.ru_utime.tv_sec + usage.ru_stime.tv_sec) * 1000000000ull +
         uint64_t(usage.ru_utime.tv_usec + usage.ru_stime.tv_usec) * 1000ull;
}

void Run() {
  g_text_begin = reinterpret_cast<uint64_t>(__ehdr_start);
  g_text_end = reinterpret_cast<uint64_t>(__eh_frame_hdr_start);
  struct sigaction action{};
  action.sa_flags = SA_SIGINFO | SA_RESTART;
  action.sa_sigaction = OnSample;
  sigemptyset(&action.sa_mask);
  const bool sampling = sigaction(SIGPROF, &action, nullptr) == 0 && g_text_begin != 0 && g_text_end > g_text_begin;
  std::fprintf(stderr, "[profile] program 0x%llx to 0x%llx, sampling %s\n",
               static_cast<unsigned long long>(g_text_begin), static_cast<unsigned long long>(g_text_end),
               sampling ? "on" : "off");

  uint64_t last = profile::Now();
  uint64_t last_process = ProcessNs();
  bool detailed = false;
  if (std::FILE* file = std::fopen("/app0/profile.on", "r")) {
    std::fclose(file);
    detailed = sampling;
  }
  for (int round = 0;; ++round) {
    const bool sampled = detailed && round % 3 == 2;
    if (sampled) {
      std::map<std::string, Samples> samples;
      SampleFor(std::chrono::seconds(10), samples);
      WriteSamples(samples);
    } else {
      std::this_thread::sleep_for(std::chrono::seconds(10));
    }
    const uint64_t now = profile::Now();
    const double elapsed = double(now - last);
    last = now;

    char line[480];
    std::fprintf(stderr, "[profile] frames <9ms %u <13 %u <18 %u <26 %u <51 %u more %u, longest %.1f ms%s\n",
                 profile::g_frames[0].exchange(0), profile::g_frames[1].exchange(0), profile::g_frames[2].exchange(0),
                 profile::g_frames[3].exchange(0), profile::g_frames[4].exchange(0), profile::g_frames[5].exchange(0),
                 double(profile::g_longest_frame_ns.exchange(0)) / 1e6, sampled ? " (sampled)" : "");

    int used = std::snprintf(line, sizeof line, "[profile] renderer");
    for (int i = 0; i < profile::kSectionCount && used < int(sizeof line) - 48; ++i) {
      const uint64_t ns = profile::g_sums[i].ns.exchange(0);
      const uint64_t count = profile::g_sums[i].count.exchange(0);
      used += std::snprintf(line + used, sizeof line - used, " %s %.1f%%/%llu", profile::kSectionNames[i],
                            double(ns) * 100.0 / elapsed, static_cast<unsigned long long>(count));
    }
    std::fprintf(stderr, "%s\n", line);

    // Compiled during play, after the stored ones. "waited" is the renderer's own thread: only those hold a frame up.
    std::fprintf(stderr, "[profile] new pipelines %u, longest %.1f ms; waited for %u, longest %.1f ms\n",
                 profile::g_new_pipelines.exchange(0), double(profile::g_longest_new_pipeline_ns.exchange(0)) / 1e6,
                 profile::g_new_pipelines_waited.exchange(0),
                 double(profile::g_longest_waited_pipeline_ns.exchange(0)) / 1e6);
    if (radv_ps5_winsys_heap_usage) {
      uint64_t pool = 0, available = 0, driver = 0;
      radv_ps5_winsys_heap_usage(&pool, &available, &driver);
      std::fprintf(stderr, "[profile] memory: the graphics driver holds %llu MiB, %llu of %llu MiB are free\n",
                   static_cast<unsigned long long>(driver >> 20), static_cast<unsigned long long>(available >> 20),
                   static_cast<unsigned long long>(pool >> 20));
    }
    if (ps5_memory_stats stats{}; ps5_memory_query(&stats)) {
      unsigned live = 0, cached = 0;
      ps5_thread_stacks(&live, &cached);
      std::fprintf(stderr, "[profile] pools: direct %llu MiB free, largest %llu; flexible %llu MiB free; stacks %u live, %u kept\n",
                   static_cast<unsigned long long>(stats.free_bytes >> 20),
                   static_cast<unsigned long long>(stats.largest_bytes >> 20),
                   static_cast<unsigned long long>(stats.flexible_bytes >> 20), live, cached);
    }

    std::vector<std::pair<double, std::string>> busy;
    if (sampling) {
      UpdateThreads(elapsed);
      std::lock_guard lock(profile::g_threads_mutex);
      for (const profile::ThreadEntry& entry : profile::g_threads) {
        busy.emplace_back(entry.percent, entry.name.empty() ? "?" : entry.name);
      }
    }
    std::sort(busy.rbegin(), busy.rend());
    const uint64_t process = ProcessNs();
    used = std::snprintf(line, sizeof line, "[profile] cpu all %.0f%% of %zu threads:",
                         double(process - last_process) * 100.0 / elapsed, busy.size());
    last_process = process;
    for (size_t i = 0; i < busy.size() && i < 10 && used < int(sizeof line) - 48; ++i) {
      used += std::snprintf(line + used, sizeof line - used, " %.24s %.0f%%,", busy[i].second.c_str(), busy[i].first);
    }
    std::fprintf(stderr, "%s\n", line);
  }
}

}  // namespace

namespace ghwor::ps5 {

void StartProfileLog() { std::thread(Run).detach(); }

}  // namespace ghwor::ps5
