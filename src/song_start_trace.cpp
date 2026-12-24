// ghwor - what becomes of a song's notes as its pak loads, in the log.
//
// SongFileManager (0x828B64B0) has a table of the loaded songs' notes: +144 / +148 its buckets of 12 bytes (+4 the list's
// ends, +8 its first node; a node: +4 the next, +8 the song's key, +12 the notes). A pak's notes file puts itself there
// (sub_8242FE10), at most four. The look-up (sub_821AE590) has no answer for a song that is not there: the game goes on
// with whatever address the stack holds. It was the suspect for a song added while the game runs, which stops as it
// starts, but build 40 showed such a song's notes in the table (24 December 2026).
//
// A start that does not end is found by the game's scripts instead: where each one is, and what it waits for.

#include "song_start_trace.h"

#include "guest_qb.h"

#include <rex/logging/log_category.h>
#include <rex/ppc/context.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <string>
#include <thread>

using namespace guest_qb;

namespace {

// The game's scripts as they run (sub_823A5AD0 runs each one a frame, sub_823A4FC0 goes on with one): the first at
// 0x8298C240, +4 the next, +16 the place in its code (0: none), +244 its name, +248 its flags, +268 what it waits for
// (+16 of that: the function that says whether it is over). 0x8298C234: the one running now.
constexpr uint32_t kFirstScript = 0x8298C240, kRunningScript = 0x8298C234;

std::atomic<uint32_t> g_start{0};  // the starts so far
std::atomic<bool> g_open{false};   // the last one has not ended

bool Guest(uint32_t address) { return address >= 0x40000000 && address < 0xC0000000 && (address & 3) == 0; }

std::string Bytes(const uint8_t* base, uint32_t address, uint32_t count) {
  std::string out;
  char two[4];
  for (uint32_t i = 0; i < count; ++i) {
    std::snprintf(two, sizeof two, "%02X", base[address + i]);
    out += two;
  }
  return out;
}

void WriteScripts(const uint8_t* base) {
  REXLOG_WARN("[song scripts] running now: {:08X}", L32(base, kRunningScript));
  uint32_t s = L32(base, kFirstScript);
  for (int i = 0; Guest(s) && i < 400; s = L32(base, s + 4), ++i) {
    const uint32_t at = L32(base, s + 16), wait = L32(base, s + 268);
    std::string line;
    if (at >= 0x40000100 && at < 0xC0000000) {
      line = " code " + Bytes(base, at - 40, 40) + " > " + Bytes(base, at, 24);
    }
    if (Guest(wait)) line += " waits " + Bytes(base, wait, 32);
    REXLOG_WARN("[song scripts] {:08X} name {:08X} flags {:02X} at {:08X}{}", s, L32(base, s + 244), base[s + 248], at,
                line);
  }
}

}  // namespace

void ghwor::song_start_trace::OnStep(int step) {
  if (step == 6) g_open = false;
  if (step != 5) return;
  const uint32_t mine = ++g_start;
  g_open = true;
  std::thread([mine] {
    for (const int seconds : {10, 3}) {
      std::this_thread::sleep_for(std::chrono::seconds(seconds));
      const uint8_t* base = GuestBase();
      if (!base || !g_open || g_start != mine) return;
      WriteScripts(base);
    }
  }).detach();
}

void GHWoRSongNotesReadHook(PPCRegister& r3, PPCRegister& r31) {
  const uint8_t* base = GuestBase();
  if (!base || !r31.u32) return;
  REXLOG_INFO("[song start] the notes of {:08X} {}", L32(base, r31.u32 + 2100), (r3.u32 & 0xFF) ? "read" : "NOT read");
}

void GHWoRSongNotesAddedHook(PPCRegister& r3, PPCRegister& r31) {
  const uint8_t* base = GuestBase();
  if (!base || !r31.u32) return;
  REXLOG_INFO("[song start] the notes of {:08X} {}", L32(base, r31.u32 + 2100),
              (r3.u32 & 0xFF) ? "in the table" : "NOT taken into the table");
}

void GHWoRSongNotesMissingHook(PPCRegister& r3, PPCRegister& r4) {
  static std::atomic<uint32_t> told{0};
  const uint8_t* base = GuestBase();
  if (!base || told.fetch_add(1) >= 20) return;
  std::string have;
  const uint32_t begin = L32(base, r3.u32 + 144), end = L32(base, r3.u32 + 148);
  for (uint32_t b = begin; b && b < end && b - begin < 12 * 4096; b += 12) {
    int guard = 0;
    for (uint32_t n = L32(base, b + 8); n && n != b + 4 && guard < 16; n = L32(base, n + 4), ++guard) {
      char key[16];
      std::snprintf(key, sizeof key, " %08X", L32(base, n + 8));
      have += key;
    }
  }
  REXLOG_WARN("[song start] the notes of {:08X} are not in the table; it has{}", r4.u32, have.empty() ? " none" : have);
}
