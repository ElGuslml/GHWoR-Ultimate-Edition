// ghwor - the processor's hint inside a spinning wait, on every host architecture.
#pragma once

#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
#endif

namespace ghwor {

// One iteration of a spin loop: x86's PAUSE, ARM's YIELD (Apple Silicon: the macOS build).
inline void SpinPause() {
#if defined(__x86_64__) || defined(_M_X64)
  _mm_pause();
#elif defined(__aarch64__) || defined(_M_ARM64)
  __builtin_arm_yield();
#endif
}

}  // namespace ghwor
