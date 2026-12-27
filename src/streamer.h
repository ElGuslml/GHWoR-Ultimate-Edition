// ghwor - streamer mode: the song playing written to a text file for OBS
// (docs/technical/streamer-mode.md, local_docs/180).
#pragma once

#include <cstdint>
#include <string>

namespace ghwor::streamer {

// A struct component's text as UTF-8: a string, a localized text or a number (0: none). The game's thread.
std::string TextOf(const uint8_t* base, uint32_t component);
/** A song's title, "" for one that is not in the lists. */
std::string TitleOf(const uint8_t* base, uint32_t song);

// The game started: the file emptied (a song of the last session is not shown). OnTitleLaunch.
void Start();

// The music of a song starts (SAP_Play, src/song_sync.cpp; the game's main thread): its texts written.
void SongStarted();

// The music stopped, unloaded or the song player shut down (src/song_sync.cpp): the file emptied.
void SongEnded();

}  // namespace ghwor::streamer
