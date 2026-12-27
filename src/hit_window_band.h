// ghwor - the hit window drawn on the note highway (src/hit_window_band.cpp).
#pragma once

#include <rex/ppc/context.h>

#include <cstdint>

namespace ghwor::hit_window_band {

// How many strips make the band: our script ghwor_hit_window_make makes as many (src/imported_scripts.cpp).
constexpr int kStrips = 24;

// ghwor.hit_window_band.
bool Enabled();

// The band of a player's highway (the game's object) placed by its position tables as they are now. The game's frames do
// it by themselves; the in-game menu asks for it after a reshape, since none passes in the pause. From a hook that takes r1.
void Place(PPCRegister& r1, uint32_t highway);

}  // namespace ghwor::hit_window_band
