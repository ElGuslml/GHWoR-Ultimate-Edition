// ghwor - the hit engine's presets (src/hit_engine.cpp): what src/gameplay.cpp's hooks share with it.
#pragma once

#include <cstdint>

namespace ghwor::hit_engine {

// The infinite front-end of the preset chosen (Custom: ghwor.infinite_front_end).
bool InfiniteFrontEnd();
// Each frame before the hammer candidate is made (0x821814E4): the frets held now and in the last frame (player +
// 0x180D8, before the front-end changes it), and whether the player strummed (anti-ghosting, HOPO leniency).
void OnInputFrame(uint32_t player, uint32_t held, uint32_t last, bool strum);
// A player's note hit: without a strum (a hammer-on, pull-off or tap: fretted) or by a strum; note_ms its time and
// reference_ms the frame's reference time (f30 and f29 at 0x82181AB8). The ghosting ends; a fretted hit starts the
// preset's HOPO leniency.
void OnHit(uint32_t player, bool fretted, double note_ms, double reference_ms);
// A note missed, or a strum with nothing to hit (an overstrum): the ghosting and the strum state end.
void OnMiss(uint32_t player);

}  // namespace ghwor::hit_engine
