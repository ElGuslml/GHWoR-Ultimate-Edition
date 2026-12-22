// What the importer's files use and the PS5 SDK's C++ library lacks: std::jthread (only started and joined there) and
// std::from_chars for a float. Force-included in ghwor_song_import (CMakeLists.txt).
#pragma once
#include <charconv>
#include <cstdlib>
#include <string>
#include <thread>
#include <utility>

namespace std {
class jthread {
 public:
  template <typename F>
  explicit jthread(F&& run) : thread_(std::forward<F>(run)) {}
  jthread(jthread&&) = default;
  ~jthread() { join(); }
  void join() {
    if (thread_.joinable()) thread_.join();
  }

 private:
  thread thread_;
};
inline from_chars_result from_chars(const char* first, const char* last, float& value) {
  // As the standard one: no space or plus sign before the number.
  if (first == last || !(*first == '-' || *first == '.' || (*first >= '0' && *first <= '9'))) return {first, errc::invalid_argument};
  const string text(first, last);
  char* end = nullptr;
  const float v = strtof(text.c_str(), &end);
  if (end == text.c_str()) return {first, errc::invalid_argument};
  value = v;
  return {first + (end - text.c_str()), errc()};
}
}  // namespace std
