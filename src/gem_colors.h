// ghwor - the colours of the notes, the strike line's buttons and their effects from a profile of the player's
// (ghwor_gem_colors; the launcher's Customize > Highway; docs/technical/gem-colors.md).

#pragma once

#include <cstdint>

namespace ghwor::gem_colors {

// The profile's colours written into the scripts' colour sets, before the game makes its materials from them
// (src/imported_characters.cpp's hook at the boot's LoadArchive).
void Apply(uint8_t* base);

// Star Power's tint of the highway, among the highway's changes (src/mods.cpp).
void TintHighway();

// The particles whose colours are in their scripts, the open note's wave and a star phrase's: the params of a particle
// system (src/note_effects.cpp's hook at Create2DParticleSystem).
void ColorParticles(uint8_t* base, uint32_t params);

}  // namespace ghwor::gem_colors
