// ghwor - the song list's search (blue, Quickplay+): the list filtered to the songs whose chosen field has every word
// typed (local_docs/150, docs/technical/song-search.md).
#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include "phone_server.h"

namespace song_search {

// The player's own songs' charters, by the song's checksum (the game's ui structs have no charter).
void SetCharters(std::unordered_map<uint32_t, std::string> charters);

// From src/debug_menu.cpp's "$name" resolve hook, before anything else: r3 = the component. $ghwor_song_search_count
// reads as the number of songs that match the search the scripts set ($ghwor_song_search_text, _field). True when
// the component was written here.
bool OnResolve(uint8_t* base, uint32_t component);

// The song list's songs for the phone page, when the game's list is another than at the last call or
// `again` is set. The game's thread.
bool SongsIfChanged(const uint8_t* base, bool again, std::vector<ghwor::phone::Song>& songs);

}  // namespace song_search
