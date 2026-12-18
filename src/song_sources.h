// The song list's sources as the downloadable content names them (local_docs/159 "The sources' names").
//
// A community package may redefine gh_songlist, the song list's sources, to give one of the disc's empty sources a name
// and an icon: BH2 Missing Exports turns gh5_2 ("GH 5 2" on the disc) into "Band Hero 2" with Band Hero's icon. The
// launcher's content index of every package (RecompLauncher's guitar_hero/dlc_index.cpp) leaves gh_songlist out, as
// loading it would drop the Clone Hero / Rock Band sources the game adds at the start (src/clonehero_songs.cpp), and
// writes what the packages change of the disc's sources into its folder instead:
//   <DLC folder>\gxnova-dlc-index\songlist_sources.txt   lines "<crc> frontend_desc=<qs key> icon=<name key>" (hex)
// Apply sets those values on the disc's gh_songlist in memory, at the start (the localized text's line is in the
// index's text pak, loaded with the downloadable content before the song list is shown).
#pragma once

#include <cstdint>

namespace rex::kernel {
class ISystemHeap;
}

namespace song_sources {

// The number of sources changed; 0 without the file, -1 when gh_songlist or guest memory was not there.
int Apply(uint8_t* base, rex::kernel::ISystemHeap* memory);

}  // namespace song_sources
