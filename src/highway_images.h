// ghwor - the note highway's picture from the player's folder (src/highway_images.cpp).

#pragma once

namespace ghwor::highway {

// The picture chosen in the launcher (or a random one), asked of NativeXRenderer once at the start.
void Configure();
// The picture chosen again from the settings while the game runs (the in-game menu): the game's own texture back,
// then Configure.
void Reconfigure();
// While the in-game menu makes the highways again: GeneratePosTable is no new song (no new random picture).
void HoldSong(bool hold);

}  // namespace ghwor::highway
