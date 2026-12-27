// ghwor - the keyboard's and the controllers' strum on each fret, only in a song.
//
// With mnk_tap_target = "dpad_down" (GH Warriors of Rock Launcher's switch on the Keyboard page; src/startup.cpp sets the
// frets as mnk_tap_sources) the SDK's keyboard pad presses the D-pad, a strum, when a fret key is pressed, the frets
// pressed within mnk_tap_window_ms of each other making one chord; gamepad_tap_target and gamepad_tap_sources do the
// same for a controller playing guitar (its switch on the controller's page), under the same gate. The menus move
// their cursor with the D-pad, so every fret pressed to confirm (green) or go back (red) would move it too: the strum
// is allowed only while a song runs. A player's update in a song (sub_82180BA0, every frame for each player that
// plays, the "interactive" ones, +128 of the player info, called by sub_821403C8) marks the time; the gate is open
// while that mark is recent. Between two songs of a list the next one is loaded behind the results and its players are
// already updated, its clock held by the game's $songtime_paused (sub_823D1490: the clock's step times 0) until the
// player goes on: that is no song yet, and the results, the stars and the rewards are menus
// (docs/technical/controller-gh3-layout.md).

#include "keyboard.h"
#include "widescreen.h"

#include "guest_qb.h"

#include <rex/hid/input_system.h>
#include <rex/ppc/context.h>

#include <atomic>
#include <chrono>
#include <cstdint>

namespace {

using Clock = std::chrono::steady_clock;

// The input system (InitializeKeyboard), for the hooks of src/controller_layout.cpp and src/players.cpp too.
std::atomic<rex::hid::IInputSystem*> g_input{nullptr};

// When a song last updated its players (steady clock ticks), 0 if never.
std::atomic<int64_t> g_song_frame{0};

// A song's frames come at least 30 times a second; a quarter of a second without one is the menus (or the pause
// menu, where the players are not updated).
bool InSong() {
  int64_t last = g_song_frame.load(std::memory_order_relaxed);
  return last != 0 && Clock::now().time_since_epoch().count() - last <
                          std::chrono::duration_cast<Clock::duration>(std::chrono::milliseconds(250)).count();
}

// The loaded song waits behind a menu ($songtime_paused): its clock does not run.
bool SongWaits() {
  const uint8_t* base = guest_qb::GuestBase();
  if (!base) return false;
  static const uint32_t key = guest_qb::QbKey("songtime_paused");
  const uint32_t node = guest_qb::GlobalNode(base, key);
  return node && guest_qb::L32(base, node + 12) != 0;
}

}  // namespace

// [[midasm_hook]] 0x82180BA0: the entry of sub_82180BA0, a player's update in a song.
void GHWoRSongFrameHook() {
  if (SongWaits()) return;
  g_song_frame.store(Clock::now().time_since_epoch().count(), std::memory_order_relaxed);
}

namespace ghwor {

void InitializeKeyboard(rex::hid::IInputSystem& input) {
  g_input.store(&input, std::memory_order_release);
  input.SetTapGate(InSong);
}

rex::hid::IInputSystem* InputSystem() { return g_input.load(std::memory_order_acquire); }

bool PlayingSong() { return InSong() || SongRuns(); }

}  // namespace ghwor
