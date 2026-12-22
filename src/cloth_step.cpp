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
//
// What a step starts from (GHWoRClothMotionHook, src/cloth_motion.h; local_docs/184 section 5; ghwor_cloth_follows_cuts):
//   - A free particle keeps no speed, only the distance of its last step. Steps are not all as long here, so that
//     distance is made this step's: after a long step a short one threw the hair on at several times its speed.
//   - At a clip's start or end the character is in another pose, up to a metre away, from one step to the next. The pins
//     went there and the rest stayed: the edges pulled the hair over in one step, and the pull became speed. The hair
//     goes along with its pins there.
//   - The hair and clothes the launcher imports (its .clt files' mark: ImportedPiece) have a gravity of -6 in the file,
//     where most of WoR's own have -9.81, and nothing in the game's step slows a swing down: they looked weightless
//     (Zakk Wylde's beard). They get ghwor_cloth_imported_weight, in percent of the file's gravity, and
//     ghwor_cloth_imported_damping. WoR's own pieces keep theirs.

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
#include <vector>

#include "cloth_motion.h"


namespace {

constexpr double kGameStep = 1.0 / 30.0;  // the game's step (0x820039F4); never more than it
constexpr double kShortestStep = 1.0 / 500.0;

std::mutex g_mutex;
struct LastStep {
  std::chrono::steady_clock::time_point time;
  double step = 0.0;  // its length, s; 0: none yet
};
std::unordered_map<uint32_t, LastStep> g_last;  // a piece's last step

thread_local bool t_active = false;
thread_local double t_step = kGameStep;
thread_local double t_last_step = 0.0;  // the piece's step before this one, 0 when there is none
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
  t_step = t_last_step = kGameStep;
  if (!ghwor::GetSettings().cloth_real_time.Get()) {
    return;
  }
  const auto now = std::chrono::steady_clock::now();
  double step = kGameStep, last_step = 0.0;
  bool first = true;
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    auto [it, added] = g_last.try_emplace(r31.u32, LastStep{now, 0.0});
    if (!added) {
      step = std::chrono::duration<double>(now - it->second.time).count();
      first = false;
    }
    step = std::clamp(step, kShortestStep, kGameStep);
    last_step = it->second.step;
    it->second = {now, step};
  }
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
  t_last_step = last_step;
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

namespace {

uint32_t Load32(const uint8_t* p) {
  return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3];
}
float LoadBEFloat(const uint8_t* p) {
  const uint32_t u = Load32(p);
  float f;
  std::memcpy(&f, &u, 4);
  return f;
}

// A piece the launcher's importer made (hair_cloth.cpp's WritePiece): its header's two unread words as it writes them
// (9754.0, 0.25), 8 iterations, and an edge's last word FEFEFEFE. None of WoR's 332 pieces has all of them.
bool ImportedPiece(const uint8_t* base, const uint8_t* piece) {
  const uint32_t edges = Load32(piece + 0x28);
  return Load32(piece) == 8 && LoadBEFloat(piece + 4) == 9754.0f && LoadBEFloat(piece + 8) == 0.25f &&
         Load32(piece + 0x0C) == 0 && Load32(piece + 0x10) == 0 && Load32(piece + 0x24) != 0 && edges &&
         Load32(base + edges + 12) == 0xFEFEFEFEu;
}

std::atomic<uint32_t> g_cuts_logged{0};

}  // namespace

// [[midasm_hook]] 0x82674D74 (sub_82674D48, after bl sub_82674C90, which makes the piece's pointers the job's own): r31 =
// the piece (+0x14 the particles' count, +0x18 the particles, 0x60 bytes each: +0x00 the place, +0x10 the one before the
// last step, +0x50 the inverse mass, 0 = pinned; +0x50 the piece's gravity). The pins are already where their bones are
// (sub_825F6770), their +0x10 still where they were.
void GHWoRClothMotionHook(PPCRegister& r31) {
  const auto& settings = ghwor::GetSettings();
  if (!settings.cloth_follows_cuts.Get()) return;
  uint8_t* base = GuestBase();
  if (!base || !r31.u32) return;
  const uint8_t* piece = base + r31.u32;
  const uint32_t count = Load32(piece + 0x14), at = Load32(piece + 0x18);
  if (!count || count > 4096 || !at) return;
  static thread_local std::vector<ghwor::cloth::Particle> particles;
  particles.resize(count);
  for (uint32_t i = 0; i < count; ++i) {
    const uint8_t* p = base + at + 0x60 * i;
    ghwor::cloth::Particle& q = particles[i];
    for (int k = 0; k < 3; ++k) {
      q.pos[k] = LoadBEFloat(p + 4 * k);
      q.prev[k] = LoadBEFloat(p + 0x10 + 4 * k);
    }
    q.pinned = LoadBEFloat(p + 0x50) == 0.0f;
  }
  ghwor::cloth::Step step{t_step, t_last_step, 0.0, {}};
  if (ImportedPiece(base, piece)) {
    step.damping = std::clamp(settings.cloth_imported_damping.Get(), 0.0, 60.0);
    const double more = std::clamp(settings.cloth_imported_weight.Get(), 0, 400) / 100.0 - 1.0;
    for (int k = 0; k < 3; ++k) step.pull[k] = LoadBEFloat(piece + 0x50 + 4 * k) * more;
  }
  const bool cut = ghwor::cloth::Prepare(particles, step);
  for (uint32_t i = 0; i < count; ++i) {
    const ghwor::cloth::Particle& q = particles[i];
    if (q.pinned) continue;
    uint8_t* p = base + at + 0x60 * i;
    for (int k = 0; k < 3; ++k) {
      if (cut) StoreBEFloat(p + 4 * k, float(q.pos[k]));
      StoreBEFloat(p + 0x10 + 4 * k, float(q.prev[k]));
    }
  }
  if (cut && g_cuts_logged.fetch_add(1, std::memory_order_relaxed) < 6) {
    REXLOG_INFO("[cloth] a cut: a piece of {} particles goes along with its character ({:.1f} ms step)", count,
                t_step * 1000.0);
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
