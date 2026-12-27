// ghwor - a song's texts in the player's language, read from the game's own data or the player's own library
// (src/song_texts.cpp): the streamer mode's (src/streamer.cpp) and the broken songs' (src/broken_songs.cpp).
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

namespace ghwor {

struct SongTexts {
  std::string title, artist, album, year, genre, playlist, charter, cover;  // UTF-8; empty when it has none
  std::string name;                // its files' name (dlc392), empty for the player's own
  std::filesystem::path folder;    // the player's own songs' folder
  bool own = false;                // one of the player's own songs (clonehero_songs)
  bool downloaded = false;         // downloadable content, or imported from another game
};

// The texts of the song whose key is `song`; none when the game has no song of that key. On the game's main thread.
std::optional<SongTexts> TextsOfSong(const uint8_t* base, uint32_t song);

}  // namespace ghwor
