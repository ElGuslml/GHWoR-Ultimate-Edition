// The driver's hand-over of command buffers to the console, on a thread of its own. sceAgcDriverSubmitDcb blocks at times
// (2.3 ms a frame in the frames that came late, up to 7.5: docs/PS5.md), and the renderer's thread waited with it. The
// linker sends the driver's two calls here (--wrap, ps5/link-title.sh).
// Safe for the driver (RADV's winsys/ps5, revision 47e9eb61ee7): the words stay in its ring until the graphics chip has
// written the submission's marker, all its waits are for that marker, and a picture is shown after its fence.
// GHWOR_SUBMIT_THREAD=false in ps5-env.txt: the calls as before, only timed.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>

#include <rex/logging/log_category.h>

#include "submit_queue.h"

extern "C" {

// As ps5platform/agc.h has it.
struct ps5_agc_submit_description {
  void* words;
  uint32_t word_count;
  uint8_t flag;
  uint8_t padding[3];
};

int32_t __real_sceAgcDriverSubmitDcb(ps5_agc_submit_description* description);
int32_t __real_sceAgcSuspendPoint(void);

// Ours (ps5/driver/0001-completion-and-loss.patch): ends every wait for the graphics chip. Not in the driver as published.
[[gnu::weak]] void radv_ps5_device_lost(void);

}  // extern "C"

namespace {

using Queue = ghwor::ps5::SubmitQueue<ps5_agc_submit_description>;

bool Threaded() {
  const char* const value = std::getenv("GHWOR_SUBMIT_THREAD");
  return !value || (std::string_view(value) != "false" && std::string_view(value) != "0");
}

int32_t Submit(ps5_agc_submit_description& description) {
  const int32_t result = __real_sceAgcDriverSubmitDcb(&description);
  if (result != 0) {
    REXLOG_ERROR("[submit] sceAgcDriverSubmitDcb failed: 0x{:08X}", uint32_t(result));
  }
  return result;
}

// Never destroyed: the driver's own threads run until the title ends.
Queue& TheQueue() {
  static Queue* const queue = [] {
    const bool threaded = Threaded();
    REXLOG_INFO("[submit] command buffers go to the console on {}, {} driver", threaded ? "a thread of their own" : "the caller's thread",
                radv_ps5_device_lost ? "our patched" : "the published");
    return new Queue(threaded, Submit, [] { return __real_sceAgcSuspendPoint(); },
                     [](const std::string& line) { REXLOG_INFO("[submit] {}", line); },
                     [] {
                       if (radv_ps5_device_lost) {
                         radv_ps5_device_lost();
                       }
                     });
  }();
  return *queue;
}

}  // namespace

extern "C" {

int32_t __wrap_sceAgcDriverSubmitDcb(ps5_agc_submit_description* description) { return TheQueue().Push(*description); }

int32_t __wrap_sceAgcSuspendPoint(void) { return TheQueue().SuspendPoint(); }

}  // extern "C"
