// ghwor - the song list sorted with a leading "The" counted (docs/song-list-order.md).
//
// The game sorts the song list's texts (titles, artists) in sub_820F97D8: both texts in capitals, a leading "THE "
// skipped (the wide string at 0x820015EC), then a leading "(" skipped, then compared. The alphabetical headers
// (sub_82114C78) and the jump to the next letter (sub_82113960) take a song's letter the same way, after "The "
// (0x82002784). So "The Unforgiven" sorted under U. Gustavo (2026-12-07): sorted with the "The". Each of the four
// compares is answered "not equal" (r3 = 1) before its test; the "(" rule stays.

#include "settings.h"
#include <rex/logging/log_category.h>
#include <rex/ppc/context.h>


void GHWoRSongSortTheHook(PPCRegister& r3) {
  if (ghwor::GetSettings().songlist_ignore_the.Get()) return;
  r3.u64 = 1;
}
