// ghwor - the player's own songs (src/clonehero_songs.cpp) left out of online play (docs/own-songs-online.md,
// local_docs/139).
//
// With someone else in the game, the other machine would need the same song. The game asks it (songlistmatch, func =
// is_available_on_other_client) for a song that is not on the disc, but only by a dlcNNN name: sub_821411B0 takes any
// other name as there, so a song of ours was offered to both and chosen for both. issongavailable (one of the scripts
// the game has compiled, sub_82295D60; every song list, the random songs and the saved setlists ask it) now says no to
// them while a player in the game is another machine's. Alone, with online play on too, they stay.

#include "clonehero_songs.h"

#include <rex/kernel/title_runtime.h>
#include <rex/logging/log_category.h>
#include <rex/ppc/context.h>

#include <atomic>
#include <cstdint>
#include <cstring>

namespace {

// The game's players: how many there can be, and their list (sub_821F1990, GetNumPlayersInGame).
constexpr uint32_t kPlayerCount = 0x828BC510;
constexpr uint32_t kPlayers = 0x828BC514;
constexpr uint32_t kPlayerInGame = 156;
constexpr uint32_t kPlayerLocal = 1284;

uint32_t Load32(const uint8_t* base, uint32_t address) {
  uint32_t v;
  std::memcpy(&v, base + address, 4);
  return __builtin_bswap32(v);
}

// Whether a player in the game is another machine's.
bool RemotePlayer(const uint8_t* base) {
  const uint32_t count = Load32(base, kPlayerCount), list = Load32(base, kPlayers);
  if (!list || count > 16) return false;
  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t player = Load32(base, list + 4 * i);
    if (player && Load32(base, player + kPlayerInGame) == 1 && Load32(base, player + kPlayerLocal) == 0) return true;
  }
  return false;
}

}  // namespace

// [[midasm_hook]] 0x82295E40 (sub_82295D60: r11 = the song is one of the game's, then `cmplwi cr6,r11,0`; r24 = its
// key's place).
void GHWoRCloneHeroAvailableHook(PPCRegister& r11, PPCRegister& r24) {
  if (!r11.u32) return;
  rex::kernel::TitleRuntime* runtime = REX_RUNTIME();
  const uint8_t* base = runtime ? runtime->GetMembase().GetBase() : nullptr;
  if (!base || !clonehero_songs::IsOwnSong(Load32(base, r24.u32)) || !RemotePlayer(base)) return;
  r11.u64 = 0;
  static std::atomic<bool> logged{false};
  if (!logged.exchange(true)) {
    REXLOG_INFO("[clone hero] a player of another machine in the game: the player's own songs not offered");
  }
}
