// ghwor - the hit window drawn on the note highway (src/hit_window_band.cpp).
#pragma once

namespace ghwor::hit_window_band {

// How many strips make the band: our script ghwor_hit_window_make makes as many (src/imported_scripts.cpp).
constexpr int kStrips = 24;

// ghwor.hit_window_band.
bool Enabled();

}  // namespace ghwor::hit_window_band
