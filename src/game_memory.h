// The game's memory: what lies outside the block the engine takes at the boot (src/game_memory.cpp).

#pragma once

#include <cstdint>

namespace ghwor {

// A block of the guest's virtual memory given to the engine for a heap or a pool it would have cut from its own block.
// The engine takes a pointer for its own only inside that block (sub_823914D8), and these are its own too. Call it for
// each one, or what is freed later there never is.
void AddEngineMemory(uint32_t address, uint32_t size);
// Before such a block is given back to the system.
void RemoveEngineMemory(uint32_t address);
// What is free of the 512 MiB physical space, the only memory the GPU and the audio decoder read. From a guest thread.
uint32_t PhysicalFreeMiB();

}  // namespace ghwor
