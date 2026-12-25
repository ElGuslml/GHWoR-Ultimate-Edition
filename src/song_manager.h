// song_manager - the player's own songs managed from the phone page (src/phone_page.cpp): charts downloaded from Chorus
// Encore (enchor.us) or sent by the phone, converted by the launcher's importer (src/song_import.h) while no song plays, and
// songs taken out. The game makes its song list once, at its start, so a change shows there after the next start; a
// new song can be played from the page before that. Nothing here
// knows the game, so it runs on a Mac for tests.
#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace ghwor::song_manager {

// Before the game reads the library: the songs marked for removal are moved out of `songs`, to `<songs>-removed` beside it
// (never deleted), and the library is written again without them. Returns how many were moved.
int ApplyRemovals(const std::filesystem::path& songs, const std::filesystem::path& library);
// `log`: a line for the game's log.
// `converted`: called on the worker's thread after new songs are in the library; whether the running game can take them.
void Start(const std::filesystem::path& songs, const std::filesystem::path& library, void (*log)(const std::string&),
           bool (*converted)() = nullptr);
// The running game has these songs now (their ids): the page can play them.
void Added(const std::vector<std::string>& ids);
// While a song plays nothing is converted.
void SetPlaying(bool playing);

struct Reply {
  int status = 200;
  std::string json;
};
// "/library" (GET); "/get/<md5>" with the title as the body, "/remove/<id>", "/keep/<id>", "/clear" (POST).
Reply Handle(std::string_view method, std::string_view path, const std::string& body);
// Where the phone's files go before Received takes them.
std::filesystem::path UploadFolder();
// A file of the phone is whole. `name`: as the phone calls it.
void Received(const std::filesystem::path& file, const std::string& name);

}  // namespace ghwor::song_manager
