// ghwor - an imported stage's 2D crowd gets a picture of its own when it does not fit the room WoR reserves for one.
//
// The far crowd is billboards of one picture: create_crowd_models' viewport draws the people into it, strip by strip, and
// after each strip its smaller levels. A viewport of the kind "crowd" (0x4F53AB05) does not allocate that picture:
// sub_8255B9D0 calls sub_8255AA50, which puts it at the addresses of the render target table's entry 32,
// FrameBuffer_Crowd (the table: 76 bytes an entry, at +9876 of the render state 0x829BB350). The entry's size is a
// global of WoR's scripts (0x7AAD83C1 . crowd, read by sub_825E7988 at the start), so its base has 0x480000 bytes and
// its levels 0x2AB000: 1536x768 of 4 bytes. The base of Guitar Hero 5's layout (crowd_config_nojiggle_2x_1536_xenon) is
// 1536x1536: 0x900000 bytes, and 0x54B000 for the levels. Its lower half and its levels then are the same memory, and the
// levels, drawn last, end in the buffer after it (the 1280x720 one at 06A36000). Guitarhenge and Angel's Crypt, 26 December
// 2026: base 0630B000-06C0B000, levels 0678B000-06CD6000.
//
// Any other viewport's picture is allocated by sub_8255AB08, with the same arguments but the table's index, and freed with
// the viewport. World Tour's Ozzfest and New York City get their crowd's that way (base 035E8000, levels 03094000, the same
// 14.3 MiB). So a crowd picture larger than the entry goes there too, and to the entry as before if there is no memory.
// WoR's own crowd fits: nothing changes for its stages.

#include "settings.h"

#include <rex/logging/log_category.h>
#include <rex/ppc/context.h>
#include <rex/ppc/hook.h>

#include <bit>
#include <cstdint>
#include <cstring>

REX_EXTERN(__imp__sub_8255AA50);
REX_EXTERN(__imp__sub_8255AB08);

namespace {

constexpr uint32_t kRenderState = 0x829BB350;
constexpr uint32_t kTargetTable = 9876;
constexpr uint32_t kTargetSize = 76;
constexpr uint32_t kCrowdTarget = 32;  // FrameBuffer_Crowd

uint32_t Load(const uint8_t* base, uint32_t address) {
  uint32_t value;
  std::memcpy(&value, base + address, sizeof(value));
  return std::byteswap(value);
}

// The texels a tiled texture's base takes: whole tiles of 32x32.
uint64_t Texels(uint32_t width, uint32_t height) { return uint64_t((width + 31) & ~31u) * ((height + 31) & ~31u); }

}  // namespace

// (the viewport's target, width, height, format, the table's index, levels)
REX_HOOK_RAW(sub_8255AA50) {
  const uint32_t target = ctx.r3.u32, width = ctx.r4.u32, height = ctx.r5.u32, format = ctx.r6.u32, levels = ctx.r8.u32;
  if (ctx.r7.u32 == kCrowdTarget && ghwor::GetSettings().crowd_own_picture.Get()) {
    const uint32_t table = Load(base, kRenderState + kTargetTable);
    const uint32_t entry = table ? table + kCrowdTarget * kTargetSize : 0;
    const uint32_t room_width = entry ? Load(base, entry) : 0, room_height = entry ? Load(base, entry + 4) : 0;
    if (room_width && room_height && Texels(width, height) > Texels(room_width, room_height)) {
      const PPCRegister index = ctx.r7;
      ctx.r7.u64 = levels;
      __imp__sub_8255AB08(ctx, base);
      const uint32_t texture = Load(base, target + 4);
      REXLOG_INFO("[crowd] a picture of {}x{}, {} levels; the game reserves {}x{}: {}", width, height, levels, room_width, room_height,
                  texture ? "it has its own memory" : "no memory for its own, it overlaps as before");
      if (texture) {
        return;
      }
      ctx.r3.u64 = target, ctx.r4.u64 = width, ctx.r5.u64 = height, ctx.r6.u64 = format, ctx.r7 = index, ctx.r8.u64 = levels;
    }
  }
  __imp__sub_8255AA50(ctx, base);
}
