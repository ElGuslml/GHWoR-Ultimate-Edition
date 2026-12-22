// ghwor - the processor's hint inside a spinning wait, on every host architecture.
#pragma once

#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
#endif

namespace ghwor {

// One iteration of a spin loop: x86's PAUSE (about 35 ns), ARM's ISB (about 8 ns on Apple Silicon, the macOS build;
// its YIELD is a 0.2 ns no-op, so a spin with it is a busy loop at full speed).
inline void SpinPause() {
#if defined(__x86_64__) || defined(_M_X64)
  _mm_pause();
#elif defined(__aarch64__) || defined(_M_ARM64)
  __builtin_arm_isb(15);
#endif
}

}  // namespace ghwor
