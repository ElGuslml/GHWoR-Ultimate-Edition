// The handle of the console's display. The linked Vulkan driver opens it, once in a process, and gives no way to ask for
// it. The linker sends the driver's call here (--wrap=sceVideoOutOpen, ps5/link-title.sh), so the SDK's vertical blank
// (rexglue-sdk/src/gpu/xenos/display_vblank.cpp) can wait for the TV's refresh.
#include <atomic>
#include <cstdint>

namespace {
std::atomic<int> g_handle{-1};
}

extern "C" {

int __real_sceVideoOutOpen(int32_t user, int32_t bus, int32_t index, const void* parameter);

int __wrap_sceVideoOutOpen(int32_t user, int32_t bus, int32_t index, const void* parameter) {
    const int handle = __real_sceVideoOutOpen(user, bus, index, parameter);
    if (handle >= 0) {
        g_handle.store(handle, std::memory_order_release);
    }
    return handle;
}

int rex_ps5_video_out_handle(void) { return g_handle.load(std::memory_order_acquire); }

}  // extern "C"
