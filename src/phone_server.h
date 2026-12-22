// ghwor - the phone page's web server (docs/PS5.md): two threads, plain HTTP on the home network, a PIN on every request
// for data. It knows nothing of the game: src/phone_page.cpp gives it the songs and takes the song chosen.
#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <utility>
#include <string_view>
#include <vector>

namespace ghwor::phone {

struct Song {
  uint32_t id = 0;  // the song's checksum
  std::string title, artist, album, genre, source;  // UTF-8; source: the game that it comes from
  // The year, its length, times played, stars, and how hard its guitar, bass, drums and vocals are. 0: not known, or none.
  std::array<int32_t, 8> numbers{};

  bool operator==(const Song&) const = default;
};

struct Server {
  // The page's files (ps5/phone), kept in memory. Before Start. False without index.html.
  static bool LoadFiles(const std::filesystem::path& folder);
  // Listens and starts the thread. False, with the reason in `error`, when it cannot.
  static bool Start(uint16_t port, std::string pin, std::string& error);

  // The game's side, from any thread.
  static void SetSongs(std::vector<Song> songs);
  static void SetPlaying(std::string title, std::string artist);  // both empty: no song
  // The song list is open and can start a song: called again at each of its frames. The song asked for on the phone, once
  // (0: none). A song asked for more than kAskedMs ago is dropped, so that none starts long after.
  // `limit`: how many songs the game's playlist takes.
  static uint32_t PollList(uint32_t limit);
  // After PollList gave the first song of a playlist: its next one, 0 at the end.
  static uint32_t NextAsked();

  // The other pages (src/phone_page.cpp): every other "/api/..." request with the right PIN, its path without "/api", on the
  // server's thread. Returns the status and the JSON. Set before Start.
  using Manager = std::function<std::pair<int, std::string>(std::string_view method, std::string_view path, const std::string& body)>;
  static void SetManager(Manager manager);
  // POST "/api/upload/<name>": a file of the phone, written to `folder` and then given to `received`. Set before Start.
  static void SetUploads(std::filesystem::path folder,
                         std::function<void(const std::filesystem::path& file, const std::string& name)> received);

  // The live queue: the songs after the one playing, changed on the phone while it plays. It ends when PollList is called.
  // A song of a playlist starts, `next` after it as the game has them. Changes that the game has not taken yet stay.
  static void SongStarted(uint32_t song, std::vector<uint32_t> next);
  // Whether the phone changed the queue since the last call: then NextAsked gives its songs.
  static bool TakeQueue();
  // The first network error since the last call, for the log. Empty: none.
  static std::string TakeTrouble();
};

// This device's address on the home network, "" when it has none. Sends nothing.
std::string LocalAddress();

}  // namespace ghwor::phone
