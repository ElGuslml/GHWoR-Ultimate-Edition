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
//
// The same file names the sources the player makes of their downloaded songs (the launcher's Setlist Manager, by
// Jazzverso), one of the disc's games or any other instead of all of them under the downloaded songs' heading:
//   source <crc> list=<key> props=<key> icon=<name key, 0: the downloaded songs'> name=<text, UTF-8, to the line's end>
// The index itself defines each one's list and props, and leaves those songs out of gh6_dlc_songlist and its props, so
// the game loads, unloads and loads them again as its own. Apply adds the sources to gh_songlist, each with an empty
// list and empty props until the index is loaded (the game reads a source's list without looking whether it is there),
// and the rest as the downloaded songs' source has it (its encryption_type, without which their audio does not play).
#pragma once

#include <cstdint>

namespace rex::kernel {
class ISystemHeap;
}

namespace song_sources {

// The downloadable content under its own game's name: the song list makes a heading where the source's text changes, and
// the disc calls Warriors of Rock's, Guitar Hero 5's and World Tour's downloads all "Downloadable Content", so they were
// one heading of three games' songs (ghwor.dlc_with_its_game). The number of sources renamed.
int NameDownloads(uint8_t* base);

// The number of sources changed and added; 0 without the file, -1 when gh_songlist or guest memory was not there.
int Apply(uint8_t* base, rex::kernel::ISystemHeap* memory);

}  // namespace song_sources
