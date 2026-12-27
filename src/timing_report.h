// timing_report - how early or late each strummed note was hit, song by song, for the phone page's Timing page
// (docs/PS5.md): grades, a score, the middle of the hits, and which lag to set. Nothing here knows the game, so it runs
// on a Mac for tests.
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

namespace ghwor::timing_report {

constexpr int kNoLag = 9999;  // the calibration could not be read

// `file`: one line a song and player, the newest last.
void Start(const std::filesystem::path& file, void (*log)(const std::string&));
// A song starts (told twice: as it is chosen and as its music plays). What was hit before is written first.
void Begin(uint32_t song);
// The calibration as its screen shows it, ms (kNoLag = unknown).
void Lags(int audio, int video);
// A note of player 1-8 hit; late_ms < 0 = early. A hammer-on or a tap is only counted: held frets hit it by themselves.
void Hit(int player, bool strummed, double late_ms, int head);
void Miss(int player, int head);
// The music stops: the song is written when enough of it was played. Notes after it count for the same song.
void End();
// The notes of every song kept, all players: My Stuff's Statistics (src/own_menus.cpp).
struct Totals {
  int songs = 0, hit = 0, missed = 0;
};
Totals Notes();
// {"songs":[newest first],"advice":{...}}
std::string Json();

}  // namespace ghwor::timing_report
