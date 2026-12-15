// ghwor - how long the start's stages take, in the log (src/boot_timing.cpp).

#pragma once

#include <cstdint>

namespace ghwor::boot_timing {

// Whether the start's first search for downloadable content is still to be logged: src/debug_menu.cpp's hooks on the
// script interpreter run while it is.
bool Watching();

// Every "$name" read whose script is known (src/debug_menu.cpp's resolve hook). Changes nothing.
void OnRead(uint32_t script_name, uint32_t global);

}  // namespace ghwor::boot_timing
