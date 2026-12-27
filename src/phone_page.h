// ghwor - the phone page in the game (docs/PS5.md): the song list for src/phone_server.cpp, and the song chosen on the
// phone started by our ghwor_phone_watch (src/imported_scripts.cpp).
#pragma once

#include <cstdint>
#include <string>

namespace ghwor::phone_page {

// OnTitleLaunch: the server started, when ghwor.phone_page is on.
// Before the game reads the Clone Hero library: the songs taken out on the phone (src/song_manager.h).
void BeforeLibrary();

// Before it too, with or without the page: a backup of the saves, or the one put back that the page asked for.
void BackUpSaves();
void Start();
// "192.168.1.50:8085" and the PIN, for the TV. Empty when the server does not run.
std::string Address();
std::string Pin();
// The song playing (src/streamer.cpp), empty when it ends.
void Playing(const std::string& title, const std::string& artist);
// From src/debug_menu.cpp's "$name" hook: $ghwor_phone_song reads as the song asked for on the phone, once, else
// none, and $ghwor_phone_next as each further song of a playlist. $ghwor_phone_queue is 1 when the phone changed the songs after
// the one playing. Reading $ghwor_phone_started tells the phone that $ghwor_phone_current plays, from $current_playlist.
// The song that starts and its stage, for the log (from the main thread, however the song was started).
void LogStage();
bool OnResolve(uint8_t* base, uint32_t component);

}  // namespace ghwor::phone_page
