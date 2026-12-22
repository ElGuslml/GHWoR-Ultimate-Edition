// ghwor - the phone page's web server (docs/PS5.md): two threads, plain HTTP on the home network, a PIN on every request
// for data. It knows nothing of the game: src/phone_page.cpp gives it the songs and takes the song chosen.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ghwor::phone {

struct Song {
  uint32_t id = 0;  // the song's checksum
  std::string title, artist, album, genre;  // UTF-8
};

struct Server {
  // Listens and starts the thread. False, with the reason in `error`, when it cannot.
  static bool Start(uint16_t port, std::string pin, std::string& error);

  // The game's side, from any thread.
  static void SetSongs(std::vector<Song> songs);
  static void SetPlaying(std::string title, std::string artist);  // both empty: no song
  // The song list is open and can start a song: called again at each of its frames. The song asked for on the phone, once
  // (0: none). A song asked for more than kAskedMs ago is dropped, so that none starts long after.
  static uint32_t PollList();
  // The first network error since the last call, for the log. Empty: none.
  static std::string TakeTrouble();
};

// This device's address on the home network, "" when it has none. Sends nothing.
std::string LocalAddress();

}  // namespace ghwor::phone
