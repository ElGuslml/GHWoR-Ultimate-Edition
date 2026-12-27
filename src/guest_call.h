// ghwor - the game's code called from a hook, on the thread's own guest context.
#pragma once

#include <rex/kernel/heap.h>
#include <rex/kernel/thread_state.h>
#include <rex/ppc/call.h>
#include <rex/ppc/context.h>

#include <cstdint>

namespace ghwor {

// Calls of the game's functions (REX_IMPORT) from a midasm hook that takes r1. The hook's r1 is a copy: the live context
// is the one whose r1 is kRedZone lower (the SDK fork's change 144). Each call's frames start kCallFrame below it, and
// the whole context with its floating-point state is handed back as it was when the object is gone.
//
//   GuestCall call(r1);
//   if (!call) return;  // a context the SDK made for a call of its own: the game's code is not called
//   call(Function, args...);
class GuestCall {
 public:
  explicit GuestCall(const PPCRegister& r1) {
    rex::kernel::ThreadState* thread = rex::kernel::ThreadState::Get();
    PPCContext* live = thread ? thread->GetContext() : nullptr;
    rex::kernel::GuestAddressSpace* memory = thread ? thread->GetAddressSpace() : nullptr;
    if (!live || !memory || live->r1.u32 + rex::ppc::kRedZone != r1.u32 || r1.u32 <= 2 * kCallFrame) return;
    live_ = live;
    base_ = memory->GetVirtualMembase();
    saved_ = *live;
  }
  ~GuestCall() {
    if (!live_) return;
    *live_ = saved_;
    live_->fpscr.RestoreGuestBits(saved_.fpscr.csr);
  }
  GuestCall(const GuestCall&) = delete;
  GuestCall& operator=(const GuestCall&) = delete;

  explicit operator bool() const { return live_ != nullptr; }

  // Free guest memory for what a function takes by address, above the callee's frame: `offset` below kCallFrame.
  uint32_t Scratch(uint32_t offset) const { return saved_.r1.u32 - offset; }

  template <typename Function, typename... Args>
  auto operator()(const Function& function, Args... args) {
    live_->r1.u64 = saved_.r1.u32 - kCallFrame;
    return function(*live_, base_, args...);
  }

 private:
  static constexpr uint32_t kCallFrame = 0x80;

  PPCContext* live_ = nullptr;
  uint8_t* base_ = nullptr;
  PPCContext saved_;
};

}  // namespace ghwor
