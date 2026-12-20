// Venues imported from other Guitar Hero games (local_docs/95; src/imported_venues.cpp).
#pragma once

#include <cstdint>

namespace rex::filesystem {
class IFileSystem;
}
namespace rex::kernel {
class ISystemHeap;
}

namespace imported_venues {

// Whether any game's definitions are there (pak files of venues the launcher imported).
bool Present(rex::filesystem::IFileSystem* fs);

// Each defined venue whose zone pak is there put into the game's lists (LevelZones, GHZones), and the data our
// scripts read made (imported_venue_ids, imported_venue_menu; empty without venues). Called once at LoadArchive,
// before memory_create_zone_maps makes the zones' map from GHZones. The count of venues added; -1 when the data for
// our scripts could not be made (then our scripts must not be loaded).
int Register(rex::filesystem::IFileSystem* fs, uint8_t* base, rex::kernel::ISystemHeap* memory);

// The venues the last Register added (0 before it).
int Added();

}  // namespace imported_venues
