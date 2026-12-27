// What the console's sound output is given and answers, in klog: SDL's calls pass through here (link-title.sh wraps
// them). SDL ignores a failed output, so a title without sound said nothing. One line per 10 s, for the first minutes.
#include <rex/platform.h>

#if REX_PLATFORM_PS5

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>

extern "C" {

int __real_sceAudioOutOpen(int user, int type, int index, uint32_t frames, uint32_t rate, uint32_t format);
int __real_sceAudioOutOutput(int port, const void* buffer);

int __wrap_sceAudioOutOpen(int user, int type, int index, uint32_t frames, uint32_t rate, uint32_t format) {
  const int port = __real_sceAudioOutOpen(user, type, index, frames, rate, format);
  timespec res{};
  clock_getres(CLOCK_MONOTONIC, &res);
  std::fprintf(stderr, "[audio out] open user=%d type=%d frames=%u rate=%u format=%u -> 0x%08x; clock step %ld ns\n",
               user, type, frames, rate, format, unsigned(port), long(res.tv_nsec));
  return port;
}

// SDL's output is 256 frames of 16-bit stereo.
int __wrap_sceAudioOutOutput(int port, const void* buffer) {
  static int calls = 0, failed = 0, last_error = 0, peak = 0, lines = 0;
  const int result = __real_sceAudioOutOutput(port, buffer);
  if (lines >= 30) {
    return result;
  }
  if (buffer) {
    const auto* samples = static_cast<const int16_t*>(buffer);
    for (int i = 0; i < 512; ++i) {
      const int level = std::abs(int(samples[i]));
      peak = level > peak ? level : peak;
    }
  }
  if (result < 0) {
    ++failed;
    last_error = result;
  }
  if (++calls == 1875) {
    std::fprintf(stderr, "[audio out] 1875 blocks: peak %d of 32767, %d failed (last 0x%08x)\n", peak, failed,
                 unsigned(last_error));
    calls = failed = last_error = peak = 0;
    ++lines;
  }
  return result;
}

}  // extern "C"

#endif  // REX_PLATFORM_PS5
