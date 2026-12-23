// ghwor - the song's lyrics on screen while playing an instrument (ghwor_show_lyrics; docs/technical/lyrics.md).
//
// The game has a lyrics-only highway it never switches on. start_gem_scroller, with the global g_backup_vocals_enabled
// (0 on the disc) and at most three players, calls AddBackupVocalsHighway (sub_8217C140) with the first player's
// server: a vocals highway object of no player (-1; it takes the Easy vocals chart), drawn by the script
// backup_vocals_create_highway without lanes, pitch, microphone or score, two lines of lyrics at
// g_backup_vocals_highway_offset. kill_gem_scroller takes it down, and DestroyPlayerServer frees it with the server.
//
// Here: the global made 1 when the option is on, and the places where the game's code needs help:
// - it reads the "backup_vocal" chart, which no song has: the game looks its phrases up, misses and crashes (seen in
//   "Again", 2026-12-13). The lead vocals' chart ("vocal") in its place;
// - nobody to attach it to (the game would leak the object), a singer in the band (who has the lyrics already), one
//   of the player's own songs without a vocals chart (no lyrics), or the calibration screen: not made;
// - its message handler (sub_821B17B8) writes through the player's struct for some messages, and this highway has no
//   player: those two left out for it;
// - it is made before the band's intro and shows the first phrase at once: made hidden, it fades in when the music
//   starts (the scripts' ghwor_music_started; src/imported_scripts.cpp, PatchLyricsSize and PatchMusicStart).

#include "lyrics.h"

#include "clonehero_songs.h"
#include "guest_qb.h"
#include "script_globals.h"
#include "settings.h"

#include <rex/kernel/title_runtime.h>
#include <rex/logging/log_category.h>
#include <rex/ppc/context.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <format>

namespace ghwor::lyrics {

namespace {

// Where the display sits, in the game's 720 lines: the second value of g_backup_vocals_highway_offset, 140 on the disc
// (the first line a third down the screen, over the band). -40 puts it by the top edge (Gustavo, 2026-12-13).
constexpr double kOffsetY = -40;
// The first line's top, below the display's origin at its own size (measured on screen), and the column the lines are
// centered on: a size other than 100 % scales the display about its origin, so the origin moves to keep both.
constexpr double kTextTop = 93.4;
constexpr double kCenterX = 640;

int Size() { return std::clamp(ghwor::GetSettings().lyrics_size.Get(), 50, 125); }

}  // namespace

void Configure() {
  if (!ghwor::GetSettings().show_lyrics.Get()) {
    return;
  }
  ghwor::script::Set("g_backup_vocals_enabled", 1);
  ghwor::script::Set("g_backup_vocals_highway_offset[1]", kOffsetY);
  REXLOG_INFO("[lyrics] the lyrics on screen while playing (ghwor_show_lyrics), size {} %", Size());
}

void SizeProps(int size, double& x, double& y, double& scale) {
  scale = std::clamp(size, 50, 125) / 100.0;
  x = kCenterX * (1 - scale);
  y = kOffsetY + kTextTop * (1 - scale);
}

std::string SizeLine() {
  const int size = Size();
  if (size == 100) {
    return {};
  }
  const double s = size / 100.0;
  return std::format("<backup_vocals_highway_id> : SE_SetProps pos = ({:.2f},{:.2f}) scale = {:.2f}",
                     kCenterX * (1 - s), kOffsetY + kTextTop * (1 - s), s);
}

}  // namespace ghwor::lyrics

namespace {

// The players: their count and the array of pointers to their structs (sub_821F1990 walks it; player 1 first).
constexpr uint32_t kPlayerCount = 0x828BC510;
constexpr uint32_t kPlayerArray = 0x828BC514;
// A player's fields (registered by name in sub_821F3B40).
constexpr uint32_t kPlayerPart = 24;
constexpr uint32_t kPlayerInGame = 156;
constexpr uint32_t kPlayerSong = 336;  // current_song_name, set as its notes are made (setup_gemarrays)

// The vocals highway's player number, and the messages its handler takes through that player.
constexpr uint32_t kHighwayPlayer = 4;
constexpr uint32_t kNoPlayer = 0xFFFFFFFF;
constexpr uint32_t kKillObjectsAndSwitchPlayer = 0xCCD7F3C8;  // kill_objects_and_switch_player_non_interactive
constexpr uint32_t kFreeformHealth = 0x380AF660;              // vocals_freeform_health

uint8_t* GuestBase() {
  rex::kernel::TitleRuntime* runtime = REX_RUNTIME();
  return runtime ? runtime->GetMembase().GetBase() : nullptr;
}

uint32_t Load32(const uint8_t* base, uint32_t address) {
  uint32_t value;
  std::memcpy(&value, base + address, 4);
  return __builtin_bswap32(value);
}

// Why this song gets no lyrics highway; null = it does.
const char* LeftOut(const uint8_t* base) {
  static const uint32_t vocals = ghwor::script::QbKey("vocals");
  // The calibration screen plays its highway through start_gem_scroller too (calibrate_lag_enabled = 1), with the
  // calibration song's notes: its lyrics ran there as if a song played (Gustavo, 2026-12-20).
  static const uint32_t calibrating = ghwor::script::QbKey("calibrate_lag_enabled");
  const uint32_t node = guest_qb::GlobalNode(base, calibrating);
  if (node && base[node + 2] == guest_qb::kTypeInteger && Load32(base, node + 12) == 1) {
    return "the calibration screen";
  }
  const uint32_t array = Load32(base, kPlayerArray);
  const int32_t count = std::min(int32_t(Load32(base, kPlayerCount)), 16);
  int players = 0;
  bool no_vocals = false;
  for (int32_t i = 0; array && i < count; ++i) {
    const uint32_t player = Load32(base, array + i * 4);
    if (!player || Load32(base, player + kPlayerInGame) != 1) {
      continue;
    }
    ++players;
    if (Load32(base, player + kPlayerPart) == vocals) {
      return "a singer plays";
    }
    no_vocals = no_vocals || clonehero_songs::IsOwnSongWithoutVocals(Load32(base, player + kPlayerSong));
  }
  if (!players) {
    return "nobody in the game";
  }
  return no_vocals ? "one of the player's own songs without lyrics" : nullptr;
}

}  // namespace

// [[midasm_hook]] 0x821B27DC (sub_821B2578, the vocals highway's set-up: "bl sub_821BBFD8", its chart's loading; r24 =
// the address of the byte that says it is the backup highway, r6 = 1 for it, which picks the "backup_vocal" chart):
// r6 = 0 for it, the lead vocals' chart.
void GHWoRLyricsChartHook(PPCRegister& r6, PPCRegister& r24) {
  const uint8_t* base = GuestBase();
  if (base && r24.u32 && base[r24.u32]) {
    r6.u64 = 0;
  }
}

// [[midasm_hook]] 0x8217C140 (hooks/lyrics.toml; the entry of sub_8217C140, AddBackupVocalsHighway, which only
// start_gem_scroller calls): true = return at once, as a script function that succeeded.
bool GHWoRLyricsAddHook(PPCRegister& r3) {
  const uint8_t* base = GuestBase();
  if (!base) {
    return false;
  }
  if (const char* why = LeftOut(base)) {
    REXLOG_INFO("[lyrics] this song without them: {}", why);
    r3.u64 = 1;
    return true;
  }
  REXLOG_INFO("[lyrics] this song with them");
  return false;
}

// [[midasm_hook]] 0x821B17B8 (the entry of the vocals highway's message handler: r3 = the highway, r4 = the message):
// true = the message left out, for the highway of no player.
bool GHWoRLyricsMessageHook(PPCRegister& r3, PPCRegister& r4) {
  const uint8_t* base = GuestBase();
  if (!base || !r3.u32 || Load32(base, r3.u32 + kHighwayPlayer) != kNoPlayer) {
    return false;
  }
  return r4.u32 == kKillObjectsAndSwitchPlayer || r4.u32 == kFreeformHealth;
}
