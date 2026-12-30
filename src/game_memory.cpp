// The game's memory: more room than the console had (docs/technical/game-memory.md, local_docs/119).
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
//
// The animations' memories of a frame (sub_82439790, once at the boot; InitAnimSystem's animjqsize, 1,255 KB) are three,
// emptied at the start of every frame (sub_82439960): 0x829DACF8, the animation trees' nodes (two halves of 109,200
// bytes, one a frame); 0x829DACFC, the jobs (160 bytes each, 52,480 in all); 0x829DAD00, the poses (6 KB each,
// 1,007,088 in all, 163 poses). Nothing checks for a full one. On the console two of the band's members are posed in the
// even frames and two in the odd ones; with the scene and the band whole in every frame (src/split_render.cpp) a busy
// venue filled the poses' memory a few seconds after a jump into a song: a node got no pose, and the game closed in
// sub_8243A930, which writes to the pose's field +4872 (guest 0x1308). The three are twice as large here, so what an
// even and an odd frame take together fits; only the CPU reads them, so they go to the guest's virtual memory as well
// (local_docs/238).
//
// The engine asks in one place whether a pointer is its own, by the block's bounds alone (sub_823914D8): the queue of
// what is deleted a few frames later (sub_824335C0, once a frame), for the queue's element and for what it deletes.
// An element outside the block was taken off the queue with nothing deleted. With songs of the player's own the small
// pools lie outside (src/clonehero_songs.cpp), the elements with them, so no model's pieces were ever freed: the
// 5,000 material blocks of sub_8266A648, whose list has no check, ran out after some 200 changes in the Rocker
// Creator, and the game wrote over other memory and crashed. AddEngineMemory names every block of ours, and
// GHWoREngineMemoryHook answers for them.

#include "game_memory.h"

#include "guest_qb.h"

#include "settings.h"
#include <rex/ppc/hook.h>
#include <rex/logging/log_category.h>
#include <rex/ppc/context.h>
#include <rex/kernel/heap.h>
#include <rex/kernel/thread_state.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace guest_qb;

constexpr uint32_t kMiB = 1024 * 1024;

// The heaps moved out of the block: the CPU reads them only (see the header). heap_win_lose_anim is cut from
// heap_musician_anim and the anim pools from heap_animnode, so they follow their parents. heap_ghwor_colors is ours, the
// players' copies of the notes' materials (src/player_gem_colors.cpp); animation_frame is no heap's name but the
// animations' memories of a frame (GHWoRAnimationMemoryHook).
constexpr std::string_view kVirtualHeaps[] = {"heap_song", "heap_musician_anim", "heap_animnode", "heap_skeleton",
                                              "heap_ghwor_colors", "animation_frame"};
// InitAnimSystem's size as the engine rounds it (sub_82439790: & ~0x1FFF): added once more, each memory doubles.
constexpr uint32_t kAnimationRound = 0x1FFF;
bool g_animation_doubled = false;  // the boot's thread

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

// The guest's address space, from the guest thread the hook runs on (SDK 0.13: the title's GuestMemory keeps it
// private, the thread's state carries it); null on a thread without one.
rex::kernel::GuestAddressSpace* AddressSpace() {
  rex::kernel::ThreadState* thread = rex::kernel::ThreadState::Get();
  return thread ? thread->GetAddressSpace() : nullptr;
}

uint32_t PhysicalFreeMiB() {
  rex::kernel::GuestAddressSpace* memory = AddressSpace();
  if (!memory) {
    return 0;
  }
  auto* heap = memory->GetPhysicalHeap();
  return heap ? uint32_t(uint64_t(heap->GetUnreservedPageCount()) * heap->GetPageSize() / kMiB) : 0;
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
  rex::kernel::GuestAddressSpace* memory = AddressSpace();
  if (!memory) {
    return 0;
  }
  auto* heap = memory->LookupHeap(0x40000000);
  const uint32_t rounded = (size + 0xFFFF) & ~0xFFFFu;
  uint32_t address = 0;
  if (!heap ||
      !heap->Alloc(rounded, 0x10000, rex::kernel::kMemoryAllocationReserve | rex::kernel::kMemoryAllocationCommit,
                   rex::kernel::kMemoryProtectRead | rex::kernel::kMemoryProtectWrite, false, &address)) {
    REXLOG_WARN("[game memory] {}: no {} bytes of virtual memory; the heap stays in the game's block",
                kVirtualHeaps[index], rounded);
    return 0;
  }
  if (b.address) {
    ghwor::RemoveEngineMemory(b.address);
    heap->Release(b.address);  // the old one was smaller
  }
  ghwor::AddEngineMemory(address, rounded);
  b = {std::string(kVirtualHeaps[index]), address, rounded, true};
  return address;
}

}  // namespace

namespace ghwor {
namespace {

struct Range {
  uint32_t begin, end;
};
std::mutex g_engine_memory_lock;
std::vector<Range> g_engine_memory;  // a handful

}  // namespace

void AddEngineMemory(uint32_t address, uint32_t size) {
  std::lock_guard lock(g_engine_memory_lock);
  g_engine_memory.push_back({address, address + size});
}

void RemoveEngineMemory(uint32_t address) {
  std::lock_guard lock(g_engine_memory_lock);
  std::erase_if(g_engine_memory, [address](const Range& range) { return range.begin == address; });
}

uint32_t PhysicalFreeMiB() { return ::PhysicalFreeMiB(); }

}  // namespace ghwor

// [[midasm_hook]] 0x823914FC (sub_823914D8, "is this pointer the engine's", at its `li r3,0`: r4, the pointer, is outside
// the block). One in memory of ours is the engine's too: 1, and return.
bool GHWoREngineMemoryHook(PPCRegister& r3, PPCRegister& r4) {
  std::lock_guard lock(ghwor::g_engine_memory_lock);
  for (const ghwor::Range& range : ghwor::g_engine_memory) {
    if (r4.u32 >= range.begin && r4.u32 < range.end) {
      r3.u64 = 1;
      return true;
    }
  }
  return false;
}

// [[midasm_hook]] 0x82392AA0, after `addis r29,r3,-192` (sub_82392A08: r29 = the block's size, 372 MiB - 12 MiB,
// before XPhysicalAlloc).
void GHWoRMemoryRegionHook(PPCRegister& r29) {
  const int32_t mb = std::clamp<int32_t>(ghwor::GetSettings().memory_region_extra_mb.Get(), 0, 48);
  const uint32_t before = r29.u32;
  r29.u32 += uint32_t(mb) * kMiB;
  REXLOG_INFO("[game memory] the game's block: {} MiB + {} MiB = {} MiB (physical memory free before it: {} MiB)",
              before / kMiB, mb, r29.u32 / kMiB, PhysicalFreeMiB());
}

// [[midasm_hook]] 0x82392AC4, after XPhysicalAlloc (r3 = the block or 0).
void GHWoRMemoryRegionAllocatedHook(PPCRegister& r3) {
  if (!r3.u32) {
    REXLOG_ERROR("[game memory] the game's block could not be allocated (ghwor_memory_region_extra_mb {}): lower it",
                 ghwor::GetSettings().memory_region_extra_mb.Get());
    return;
  }
  REXLOG_INFO("[game memory] the game's block at {:08X}; physical memory free after it: {} MiB", r3.u32,
              PhysicalFreeMiB());
}

// [[midasm_hook]] 0x824EDE78 (MemInitHeap, sub_824EDDA8, at its call of sub_82392C68 with the heap's description at
// r1+96: +12 the name, a string (MemInitHeap name = "heap_zones"), +20 the size; a branch target, both paths).
// heap_zones gets ghwor_zone_heap_extra_mb more (local_docs/110) and heap_downloads ghwor_downloads_heap_extra_mb
// (local_docs/159); a heap of kVirtualHeaps is marked for the region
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
    const int32_t mb = std::clamp<int32_t>(ghwor::GetSettings().zone_heap_extra_mb.Get(), 0, 16);
    if (mb > 0) {
      S32(base, r1.u32 + 116, size + uint32_t(mb) * kMiB);
      REXLOG_INFO("[imported venues] heap_zones: {} + {} MiB = {} bytes", size, mb, size + uint32_t(mb) * kMiB);
    }
    return;
  }
  if (name == "heap_downloads") {
    const int32_t mb = std::clamp<int32_t>(ghwor::GetSettings().downloads_heap_extra_mb.Get(), 0, 16);
    if (mb > 0) {
      S32(base, r1.u32 + 116, size + uint32_t(mb) * kMiB);
      REXLOG_INFO("[game memory] heap_downloads: {} + {} MiB = {} bytes (the launcher's index of every package)",
                  size, mb, size + uint32_t(mb) * kMiB);
    }
    return;
  }
  if (!ghwor::GetSettings().memory_virtual_heaps.Get() || !size) {
    return;
  }
  const int index = VirtualIndex(name);
  if (index < 0) {
    return;
  }
  uint32_t new_size = size;
  if (name == "heap_song") {
    new_size = std::max(size, uint32_t(std::clamp<int32_t>(ghwor::GetSettings().song_heap_mb.Get(), 9, 256)) * kMiB);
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

// [[midasm_hook]] 0x8250BF58 (InitAnimSystem, sub_8250BEE8, at `bl sub_82439790`: r3 = the size of the animations'
// memories of a frame). Twice as large, in the guest's virtual memory (the region object's allocation that follows).
void GHWoRAnimationMemoryHook(PPCRegister& r3) {
  g_animation_doubled = false;
  if (!ghwor::GetSettings().memory_virtual_heaps.Get() || r3.u32 <= kAnimationRound) {
    return;
  }
  r3.u32 += r3.u32 & ~kAnimationRound;
  t_pending = VirtualIndex("animation_frame");
  t_pending_size = r3.u32;
  g_animation_doubled = true;
}

// [[midasm_hook]] 0x8243983C, 0x824398A0, after the instruction (sub_82439790: r31 = the size of the jobs' memory,
// 52,480, and of the poses', 1,007,080; the nodes' two halves get the rest).
void GHWoRAnimationPoolHook(PPCRegister& r31) {
  if (g_animation_doubled) r31.u32 *= 2;
}
