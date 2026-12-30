// A skinned mesh the frame had no vertex memory for is left out of that frame (docs/technical/skinned-vertex-ring.md).
//
// The vertices the skinning writes are taken every frame from rings: 0x829C3898 (17,500 KB, for most objects),
// 0x829C3894 (7,500 KB, for the objects with +156 set and in use) and 0x829C389C (80,000 bytes, the buffers' headers,
// 32 bytes each). The first and the last hold five frames, this one and the four before it. A ring's allocator
// (sub_824306B0) returns 0 when it has no room.
//
// An object's table (+188) has an entry of 32 bytes a mesh: +0 the vertex buffer's header, +4 the stride (a byte), +6
// the vertices, +24 the frame it was filled in. sub_82543078 fills it. Without room for one mesh it stops there, so
// that mesh and all the ones after it keep what they had: null in an object that had never been filled, else a buffer
// of an earlier frame, whose memory the ring gives to other meshes. The skinning jobs (sub_82546B20, sub_82545AB8,
// sub_82548138) do not look: a null buffer is a read of guest address 0x18 (sub_82541AE8, "header + 24").
//
// Here:
// - The entries the fill did not reach are made null, so no buffer of an earlier frame is written or drawn.
// - What reads a buffer goes past a mesh without one, by the way the game's own loop has for a mesh with no skinned
//   vertices (+104 is 0).
// - No draw item is made for it (sub_82558E50, where every draw item copies its entry). Such a mesh is missing from
//   that frame, and is back in the first one with room for it.
//
// ghwor_skinned_vertex_guard = false: the game's own behaviour. ghwor_skinned_vertex_ring_extra_kb: a larger first
// ring. It must be in the 512 MiB physical space, for the GPU reads it (the constructor's flag 16: XPhysicalAlloc).

#include "game_memory.h"
#include "settings.h"
#include <rex/ppc/hook.h>
#include <rex/logging/log_category.h>
#include <rex/ppc/context.h>
#include <rex/kernel/title_runtime.h>
#include <rex/memory/mapped_ptr.h>

#include <algorithm>
#include <atomic>
#include <bit>
#include <cstdint>

namespace {

constexpr uint32_t kObjectModel = 136;  // the model: +72 its meshes (pointers)
constexpr uint32_t kObjectTable = 188;
constexpr uint32_t kModelMeshes = 72;
constexpr uint32_t kMeshEntry = 96;  // the mesh's index in the table
constexpr uint32_t kMeshSkin = 104;  // its skinned vertices, 0 for a mesh without any
constexpr uint32_t kEntrySize = 32;
constexpr uint32_t kEntryStride = 4;
constexpr uint32_t kDrawTable = 96;  // sub_82558E50's frame: the table of the object it draws
// What must stay free of the physical space once the ring has grown, at the boot.
constexpr uint32_t kPhysicalLeftMiB = 32;

std::atomic<uint64_t> g_fills_cut{0};

uint8_t* GuestBase() {
  rex::kernel::TitleRuntime* runtime = REX_RUNTIME();
  return runtime ? runtime->GetMembase().GetBase() : nullptr;
}

uint8_t* At(uint8_t* base, uint32_t address) {
  return base + address + rex::memory::detail::PhysicalHostOffset(address);
}

uint32_t Load(uint8_t* base, uint32_t address) {
  return __builtin_bswap32(*reinterpret_cast<const volatile uint32_t*>(At(base, address)));
}

bool Guarded() { return ghwor::GetSettings().skinned_vertex_guard.Get(); }

// True for a mesh with skinned vertices and no buffer. The table's address is at slot, or, with an offset, at that
// offset of the object whose address is at slot.
bool NoBuffer(uint32_t slot, uint32_t offset, uint32_t mesh) {
  uint8_t* base = GuestBase();
  if (!base || !Load(base, mesh + kMeshSkin)) {
    return false;
  }
  uint32_t table = Load(base, slot);
  if (offset) {
    table = Load(base, table + offset);
  }
  return Load(base, table + Load(base, mesh + kMeshEntry) * kEntrySize) == 0 && Guarded();
}

}  // namespace

// [[midasm_hook]] 0x825431E4 (sub_82543078's end, from its loop's end and from both failures: r27 = the object, r20 =
// the mesh the loop stopped at, r19 = one past the last). Stopped before the end: a ring was full.
void GHWoRSkinnedFillEndHook(PPCRegister& r19, PPCRegister& r20, PPCRegister& r27) {
  if (r20.s32 >= r19.s32 || !Guarded()) {
    return;
  }
  uint8_t* base = GuestBase();
  if (!base) {
    return;
  }
  const uint32_t table = Load(base, r27.u32 + kObjectTable);
  const uint32_t meshes = Load(base, Load(base, r27.u32 + kObjectModel) + kModelMeshes);
  if (!table || !meshes) {
    return;
  }
  for (int32_t i = r20.s32; i < r19.s32; ++i) {
    const uint32_t mesh = Load(base, meshes + uint32_t(i) * 4);
    if (Load(base, mesh + kMeshSkin)) {
      *reinterpret_cast<volatile uint32_t*>(At(base, table + Load(base, mesh + kMeshEntry) * kEntrySize)) = 0;
    }
  }
  // Every frame while it lasts, so only at the powers of two.
  const uint64_t times = g_fills_cut.fetch_add(1, std::memory_order_relaxed) + 1;
  if (std::has_single_bit(times)) {
    REXLOG_WARN("[skinned vertices] no memory left in a frame for {} of the {} meshes of an object: they are not drawn "
                "in it ({} times so far; ghwor_skinned_vertex_ring_extra_kb makes room)",
                r19.s32 - r20.s32, r19.s32, times);
  }
}

// [[midasm_hook]] 0x82546CA8, 0x82545C44, 0x825482F8 (the skinning jobs) and 0x82543C48: a mesh without a buffer is
// passed over where the game passes over one without skinned vertices.
bool GHWoRSkinnedJob1Hook(PPCRegister& r1, PPCRegister& r21) { return NoBuffer(r1.u32 + 96, 0, r21.u32); }
bool GHWoRSkinnedJob2Hook(PPCRegister& r1, PPCRegister& r11) { return NoBuffer(r1.u32 + 84, 0, r11.u32); }
bool GHWoRSkinnedJob3Hook(PPCRegister& r1, PPCRegister& r11) { return NoBuffer(r1.u32 + 116, 0, r11.u32); }
bool GHWoRSkinnedReadHook(PPCRegister& r1, PPCRegister& r15) { return NoBuffer(r1.u32 + 780, kObjectTable, r15.u32); }

// [[midasm_hook]] 0x82542D8C (sub_82542CA8: r5 = the mesh's buffer, about to be given to a job).
bool GHWoRSkinnedBufferMissingHook(PPCRegister& buffer) { return buffer.u32 == 0 && Guarded(); }

// [[midasm_hook]] 0x825591A8 (sub_82558E50, the loop over an object's meshes: r30 = the mesh, r1+96 = the object's
// table, 0 for one without). A mesh with skinned vertices and no buffer: no draw item.
bool GHWoRSkinnedDrawHook(PPCRegister& r1, PPCRegister& r30) {
  uint8_t* base = GuestBase();
  if (!base) {
    return false;
  }
  const uint32_t table = Load(base, r1.u32 + kDrawTable);
  if (!table || !Load(base, r30.u32 + kMeshSkin)) {
    return false;
  }
  const uint32_t entry = table + Load(base, r30.u32 + kMeshEntry) * kEntrySize;
  // A stride of 0: the game draws the mesh's own vertices (sub_82541C60).
  return Load(base, entry) == 0 && *At(base, entry + kEntryStride) != 0 && Guarded();
}

// [[midasm_hook]] 0x821024D0, after the instruction (sub_82101948, once at the boot: r4 = the first ring's size). The
// constructor (sub_82430A60) goes on with no memory when XPhysicalAlloc has none, so the room is looked at first.
void GHWoRSkinnedVertexRingSizeHook(PPCRegister& r4) {
  const uint32_t extra =
      uint32_t(std::clamp<int32_t>(ghwor::GetSettings().skinned_vertex_ring_extra_kb.Get(), 0, 16384)) * 1024;
  if (!extra) {
    return;
  }
  const uint32_t free_mib = ghwor::PhysicalFreeMiB();
  const uint32_t needed_mib = ((r4.u32 + extra) >> 20) + 1 + kPhysicalLeftMiB;
  if (free_mib < needed_mib) {
    REXLOG_WARN("[skinned vertices] {} MiB of physical memory free, {} needed for a larger ring: it keeps the game's "
                "{} KB", free_mib, needed_mib, r4.u32 / 1024);
    return;
  }
  r4.u32 += extra;
  REXLOG_INFO("[skinned vertices] a ring of {} KB ({} more than the game's), {} MiB of physical memory free before it",
              r4.u32 / 1024, extra / 1024, free_mib);
}
