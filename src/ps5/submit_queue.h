// Hands command buffers to the console on a thread of its own, in the order they came (src/ps5/ps5_submit.cpp uses it).
// No console calls here: ps5/tests/submit-queue-test.cpp runs it on the Mac.
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <utility>

namespace ghwor::ps5 {

/** What the submissions of about half a minute took. Under the queue's lock. */
struct SubmitTimes {
  uint64_t count = 0, sum_ns = 0, longest_ns = 0;
  /** Those over 1 ms, and how many of them began while a suspend point ran. */
  uint64_t slow = 0, slow_in_suspend = 0;
  /** From the driver's call to the start of the console's. */
  uint64_t delay_ns = 0, longest_delay_ns = 0;
  /** The driver's calls that found the queue full. */
  uint64_t full = 0;
  uint64_t suspends = 0, suspend_ns = 0, longest_suspend_ns = 0;

  std::string Line(bool threaded) const {
    const auto mean = [](uint64_t sum, uint64_t n) { return n ? double(sum) / double(n) / 1e6 : 0.0; };
    char text[320];
    std::snprintf(text, sizeof(text),
                  "%s: %llu submissions, mean %.2f ms, longest %.2f, %llu over 1 ms (%llu of them begun in a suspend "
                  "point). Begun after %.3f ms, at most %.2f. Queue full %llu times. %llu suspend points, mean %.2f ms, "
                  "longest %.2f",
                  threaded ? "own thread" : "caller's thread", N(count), mean(sum_ns, count), double(longest_ns) / 1e6,
                  N(slow), N(slow_in_suspend), mean(delay_ns, count), double(longest_delay_ns) / 1e6, N(full),
                  N(suspends), mean(suspend_ns, suspends), double(longest_suspend_ns) / 1e6);
    return text;
  }

 private:
  static unsigned long long N(uint64_t value) { return value; }
};

/** `Work` is copied: what it points to must live until the graphics chip has run it. */
template <typename Work, size_t kCapacity = 64>
class SubmitQueue {
 public:
  using Submit = std::function<int32_t(Work&)>;
  using Suspend = std::function<int32_t()>;
  using Report = std::function<void(const std::string&)>;
  using Lost = std::function<void()>;

  /** Not threaded: each call is made at once by the caller, and only timed.
   *  `lost`, threaded only: the first error, told at once from the queue's thread. No later submission may come to get it,
   *  and those waiting for the graphics chip would wait until the driver's 10 s are over. */
  SubmitQueue(bool threaded, Submit submit, Suspend suspend, Report report, Lost lost = {},
              uint64_t report_ns = 30'000'000'000)
      : submit_(std::move(submit)), suspend_(std::move(suspend)), report_(std::move(report)), lost_(std::move(lost)),
        threaded_(threaded), report_ns_(report_ns), window_(Now()) {
    if (threaded_) {
      thread_ = std::thread([this] { Run(); });
    }
  }
  /** Hands over what is left. */
  ~SubmitQueue() {
    {
      std::lock_guard lock(mutex_);
      stop_ = true;
    }
    wanted_.notify_all();
    if (thread_.joinable()) {
      thread_.join();
    }
  }
  SubmitQueue(const SubmitQueue&) = delete;
  SubmitQueue& operator=(const SubmitQueue&) = delete;

  /** The console's answer; threaded, 0, or the first error an earlier submission got: the device is lost then. */
  int32_t Push(const Work& work) {
    const uint64_t now = Now();
    if (!threaded_) {
      Work copy = work;
      return Call(copy, now);
    }
    std::unique_lock lock(mutex_);
    if (pushed_ - done_ == kCapacity) {
      ++times_.full;
      finished_.wait(lock, [&] { return pushed_ - done_ < kCapacity; });
    }
    if (error_ != 0) {
      return error_;
    }
    items_[pushed_ % kCapacity] = {work, now};
    ++pushed_;
    lock.unlock();
    wanted_.notify_one();
    return 0;
  }

  /** A suspend point after every submission made before this call. */
  int32_t SuspendPoint() {
    if (threaded_) {
      std::unique_lock lock(mutex_);
      const uint64_t ticket = pushed_;
      finished_.wait(lock, [&] { return done_ >= ticket; });
    }
    const uint64_t start = Now();
    suspending_.fetch_add(1, std::memory_order_relaxed);
    const int32_t result = suspend_();
    suspending_.fetch_sub(1, std::memory_order_relaxed);
    const uint64_t took = Now() - start;
    std::lock_guard lock(mutex_);
    ++times_.suspends;
    times_.suspend_ns += took;
    times_.longest_suspend_ns = std::max(times_.longest_suspend_ns, took);
    return result;
  }

 private:
  struct Item {
    Work work{};
    uint64_t pushed_at = 0;
  };

  static uint64_t Now() {
    return uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(
                        std::chrono::steady_clock::now().time_since_epoch()).count());
  }

  /** The console's call, without the lock. */
  int32_t Call(Work& work, uint64_t pushed_at) {
    const bool in_suspend = suspending_.load(std::memory_order_relaxed) != 0;
    const uint64_t start = Now();
    const int32_t result = submit_(work);
    const uint64_t end = Now(), took = end - start, delay = start - pushed_at;
    std::string line;
    {
      std::lock_guard lock(mutex_);
      ++times_.count;
      times_.sum_ns += took;
      times_.longest_ns = std::max(times_.longest_ns, took);
      if (took > 1'000'000) {
        ++times_.slow;
        times_.slow_in_suspend += in_suspend;
      }
      times_.delay_ns += delay;
      times_.longest_delay_ns = std::max(times_.longest_delay_ns, delay);
      if (end - window_ >= report_ns_) {
        line = times_.Line(threaded_);
        times_ = {};
        window_ = end;
      }
    }
    if (!line.empty()) {
      report_(line);
    }
    return result;
  }

  void Run() {
    std::unique_lock lock(mutex_);
    for (;;) {
      wanted_.wait(lock, [&] { return stop_ || done_ != pushed_; });
      if (done_ == pushed_) {
        return;
      }
      Item item = items_[done_ % kCapacity];
      const bool lost = error_ != 0;
      lock.unlock();
      // After an error nothing more goes to the console: the driver loses the device.
      const int32_t result = lost ? 0 : Call(item.work, item.pushed_at);
      if (result != 0 && lost_) {
        lost_();
      }
      lock.lock();
      if (result != 0) {
        error_ = result;
      }
      ++done_;
      finished_.notify_all();
    }
  }

  const Submit submit_;
  const Suspend suspend_;
  const Report report_;
  const Lost lost_;
  const bool threaded_;
  const uint64_t report_ns_;
  std::mutex mutex_;
  std::condition_variable wanted_, finished_;
  // Under mutex_:
  std::array<Item, kCapacity> items_{};
  uint64_t pushed_ = 0, done_ = 0, window_;
  int32_t error_ = 0;
  bool stop_ = false;
  SubmitTimes times_;
  std::atomic<int> suspending_{0};
  std::thread thread_;
};

}  // namespace ghwor::ps5
