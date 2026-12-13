// ghwor - the song list sorted by source: the player's own songs (the Clone Hero and Rock Band sources) under a red row
// per list, the folder that holds them (local_docs/150, docs/song-list-lists.md).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace rex::kernel {
class ISystemHeap;
}

namespace song_lists {

// One of the player's songs: its checksum (the song's QBKey), its source (the index in `sources`) and its list (the
// library's list= line: the chosen folder's name, then the folders down to the one the song is in).
struct Song {
  uint32_t checksum = 0;
  int source = 0;
  std::vector<std::string> path;
};

// Made once the songs are in gh_songlist: `sources` are the sources' names as their frontend_desc gives them ("Clone
// Hero", "Rock Band"). Each list gets its texts in guest memory.
void Build(uint8_t* base, rex::kernel::ISystemHeap* memory, const std::vector<std::string>& sources,
           const std::vector<Song>& songs);

}  // namespace song_lists
