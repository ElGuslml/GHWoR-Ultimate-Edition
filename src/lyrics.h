// ghwor - the song's lyrics on screen while playing an instrument (src/lyrics.cpp, docs/technical/lyrics.md).

#pragma once

#include <string>

namespace ghwor::lyrics {

// With ghwor_show_lyrics on, the game's own lyrics-only highway switched on. From ghwor::mods::Configure.
void Configure();

// The line our patch of backup_vocals_create_highway adds for the size chosen (ghwor_lyrics_size): the display scaled
// and placed again. Empty at 100 %.
std::string SizeLine();
// The lyrics highway's position and scale for a size in percent (the in-game menu's live change).
void SizeProps(int size, double& x, double& y, double& scale);

}  // namespace ghwor::lyrics
