// ghwor - what becomes of a song's notes as its pak loads, in the log.
//
// SongFileManager (0x828B64B0) has a table of the loaded songs' notes: +144 / +148 its buckets of 12 bytes (+4 the list's
// ends, +8 its first node; a node: +4 the next, +8 the song's key, +12 the notes). A pak's notes file puts itself there
// (sub_8242FE10), at most four. The look-up (sub_821AE590) has no answer for a song that is not there: the game goes on
// with whatever address the stack holds, and stops. A song added while the game runs comes to that (24 December 2026).

#include "guest_qb.h"

#include <rex/logging/log_category.h>
#include <rex/ppc/context.h>

#include <atomic>
#include <cstdio>
#include <string>

using namespace guest_qb;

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
