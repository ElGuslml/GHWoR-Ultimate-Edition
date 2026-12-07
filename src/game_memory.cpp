// The game's memory: more room than the console had (docs/game-memory.md, local_docs/119).
//
// The engine takes all of its memory at the boot as one block: the memory manager's init (sub_82392A08) asks
// sub_820D0430 for 372 MiB, takes 12 MiB off and allocates the rest, 360 MiB, with XPhysicalAlloc. Every heap is a
// window [base, top) cut from it (MemInitHeap -> sub_82392C68 -> the region object sub_82567940, which allocates its
// base from the heap the script pushed), and what no heap takes is the bottom-up heap's. The console's 512 MiB held
// the system and the executable too; here the executable lives in its own range and about 64 MiB of the 512 MiB
// physical space stay free through a song (local_docs/110). The GPU and the XMA decoder address that physical space
// only, so it is a hard ceiling for what they read.
//
// Two changes:
// - The block is ghwor_memory_region_extra_mb larger (after `addis r29,r3,-192`, 0x82392AA0): the bottom-up heap gets
//   it, the heap that also takes a song pak larger than its heap.
// - The heaps whose data only the CPU reads (the song pak and the song's script arrays, the musicians' animations, the
//   anim nodes and skeletons) get their base from the guest's virtual memory (0x40000000-0x7EFFFFFF, about 1 GiB the
//   game never uses, outside the 512 MiB physical space), not from the block: the block keeps what they took for the
//   others. heap_song is ghwor_song_heap_mb large there (the console's 9 MB + 20 KB): GH Metallica's songs with their
//   capture are 19-27 MB, and a pak larger than its heap took the bottom-up heap. On PS3, whose heaps the engine splits
//   into main and video memory, these heaps have no video part; their paks are loaded with no_vram and hold
//   animations, notes and scripts (every song pak of WoR's disc and of the imported songs read: no texture).
//
// A heap's allocations carry a header naming the heap that owns them (sub_823916A0 frees through it), so a heap whose
// base lies elsewhere works as any other. Only the region object's own base is freed through the parent
// (sub_82567AE8): that free is skipped for ours, and the block is kept for the next heap of the same name (heap_song
// is made again after the career's ending).

#include "guest_qb.h"

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/ppc/context.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xmemory.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>
#include <string_view>

REXCVAR_DECLARE(int32_t, ghwor_zone_heap_extra_mb);

REXCVAR_DEFINE_INT32(ghwor_memory_region_extra_mb, 32, "GHWoR",
                     "MiB added to the game's memory block (360 MiB on the console) at the boot, taken from the 512 "
                     "MiB physical space the console's system and executable used (about 64 MiB of it stays free "
                     "through a song here): the bottom-up heap gets them; 0-48, 0 = the console's size");
REXCVAR_DEFINE_BOOL(ghwor_memory_virtual_heaps, true, "GHWoR",
                    "The heaps only the CPU reads (the song's, the musicians' animations, anim nodes, skeletons) take "
                    "their memory from the guest's virtual memory, outside the 512 MiB physical space, not from the "
                    "game's block, which keeps that room for the others; false = every heap in the block, as on the "
                    "console");
REXCVAR_DEFINE_INT32(ghwor_song_heap_mb, 64, "GHWoR",
                     "MiB of heap_song (the song pak with its animations, the song's arrays; 9 MB on the console) "
                     "when it is in the guest's virtual memory (ghwor_memory_virtual_heaps): a larger song pak no "
                     "longer takes the bottom-up heap; 9-256");

namespace {

using namespace guest_qb;

constexpr uint32_t kMiB = 1024 * 1024;

// The heaps moved out of the block: the CPU reads them only (see the header). heap_win_lose_anim is cut from
// heap_musician_anim and the anim pools from heap_animnode, so they follow their parents.
constexpr std::string_view kVirtualHeaps[] = {"heap_song", "heap_musician_anim", "heap_animnode", "heap_skeleton"};

struct Block {
  std::string name;
  uint32_t address = 0;
  uint32_t size = 0;
  bool in_use = false;
};

std::mutex g_lock;
Block g_blocks[std::size(kVirtualHeaps)];
// The heap MemInitHeap is creating, for the region object's allocation that follows on the same thread.
thread_local int t_pending = -1;
thread_local uint32_t t_pending_size = 0;

int VirtualIndex(std::string_view name) {
  for (size_t i = 0; i < std::size(kVirtualHeaps); ++i) {
    if (kVirtualHeaps[i] == name) {
      return int(i);
    }
  }
  return -1;
}

uint32_t PhysicalFreeMiB() {
  rex::system::KernelState* kernel = rex::system::kernel_state();
  if (!kernel || !kernel->memory()) {
    return 0;
  }
  auto* heap = kernel->memory()->GetPhysicalHeap();
  return heap ? uint32_t(uint64_t(heap->unreserved_page_count()) * heap->page_size() / kMiB) : 0;
}

// A block of the guest's virtual memory (64 KB pages), kept for the heap's name.
uint32_t TakeBlock(int index, uint32_t size) {
  std::lock_guard lock(g_lock);
  Block& b = g_blocks[index];
  if (b.address && b.size >= size && !b.in_use) {
    b.in_use = true;
    return b.address;
  }
  if (b.in_use) {
    return 0;  // a second heap of the name alive at once: in the block as the console
  }
  rex::system::KernelState* kernel = rex::system::kernel_state();
  if (!kernel || !kernel->memory()) {
    return 0;
  }
  auto* heap = kernel->memory()->LookupHeap(0x40000000);
  const uint32_t rounded = (size + 0xFFFF) & ~0xFFFFu;
  uint32_t address = 0;
  if (!heap ||
      !heap->Alloc(rounded, 0x10000, rex::memory::kMemoryAllocationReserve | rex::memory::kMemoryAllocationCommit,
                   rex::memory::kMemoryProtectRead | rex::memory::kMemoryProtectWrite, false, &address)) {
    REXLOG_WARN("[game memory] {}: no {} bytes of virtual memory; the heap stays in the game's block",
                kVirtualHeaps[index], rounded);
    return 0;
  }
  if (b.address) {
    heap->Release(b.address);  // the old one was smaller
  }
  b = {std::string(kVirtualHeaps[index]), address, rounded, true};
  return address;
}

}  // namespace

// [[midasm_hook]] 0x82392AA0, after `addis r29,r3,-192` (sub_82392A08: r29 = the block's size, 372 MiB - 12 MiB,
// before XPhysicalAlloc).
void GHWoRMemoryRegionHook(PPCRegister& r29) {
  const int32_t mb = std::clamp<int32_t>(REXCVAR_GET(ghwor_memory_region_extra_mb), 0, 48);
  const uint32_t before = r29.u32;
  r29.u32 += uint32_t(mb) * kMiB;
  REXLOG_INFO("[game memory] the game's block: {} MiB + {} MiB = {} MiB (physical memory free before it: {} MiB)",
              before / kMiB, mb, r29.u32 / kMiB, PhysicalFreeMiB());
}

// [[midasm_hook]] 0x82392AC4, after XPhysicalAlloc (r3 = the block or 0).
void GHWoRMemoryRegionAllocatedHook(PPCRegister& r3) {
  if (!r3.u32) {
    REXLOG_ERROR("[game memory] the game's block could not be allocated (ghwor_memory_region_extra_mb {}): lower it",
                 REXCVAR_GET(ghwor_memory_region_extra_mb));
    return;
  }
  REXLOG_INFO("[game memory] the game's block at {:08X}; physical memory free after it: {} MiB", r3.u32,
              PhysicalFreeMiB());
}

// [[midasm_hook]] 0x824EDE78 (MemInitHeap, sub_824EDDA8, at its call of sub_82392C68 with the heap's description at
// r1+96: +12 the name, a string (MemInitHeap name = "heap_zones"), +20 the size; a branch target, both paths).
// heap_zones gets ghwor_zone_heap_extra_mb more (local_docs/110); a heap of kVirtualHeaps is marked for the region
// object's allocation that follows (and heap_song gets its size).
void GHWoRMemInitHeapHook(PPCRegister& r1) {
  t_pending = -1;
  uint8_t* base = GuestBase();
  if (!base) {
    return;
  }
  const uint32_t name_address = L32(base, r1.u32 + 108);
  if (!name_address) {
    return;
  }
  const std::string_view name(reinterpret_cast<const char*>(base + name_address));
  const uint32_t size = L32(base, r1.u32 + 116);
  if (name == "heap_zones") {
    const int32_t mb = std::clamp<int32_t>(REXCVAR_GET(ghwor_zone_heap_extra_mb), 0, 16);
    if (mb > 0) {
      S32(base, r1.u32 + 116, size + uint32_t(mb) * kMiB);
      REXLOG_INFO("[imported venues] heap_zones: {} + {} MiB = {} bytes", size, mb, size + uint32_t(mb) * kMiB);
    }
    return;
  }
  if (!REXCVAR_GET(ghwor_memory_virtual_heaps) || !size) {
    return;
  }
  const int index = VirtualIndex(name);
  if (index < 0) {
    return;
  }
  uint32_t new_size = size;
  if (name == "heap_song") {
    new_size = std::max(size, uint32_t(std::clamp<int32_t>(REXCVAR_GET(ghwor_song_heap_mb), 9, 256)) * kMiB);
    S32(base, r1.u32 + 116, new_size);
  }
  t_pending = index;
  t_pending_size = new_size;
}

// [[midasm_hook]] 0x82567988 (the region object's constructor sub_82567940, at `bl sub_82392380`: r30 = its size
// rounded down to 16, allocated from the pushed heap). For a heap of kVirtualHeaps: r3 = a block of virtual memory
// and the call skipped (jump to 0x8256798C).
bool GHWoRHeapBaseHook(PPCRegister& r3, PPCRegister& r30) {
  const int index = t_pending;
  t_pending = -1;
  if (index < 0 || r30.u32 == 0 || r30.u32 > t_pending_size) {
    return false;
  }
  const uint32_t address = TakeBlock(index, r30.u32);
  if (!address) {
    return false;
  }
  REXLOG_INFO("[game memory] {}: {} bytes in the guest's virtual memory at {:08X} (not in the game's block)",
              kVirtualHeaps[index], r30.u32, address);
  r3.u32 = address;
  return true;
}

// [[midasm_hook]] 0x82567B18 (the region object's destructor sub_82567AE8, before it frees its base through the parent
// heap: r31 = the object, +4 the base). Ours is kept for the next heap of its name (jump to 0x82567B24).
bool GHWoRHeapBaseFreeHook(PPCRegister& r31) {
  uint8_t* base = GuestBase();
  if (!base) {
    return false;
  }
  const uint32_t address = L32(base, r31.u32 + 4);
  std::lock_guard lock(g_lock);
  for (Block& b : g_blocks) {
    if (b.address && b.address == address) {
      b.in_use = false;
      REXLOG_INFO("[game memory] {}: deleted; its virtual memory kept for the next", b.name);
      return true;
    }
  }
  return false;
}
