// ghwor - the note highway's picture from the player's folder (src/highway_images.cpp).

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ghwor::highway {

// The picture chosen in the launcher (or a random one), asked of NativeXRenderer once at the start.
void Configure();
// The picture chosen again from the settings while the game runs (the in-game menu): the game's own texture back,
// then Configure.
void Reconfigure();
// While the in-game menu makes the highways again: GeneratePosTable is no new song (no new random picture).
void HoldSong(bool hold);

// The file names of ghwor.highway_folder's pictures, those switched off in the launcher left out, by name.
std::vector<std::string> FolderPictures();
// A picture's path (UTF-8), empty for one that is no file (none, "<original>", "<random>").
std::string PicturePath(const std::string& file);
// With ghwor.player_slots each player's highway has a picture of its own (src/player_choices.cpp): the one a user
// (0-3) sees now, a file name or empty for the game's own; and every highway's chosen again, as a choice changed.
std::string PictureOf(uint32_t user);
void RefreshPlayers();

// Whether a user's highway is in the right half of the screen: the highways side by side in the players' order, those
// made for the song now. False without the players' own pictures (ghwor.player_slots).
bool AtTheRight(uint32_t user);

}  // namespace ghwor::highway
