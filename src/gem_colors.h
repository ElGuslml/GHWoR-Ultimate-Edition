// ghwor - the colours of the notes, the strike line's buttons and their effects from a profile of the player's
// (ghwor_gem_colors; the launcher's Customize > Highway; docs/technical/gem-colors.md).

#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace ghwor::gem_colors {

// The profile's colours written into the scripts' colour sets, before the game makes its materials from them
// (src/imported_characters.cpp's hook at the boot's LoadArchive).
void Apply(uint8_t* base);

// Star Power's tint of the highway, among the highway's changes (src/mods.cpp).
void TintHighway();

// The particles whose colours are in their scripts, the open note's wave and a star phrase's: the params of a particle
// system (src/note_effects.cpp's hook at Create2DParticleSystem).
void ColorParticles(uint8_t* base, uint32_t params);

// --- Each player's own (src/player_gem_colors.cpp, src/player_choices.cpp; with ghwor.player_slots only) ---

// The colours the notes' and the effects' materials read, by the key of where they read them: a name of the colour sets
// (col_green), or a material's own property (OwnKey: the open note's sustain, a hit's flame).
using NoteColors = std::map<uint32_t, std::array<float, 4>>;
// A choice's: a profile's file name, a set of the disc ("<pink>"), kGameColors, or empty for the launcher's, which a
// choice that cannot be read has too. The game's main thread, after Apply.
inline constexpr const char* kGameColors = "<original>";
NoteColors ColorsOf(const uint8_t* base, const std::string& choice);
// The key of a material's own property among them.
uint32_t OwnKey(uint32_t material, uint32_t property);

// What there is to choose, the player's profiles by name and then the disc's sets: the choice, a profile's name (empty
// for a set, which is named by its place among kPresets), and a small picture of its lanes' colours (a file's path in
// UTF-8). Any thread; the folder is read at each call.
struct Listed {
  std::string choice;
  std::string name;
  size_t preset = 0;
  std::string picture;
};
std::vector<Listed> List();
// The picture of the game's own colours, and of the launcher's choice.
std::string GamePicture();
std::string LauncherPicture();
// The launcher's choice: as ColorsOf's, empty for the game's. It changes while the game runs when a player alone chooses
// (src/player_choices.cpp).
std::string LauncherChoice();
// Then: what the scripts read while playing written again, the sparks', the open note's wave's and Star Power's lights.
// True when it was another; the materials already made are the caller's (src/player_gem_colors.cpp). The game's main
// thread.
bool Reapply(uint8_t* base);
// The colours among ColorsOf's of the materials there is one of for everybody: the flames, Star Power's bolts.
std::vector<uint32_t> EffectKeys();

}  // namespace ghwor::gem_colors
