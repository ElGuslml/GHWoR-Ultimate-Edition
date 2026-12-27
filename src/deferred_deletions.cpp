// ghwor - the game's deferred deletions run with songs of the player's own.
//
// The game retires materials while playing through a queue that deletes each some frames later (sub_824335C0). Before
// each entry it asks sub_823914D8 whether the entry's address is the memory manager's, and that function only knows the
// game's block. With songs of the player's own the small pools lie outside it (GHWoRSmallPoolRegionHook,
// src/clonehero_songs.cpp), so every entry was taken off the queue without being deleted, and its memory was never
// given back: about 1.2 MB of small items an hour, until the pools ran out. sub_823914D8 now answers yes for the pools'
// region too. What frees an entry, sub_823916A0, has always known the region (sub_82391338).
// Found by upstream's pull request 63 (ElGuslml/GHWoR-Ultimate-Edition); the setting and the count are this port's.
//
// Every 30 s with songs of the player's own the log tells what the queue did and how much of the small pools is in use:
// in use must not grow from song to song.

#include "guest_qb.h"
#include "settings.h"

#include <rex/logging/log_category.h>
#include <rex/ppc/context.h>
#include <rex/ppc/hook.h>

#include <atomic>
#include <chrono>
#include <cstdint>

REX_EXTERN(__imp__sub_823914D8);
REX_EXTERN(__imp__sub_824335C0);

namespace {

using guest_qb::L32;

constexpr uint32_t kRegionBegin = 1632, kRegionEnd = 1636;  // of the memory manager: the small pools' region
constexpr uint32_t kQueue = 0x828615E0;                     // the queue's own node: +4 the first entry's
constexpr uint32_t kSmallPools = 0x8297E740;                // the 32 small pools
constexpr uint32_t kPoolInUse = 100, kPoolItemSize = 96;
constexpr uint32_t kMostWaiting = 100000;  // a longer list is a broken one: stop counting

std::atomic<uint64_t> g_taken{0};
std::atomic<int64_t> g_next_log{0};
std::atomic<bool> g_region_asked{false};

uint32_t Waiting(const uint8_t* base) {
  uint32_t count = 0;
  for (uint32_t node = L32(base, kQueue + 4); node && node != kQueue && count < kMostWaiting; node = L32(base, node + 4)) ++count;
  return count;
}

void Log(const uint8_t* base, uint32_t waiting) {
  const int64_t now = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
  int64_t next = g_next_log.load(std::memory_order_relaxed);
  if (now < next || !g_next_log.compare_exchange_strong(next, now + 30)) return;
  uint64_t bytes = 0, items = 0;
  for (uint32_t i = 0; i < 32; ++i) {
    const uint32_t pool = L32(base, kSmallPools + 4 * i);
    if (!pool) continue;
    const uint32_t in_use = L32(base, pool + kPoolInUse);
    items += in_use, bytes += uint64_t(in_use) * L32(base, pool + kPoolItemSize);
  }
  REXLOG_INFO("[deletions] {} {} since the start, {} waiting; the small pools: {} items in use, {:.2f} MB", g_taken.load(),
              ghwor::GetSettings().deferred_deletions.Get() ? "deleted" : "dropped", waiting, items, bytes / 1e6);
}

}  // namespace

// (the memory manager, an address): whether the address is the memory manager's. Only the queue asks.
REX_HOOK_RAW(sub_823914D8) {
  const uint32_t manager = ctx.r3.u32, address = ctx.r4.u32;
  __imp__sub_823914D8(ctx, base);
  if (ctx.r3.u32 || !manager) return;
  const uint32_t begin = L32(base, manager + kRegionBegin), end = L32(base, manager + kRegionEnd);
  if (!begin || address < begin || address >= end) return;
  g_region_asked.store(true, std::memory_order_relaxed);
  if (ghwor::GetSettings().deferred_deletions.Get()) ctx.r3.u64 = 1;
}

// The queue's turn.
REX_HOOK_RAW(sub_824335C0) {
  const uint32_t before = Waiting(base);
  __imp__sub_824335C0(ctx, base);
  if (!before) return;
  const uint32_t after = Waiting(base);
  if (after < before) g_taken.fetch_add(before - after, std::memory_order_relaxed);
  if (g_region_asked.load(std::memory_order_relaxed)) Log(base, after);
}
