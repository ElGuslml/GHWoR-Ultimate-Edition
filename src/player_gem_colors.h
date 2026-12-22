// ghwor - each player's own colours of the notes, the strike line's buttons and the sustains
// (src/player_gem_colors.cpp, docs/technical/gem-colors.md; with ghwor.player_slots only).
#pragma once

#include <cstdint>

namespace ghwor::player_gem_colors {

// What the scripts need to copy a player's materials, made once at the boot after the notes' colours
// (gem_colors::Apply); nothing with ghwor.player_slots off.
void Prepare(uint8_t* base);
// Whether it was: setup_highway asks for the copies then (src/imported_scripts.cpp).
bool Ready();

// A script reads one of our globals (src/debug_menu.cpp's hook, each global read): true for ours, the component made the
// answer.
bool OnResolve(uint8_t* base, uint32_t component);

// Once a frame on the game's main thread (GHWoRMainFrameHook): a new choice written into that player's materials.
void OnMainFrame();

}  // namespace ghwor::player_gem_colors
