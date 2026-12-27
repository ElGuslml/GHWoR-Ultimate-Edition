// ghwor - the songs that do not load (src/broken_songs.cpp, docs/technical/broken-songs.md; ghwor.broken_songs):
// each song named in the log before it loads, one that fails written to <user data>\broken_songs.txt and left out of
// the random picks (Party Play's among them).
#pragma once

#include <cstddef>
#include <cstdint>

namespace guest_qb {
class Arena;
}

namespace ghwor::broken_songs {

bool On();

// The title loaded, its main thread not started (OnTitleLaunch): the list read, and the song a session before this one
// was still loading when it ended put in it.
void Start();
// The title or the application ends: a song still loading is given up. `crashed` (the game stopped by an error of its
// own), or one that had been loading for long, is written as broken.
void Stop(bool crashed);

// The scripts' globals (src/imported_characters.cpp, with the scripts).
size_t GlobalsBytes();
void SetGlobals(uint8_t* base, guest_qb::Arena& arena);

// A script reads one of our globals (src/debug_menu.cpp's hook, each global read): true for ours, the component made
// the answer. $ghwor_song_note takes in what ghwor_song_note says of a song; $ghwor_song_broken is whether a song is
// in the list.
bool OnResolve(uint8_t* base, uint32_t component);

// A song's music starts (SAP_Play, src/song_sync.cpp; the game's main thread): it loaded.
void SongStarted();

}  // namespace ghwor::broken_songs
