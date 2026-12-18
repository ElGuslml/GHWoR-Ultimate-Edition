// Cloth steps by the real time since its last step (docs/technical/cloth-step.md).
//
// WoR moves its characters' hair and clothes with vertex cloth (.clt, local_docs/90). Each piece's step is a job
// (sub_825F7A88 queues sub_82674D48), run when the character's animation tree marks the frame (sub_82459CB8: its
// byte +0x44). The step advances a fixed 1/30 s: the integration (sub_825F5CB8) gets the constant at 0x820039F4 in f1,
// and the forces (sub_825F60A0) use 30.0 at 0x8200363C as 1/dt. On the console the band members animate every other
// frame of 60, so that was the real time. Here a step also comes with every animated frame, so above 60 FPS the
// cloth ran faster than real time (Gustavo at 160 FPS, 2026-12-01: the hair "more natural" at 60).
//
// The fix: each piece's step gets the real time since that piece's last step, at most 1/30 s (the game's own step,
// after a pause or a load) and at least 1/500 s. GHWoRClothStepHook measures it as the job starts; GHWoRClothDtHook
// puts it in f1 at both calls of the integration; GHWoRClothRateHook points the forces at a float of this thread
// holding 1/dt instead of the shared 30.0. The jobs run on the job workers, so the step and its float are the
// thread's own. ghwor_cloth_real_time = false: the game's own fixed step.

#include "settings.h"
#include <rex/ppc/hook.h>
#include <rex/logging/log_category.h>
#include <rex/ppc/context.h>
#include <rex/kernel/heap.h>
#include <rex/kernel/title_runtime.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <unordered_map>


namespace {

constexpr double kGameStep = 1.0 / 30.0;  // the game's step (0x820039F4); never more than it
constexpr double kShortestStep = 1.0 / 500.0;

std::mutex g_mutex;
std::unordered_map<uint32_t, std::chrono::steady_clock::time_point> g_last;  // a piece's last step

thread_local bool t_active = false;
thread_local double t_step = kGameStep;
thread_local uint32_t t_rate = 0;  // this thread's guest float (16-byte aligned): 1/dt for the forces

// The steps' interval over windows of kWindow steps, logged when it changes by a quarter from the last one logged
// (the lobby and a song step at different rates).
std::atomic<uint32_t> g_window_steps{0};
std::atomic<uint64_t> g_window_us{0};
std::atomic<uint32_t> g_logged_us{0};
constexpr uint32_t kWindow = 1000;

uint8_t* GuestBase() {
  rex::kernel::TitleRuntime* runtime = REX_RUNTIME();
  return runtime ? runtime->GetMembase().GetBase() : nullptr;
}

void StoreBEFloat(uint8_t* p, float f) {
  uint32_t u;
  std::memcpy(&u, &f, 4);
  p[0] = uint8_t(u >> 24);
  p[1] = uint8_t(u >> 16);
  p[2] = uint8_t(u >> 8);
  p[3] = uint8_t(u);
}

}  // namespace

// [[midasm_hook]] 0x82674D5C (hooks/cloth_step.toml; sub_82674D48, the piece's step job): r31 = the piece.
void GHWoRClothStepHook(PPCRegister& r31) {
  t_active = false;
  if (!ghwor::GetSettings().cloth_real_time.Get()) {
    return;
  }
  const auto now = std::chrono::steady_clock::now();
  double step = kGameStep;
  bool first = true;
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    auto [it, added] = g_last.try_emplace(r31.u32, now);
    if (!added) {
      step = std::chrono::duration<double>(now - it->second).count();
      it->second = now;
      first = false;
    }
  }
  step = std::clamp(step, kShortestStep, kGameStep);
  uint8_t* base = GuestBase();
  if (!t_rate) {
    rex::kernel::TitleRuntime* runtime = REX_RUNTIME();
    const uint32_t block = runtime ? runtime->GetGuestHeap().SystemHeapAlloc(32) : 0;
    t_rate = block ? (block + 15) & ~15u : 0;
  }
  if (!base || !t_rate) {
    return;
  }
  StoreBEFloat(base + t_rate, float(1.0 / step));
  t_step = step;
  t_active = true;
  if (!first) {
    g_window_us.fetch_add(uint64_t(step * 1e6), std::memory_order_relaxed);
    if (g_window_steps.fetch_add(1, std::memory_order_relaxed) + 1 == kWindow) {
      const uint32_t us = uint32_t(g_window_us.exchange(0, std::memory_order_relaxed) / kWindow);
      g_window_steps.store(0, std::memory_order_relaxed);
      const uint32_t logged = g_logged_us.load(std::memory_order_relaxed);
      if (!logged || us * 4 < logged * 3 || us * 4 > logged * 5) {
        g_logged_us.store(us, std::memory_order_relaxed);
        REXLOG_INFO("[cloth] a piece steps every {:.2f} ms on average over {} steps (the game's own step {:.2f} ms): "
                    "each step advances that real time",
                    us / 1000.0, kWindow, kGameStep * 1000.0);
      }
    }
  }
}

// [[midasm_hook]] 0x825F60E0, after it (sub_825F60A0, the forces: r7 = 0x8200363C, 30.0 as 1/dt).
void GHWoRClothRateHook(PPCRegister& r7) {
  if (t_active) {
    r7.u64 = t_rate;
  }
}

// [[midasm_hook]] 0x82674D90 and 0x82674DBC, after them (sub_82674D48: f1 = 1/30 s for the integration).
void GHWoRClothDtHook(PPCRegister& f1) {
  if (t_active) {
    f1.f64 = double(float(t_step));
  }
}
