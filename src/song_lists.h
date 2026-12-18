// ghwor - the song list sorted by source: the player's own songs (the Clone Hero and Rock Band sources) under a red row
// per list, the playlist they are in (local_docs/150 and 159, docs/technical/song-list-lists.md).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace rex::kernel {
class ISystemHeap;
}

namespace song_lists {

// One of the player's songs: its checksum (the song's QBKey), its source (the index in `sources`) and its list (the
// library's list= line: the playlist, then those inside it down to the song's; empty for a song in none) and its place in
// it (track=, song.ini's playlist_track; 0 when it has none).
struct Song {
  uint32_t checksum = 0;
  int source = 0;
  std::vector<std::string> path;
  int track = 0;
  std::string title;
};

// Made once the songs are in gh_songlist: `sources` are the sources' names as their frontend_desc gives them ("Clone
// Hero", "Rock Band"). Each list gets its texts in guest memory.
void Build(uint8_t* base, rex::kernel::ISystemHeap* memory, const std::vector<std::string>& sources,
           const std::vector<Song>& songs);

}  // namespace song_lists
