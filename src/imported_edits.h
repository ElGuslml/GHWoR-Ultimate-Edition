// The instruments a player chooses for an imported character in the Rocker Creator (local_docs/101 "The build (code
// only)"), kept by us, not in the save. Our profiles are constant ones (src/imported_scripts.cpp, PatchRegister): a
// save is the same with or without the packs, and a constant profile's CharacterProfileSetStruct does nothing (its
// Set, vtable +12, is a bare blr). So when the editor saves one of ours, GHWoRImportedProfileSetHook takes the new
// appearance's instrument parts, gives the character an appearance with them for the session and writes them to a file
// of ours; at the next start AddCharacters builds the character with them.
#pragma once

#include <cstdint>
#include <string>

namespace rex::kernel {
class ISystemHeap;
}

namespace imported_edits {

// The stored choices read (once, before the characters are made): <profile>\41560883\imported_character_instruments.txt,
// the launcher profile's folder (profile_root), or the user data folder without one.
void Load();

// A character being made (AddCharacters), `built` its appearance as the definitions make it: the appearance its
// profile gets, `built` itself or a copy with the instruments the player chose.
uint32_t Appearance(uint8_t* base, rex::kernel::ISystemHeap* memory, const std::string& id, uint32_t built);

// The character's profile struct once made (the element of imported_profiles_N), with the same `built`: what the hook
// changes when the editor saves, and the appearance Restablecer gives back.
void Track(uint8_t* base, const std::string& id, uint32_t built, uint32_t profile);

// The global our scripts read: imported_original_appearances = {<id> = <its built appearance>, ...} (every
// character the player can edit; the songs' hidden variants are not). Made with or without characters (an empty
// struct then).
bool SetScriptData(uint8_t* base, rex::kernel::ISystemHeap* memory);

}  // namespace imported_edits
