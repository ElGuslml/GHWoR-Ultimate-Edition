// ghwor - the game's own venues switched off in the launcher (Customize > Stage, GH WoR; local_docs/179 step 2,
// docs/technical/venues-off.md).
#pragma once

#include <cstdint>
#include <string>

namespace guest_qb {
class Arena;
}

namespace wor_venues {

// The name of a venue of the game by its LevelZones key ($current_level); empty for another.
std::string NameOf(uint32_t level);

// The guest memory SetGlobals needs.
uint32_t GlobalsBytes();

// ghwor_venues_off: a struct of the switched-off venues' LevelZones keys (= 1), read by our is_venue_unlocked. Empty
// when nothing is off, or when every venue of the game is off and no imported venue is on (the lobby would have no
// venue: all of them stay, with a warning). After imported_venues::Register.
bool SetGlobals(uint8_t* base, guest_qb::Arena& arena);

}  // namespace wor_venues
