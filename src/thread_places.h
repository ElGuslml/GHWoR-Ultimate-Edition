// ghwor - where the game's main thread and render thread are, looked at once a millisecond while a song is played.
//
// rex/frame_trace.h times the waits it knows by name; a wait without a name is only "other" there. The recompiled code
// stores the return address in the context's lr before each call, and the functions keep their callers' on the game's
// stack (at -8 from the caller's stack pointer, which stands at 0 of a function's frame: the back chain). So another
// thread can read which calls a thread is in, also while it waits. The reads race with the thread: a sample can be
// wrong, many samples cannot all be. No memory outside the part of the stack in use at the hooks is read.
// On with gpu.xenos.trace_frames only.

#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace ghwor::thread_places {

constexpr std::size_t kDepth = 6;
using Chain = std::array<uint32_t, kDepth>;  // return addresses, the innermost first, 0 behind the last
constexpr uint32_t kStackMost = 0x100000;

/** The calls from the stack pointer `sp` up; no address above `top` is read. `load` reads a word of the game's memory. */
template <typename Load>
Chain Walk(uint32_t lr, uint32_t sp, uint32_t top, Load&& load) {
  Chain chain{};
  std::size_t count = 0;
  const auto add = [&](uint32_t address) {
    if (address && count < kDepth && (!count || chain[count - 1] != address)) {
      chain[count++] = address;
    }
  };
  add(lr);
  while (count < kDepth && sp && !(sp & 3) && sp < top && top - sp <= kStackMost) {
    const uint32_t caller = load(sp);
    if (caller <= sp || caller > top || (caller & 3) || caller - sp < 16) {
      break;
    }
    add(load(caller - 8));
    sp = caller;
  }
  return chain;
}

/** The highest frame of the calling thread's own back chain. */
template <typename Load>
uint32_t Top(uint32_t sp, Load&& load) {
  const uint32_t first = sp;
  for (int i = 0; i < 64; ++i) {
    const uint32_t caller = load(sp);
    if (caller <= sp || (caller & 3) || caller - first > kStackMost) {
      break;
    }
    sp = caller;
  }
  return sp;
}

/** One thread's samples. */
class Places {
 public:
  static constexpr std::size_t kMostChains = 20000;

  void Add(const Chain& chain) {
    ++samples_;
    ++inner_[chain[0]];
    if (const auto found = chains_.find(chain); found != chains_.end()) {
      ++found->second;
    } else if (chains_.size() < kMostChains) {
      chains_.emplace(chain, 1);
    } else {
      ++left_out_;
    }
  }
  uint64_t Samples() const { return samples_; }

  std::vector<std::string> Lines(const char* thread, std::size_t most) const {
    std::vector<std::string> lines;
    if (!samples_) {
      return lines;
    }
    char text[160];
    std::snprintf(text, sizeof text, "%s: %llu samples, %llu in no list. By the last call:", thread,
                  static_cast<unsigned long long>(samples_), static_cast<unsigned long long>(left_out_));
    std::string line = text;
    for (const auto& [address, count] : Most(inner_, most)) {
      std::snprintf(text, sizeof text, " %08X %.1f %%", address, Share(count));
      line += text;
    }
    lines.push_back(line);
    for (const auto& [chain, count] : Most(chains_, most)) {
      std::snprintf(text, sizeof text, "%s, %.1f %%:", thread, Share(count));
      line = text;
      for (const uint32_t address : chain) {
        if (address) {
          std::snprintf(text, sizeof text, " %08X", address);
          line += text;
        }
      }
      lines.push_back(line);
    }
    return lines;
  }

 private:
  double Share(uint64_t count) const { return 100.0 * double(count) / double(samples_); }
  template <typename Key>
  static std::vector<std::pair<Key, uint64_t>> Most(const std::map<Key, uint64_t>& counts, std::size_t most) {
    std::vector<std::pair<Key, uint64_t>> sorted(counts.begin(), counts.end());
    std::stable_sort(sorted.begin(), sorted.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
    sorted.resize(std::min(sorted.size(), most));
    return sorted;
  }
  uint64_t samples_ = 0, left_out_ = 0;
  std::map<uint32_t, uint64_t> inner_;
  std::map<Chain, uint64_t> chains_;
};

}  // namespace ghwor::thread_places
