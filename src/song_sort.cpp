// ghwor - the song list sorted with a leading "The" counted (docs/technical/song-list-order.md).
//
// The game sorts the song list's texts (titles, artists) in sub_820F97D8: both texts in capitals, a leading "THE "
// skipped (the wide string at 0x820015EC), then a leading "(" skipped, then compared. The alphabetical headers
// (sub_82114C78) and the jump to the next letter (sub_82113960) take a song's letter the same way, after "The "
// (0x82002784). So "The Unforgiven" sorted under U. Gustavo (2026-12-07): sorted with the "The". Each of the four
// compares is answered "not equal" (r3 = 1) before its test; the "(" rule stays.

#include "guest_qb.h"
#include "settings.h"
#include <rex/logging/log_category.h>
#include <rex/ppc/context.h>


void GHWoRSongSortTheHook(PPCRegister& r3) {
  if (ghwor::GetSettings().songlist_ignore_the.Get()) return;
  r3.u64 = 1;
}

// The jump to the next letter (sub_82113960) and the letter headers (sub_82114C78) walk the sorted songs and, at each
// song whose first letter is past the one before, move their index in the list of letter entries (+4 their count) on by
// the letters between them, one entry a letter. The sort (sub_820F97D8) folds a text's first letters to ASCII first
// (sub_823B8198: "\u00C1" to A, "\u00A1" to !, ...) and the two walks do not: a title or artist starting with an accented
// letter or an inverted mark ("\u00C1ngel" among the A's) moved the index past the list's end, and the entry read
// there was null or garbage (a crash sorting by title or artist). At the subtraction the song's letter is folded as the
// sort folds it, so its header is its sorted place's; a letter still past the last entry (one the fold does not know,
// sorted after Z) is held to the last entry. Registers: the song's letter, the entry's index, the entry's letter, the
// list (sub_82113960: r9, r26, r27, r28; sub_82114C78: r9, r17, r21, r19).
namespace {
// sub_823B8198's table, then sub_823B79E0's capitals (a to z only).
uint32_t SortLetter(uint32_t c) {
  if (c == 161) c = '!';
  else if (c == 191) c = '?';
  else if (c >= 192 && c <= 198) c = 'A';
  else if (c == 199 || c == 140) c = 'C';
  else if (c >= 200 && c <= 203) c = 'E';
  else if (c >= 204 && c <= 207) c = 'I';
  else if (c == 209) c = 'N';
  else if (c >= 210 && c <= 216) c = 'O';
  else if (c >= 217 && c <= 220) c = 'U';
  else if (c == 221) c = 'Y';
  else if (c == 223) c = 'B';
  else if (c >= 224 && c <= 230) c = 'a';
  else if (c == 231) c = 'c';
  else if (c >= 232 && c <= 235) c = 'e';
  else if (c >= 236 && c <= 239) c = 'i';
  else if (c == 241) c = 'n';
  else if (c >= 240 && c <= 248) c = 'o';
  else if (c >= 249 && c <= 252) c = 'u';
  else if (c == 253) c = 'y';
  return c >= 'a' && c <= 'z' ? c - 32 : c;
}
}  // namespace

void GHWoRSongLetterHook(PPCRegister& r9, PPCRegister& r26, PPCRegister& r27, PPCRegister& r28) {
  const uint8_t* base = guest_qb::GuestBase();
  if (!base) return;
  uint32_t letter = SortLetter(r9.u32 & 0xFFFF);
  const uint32_t count = guest_qb::L32(base, r28.u32 + 4);
  const uint32_t entry = r27.u32 & 0xFFFF;
  if (count && r26.u32 < count) {
    const uint32_t room = count - 1 - r26.u32;
    if (letter > entry && letter - entry > room) letter = entry + room;
  }
  r9.u64 = letter;
}
