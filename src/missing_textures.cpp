// ghwor - a material that names a texture nobody loaded draws without it instead of crashing.
//
// sub_824C81E8(material, key, &out) looks a sampler parameter of the material's effect up by its QB key
// (sub_8254A6B0) and, found, stores the material's texture for it (material + 8) at `out` and returns 1. A material
// whose texture was never resolved stores 0 there and still returns 1, and some of its 29 callers use the texture
// without a check: the LightVolume stage's mesh pass (sub_825EC0A0, `lwz r10,0x18(r11)` at 0x825ED874) read guest
// 0x18 and the game closed at the main menu when a dynamic light touched GH Smash Hits' imported Mario Greendale, whose
// skin names Smash Hits' create-a-rocker normal map DC8B816A, which the importer did not bring (local_docs/128). Every
// caller handles "not found" (sub_825EC0A0 tries the next sampler key, 0x825ED9C4), so a found parameter without a
// texture is answered as not found: the mesh draws without that map. The importer brings such textures now; this keeps
// any other look with a gap from crashing the game.

#include <rex/logging/log_category.h>
#include <rex/ppc/context.h>
#include <rex/ppc/hook.h>

#include <atomic>
#include <bit>
#include <cstdint>
#include <cstring>

REX_EXTERN(__imp__sub_824C81E8);

namespace {

// The keys logged so far: the first 32, each once.
constexpr int kLoggedKeys = 32;
std::atomic<uint32_t> g_logged_keys[kLoggedKeys];

void LogOnce(uint32_t material, uint32_t key) {
  for (std::atomic<uint32_t>& slot : g_logged_keys) {
    uint32_t seen = slot.load(std::memory_order_relaxed);
    if (seen == key) {
      return;
    }
    if (seen == 0 && slot.compare_exchange_strong(seen, key, std::memory_order_relaxed)) {
      REXLOG_WARN("[textures] material {:08X} names sampler {:08X} without a texture: drawn without it (an imported "
                  "look whose texture was not brought; local_docs/128)",
                  material, key);
      return;
    }
    if (seen == key) {
      return;
    }
  }
}

}  // namespace

REX_HOOK_RAW(sub_824C81E8) {
  const uint32_t material = ctx.r3.u32;
  const uint32_t key = ctx.r4.u32;
  const uint32_t out = ctx.r5.u32;
  __imp__sub_824C81E8(ctx, base);
  if (ctx.r3.u32 == 0 || out == 0) {
    return;
  }
  uint32_t texture = 0;
  std::memcpy(&texture, base + out, sizeof(texture));
  if (texture != 0) {
    return;
  }
  ctx.r3.u64 = 0;
  LogOnce(material, key);
}
