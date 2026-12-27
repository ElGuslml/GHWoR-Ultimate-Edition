// ghwor - a player's update in a song does not read a note that the chart no longer keeps.
//
// The game keeps a song's notes in a ring. Its lookup, sub_821918C0(gems, index), answers 0 for a note older than the
// ring's oldest one (sub_82190FF0). sub_82180BA0, a player's update, asks for the player's first note still in the
// window (+0x180F0) and reads the answer's word 4 (0x82180C58) with no test: a player that far behind ends the game.
// Before the update this asks the same question. When the note is there, always in a normal song, nothing changes.
// When it is gone the player goes on from the oldest note kept: the notes between are neither hit nor counted as
// missed. When that one cannot be read either, the player's update is left out for the frame.
// The fault was found by gangouskhan's GHWoR-PS5, which guards the same place. This is written anew.

#include "chart_guard.h"

#include "keyboard.h"

#include <rex/kernel/thread_state.h>
#include <rex/kernel/title_runtime.h>
#include <rex/logging/log_category.h>
#include <rex/ppc/call.h>
#include <rex/ppc/context.h>
#include <rex/ppc/hook.h>

#include <atomic>
#include <cstdint>
#include <cstring>

REX_IMPORT(__imp__sub_821918C0, GuardNote, uint32_t(uint32_t, uint32_t));
REX_IMPORT(__imp__sub_82190FF0, GuardFirst, uint32_t(uint32_t));

namespace {

constexpr uint32_t kUpdateOff = 0x828B1FC8;  // 1: sub_82180BA0 returns before it reads a note
constexpr uint32_t kGems = 24;               // a player's chart
constexpr uint32_t kHeadNote = 0x180F0;      // its first note still in the window, hit or not
constexpr uint32_t kLogged = 8;

std::atomic<uint32_t> g_moved{0};
std::atomic<uint32_t> g_skipped{0};

uint8_t* Base() {
  rex::kernel::TitleRuntime* runtime = REX_RUNTIME();
  return runtime ? runtime->GetMembase().GetBase() : nullptr;
}
uint32_t Load32(const uint8_t* b, uint32_t a) {
  uint32_t v;
  std::memcpy(&v, b + a, 4);
  return __builtin_bswap32(v);
}
void Store32(uint8_t* b, uint32_t a, uint32_t v) {
  v = __builtin_bswap32(v);
  std::memcpy(b + a, &v, 4);
}

// src/hit_engine.cpp's LiveContext and GuestCall.
PPCContext* LiveContext(const PPCRegister& r1) {
  rex::kernel::ThreadState* thread = rex::kernel::ThreadState::Get();
  PPCContext* ctx = thread ? thread->GetContext() : nullptr;
  return ctx && ctx->r1.u32 + rex::ppc::kRedZone == r1.u32 && r1.u32 > 0x80 ? ctx : nullptr;
}

class GuestCall {
 public:
  explicit GuestCall(PPCContext& live) : live_(live), saved_(live) {}
  ~GuestCall() {
    live_ = saved_;
    live_.fpscr.RestoreGuestBits(saved_.fpscr.csr);
  }
  GuestCall(const GuestCall&) = delete;
  GuestCall& operator=(const GuestCall&) = delete;
  template <typename Function, typename... Args>
  uint32_t operator()(const Function& function, uint8_t* base, Args... args) {
    live_.r1.u64 = saved_.r1.u32 - 0x80;
    return function(live_, base, args...);
  }

 private:
  PPCContext& live_;
  PPCContext saved_;
};

}  // namespace

// [[midasm_hook]] 0x82180BA0: the entry of sub_82180BA0, a player's update in a song (r3 = the player). True leaves
// the update out for this frame.
bool GHWoRSongFrameHook(PPCRegister& r1, PPCRegister& r3) {
  ghwor::MarkSongFrame();
  uint8_t* base = Base();
  PPCContext* ctx = LiveContext(r1);
  const uint32_t player = r3.u32;
  if (!base || !ctx || !player || Load32(base, kUpdateOff) == 1) return false;
  const uint32_t gems = Load32(base, player + kGems);
  if (!gems) return false;

  const int32_t head = int32_t(Load32(base, player + kHeadNote));
  int32_t to = head;
  ghwor::chart_guard::Action action;
  {
    GuestCall call(*ctx);
    // The two reads of the update: word 4 of the note, and the first word of its data unless word 4 is 1.
    auto readable = [&](int32_t index) {
      const uint32_t note = call(GuardNote, base, gems, uint32_t(index));
      return note && (Load32(base, note + 4) == 1 || Load32(base, note + 8));
    };
    action = ghwor::chart_guard::Decide(head, [&] { return int32_t(call(GuardFirst, base, gems)); }, readable, to);
  }
  if (action == ghwor::chart_guard::Action::kLeave) return false;
  if (action == ghwor::chart_guard::Action::kMove) {
    Store32(base, player + kHeadNote, uint32_t(to));
    if (g_moved.fetch_add(1, std::memory_order_relaxed) < kLogged)
      REXLOG_WARN("[chart guard] note {} is no longer kept: the player goes on from note {}", head, to);
    return false;
  }
  if (g_skipped.fetch_add(1, std::memory_order_relaxed) < kLogged)
    REXLOG_WARN("[chart guard] note {} cannot be read (oldest {}): the player waits a frame", head, to);
  return true;
}
