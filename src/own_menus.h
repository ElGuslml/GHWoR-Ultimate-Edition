// own_menus - what the game's menus show of ours (docs/PS5.md): the texts of Options' entries, My Stuff's Statistics and
// Get Songs, and Saves' backups. The scripts are in src/imported_scripts.cpp (kOwnMenuScripts); they ask for a text or a
// number by reading a global of ours, answered here at that moment.
#pragma once

#include <cstdint>
#include <string>

#include "guest_qb.h"

namespace ghwor::own_menus {

uint32_t GlobalsBytes();
void SetGlobals(uint8_t* base, guest_qb::Arena& arena);
/** From the game's read of a global ("$name"): true when it is one of ours that is answered here. */
bool OnResolve(uint8_t* base, uint32_t component);

/** What the scripts counted in the save. */
struct Played {
  int songs = 0, times = 0, stars = 0, full = 0;  // full: songs with all six stars
  std::string most;                               // the song played most, "" for none
  int most_times = 0;
};
/** The texts, for ps5/tests/own-menus-test.cpp too. A new line is the game's "\n" (two characters). */
std::string StatisticsText(const Played& played, int notes_hit, int notes_missed, int note_songs);
std::string SongsText(const std::string& address);
/** "2026-12-27_104656" -> "27 Dec 2026, 10:46". Any other name stays. */
std::string When(const std::string& backup);
/** Without what the game's texts read as a code ("\"), and at most `most` characters. */
std::string Plain(std::string text, size_t most);

}  // namespace ghwor::own_menus
