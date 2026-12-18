// ghwor - the player's own songs (src/clonehero_songs.cpp) in online play: those everyone has, matched by their notes
// (docs/technical/own-songs-online.md).
#pragma once

namespace clonehero_online {

// With online play on: the library's charts read in the background and their list given to the other players' games.
// Once the songs are in the game's song list.
void Start();
// The background reading stopped (the game closes).
void Stop();

}  // namespace clonehero_online
