// ghwor - the hit engine's presets (src/hit_engine.cpp): what src/gameplay.cpp's hooks share with it.
#pragma once

#include <cstdint>

namespace ghwor::hit_engine {

// The infinite front-end of the preset chosen (Custom: ghwor.infinite_front_end).
bool InfiniteFrontEnd();
// A player's note hit, missed, or a strum with nothing to hit (an overstrum): the ghosting and the strum state end.
void OnHit(uint32_t player);
void OnMiss(uint32_t player);

}  // namespace ghwor::hit_engine
