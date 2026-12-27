// ghwor - Clone Hero songs played from the player's own folders (local_docs/132): a "Clone Hero" source in the song
// list, and the files the game asks for (each song's pak and audio banks) served by a file tree of ours laid over
// game: (the SDK's IFileSystemProvider), nothing copied into the game's data.
#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace rex::filesystem {
class IFileSystemProvider;
}
namespace rex::kernel {
class ISystemHeap;
}

namespace clonehero_songs {

// The library (<app.user_root>\clonehero\library.txt) read and its files' tree made: null when the setting is off or
// the library has no song. Laid over game: before the title loads (GhworApp::CreateGameSource).
std::shared_ptr<rex::filesystem::IFileSystemProvider> CreateProvider();

// The library's songs (0 before CreateProvider or without a library).
uint32_t SongCount();

// Whether a song's key is one of the library's.
bool IsOwnSong(uint32_t key);

// Whether a song is one of the library's without a vocal chart (no lyrics).
bool IsOwnSongWithoutVocals(uint32_t key);

// The keys of the library's songs whose drums have four lanes.
std::vector<uint32_t> FourLaneSongs();

// A song's converted chart (its pak), where the launcher left it.
struct Chart {
  std::string id;
  uint32_t key = 0;             // the song's in the game
  std::filesystem::path host;
  uint64_t packed_size = 0;     // compressed on the host: its size once inflated (0: as it is)
};
// A library song's texts for the streamer mode (src/streamer.cpp): false when the key is not one of the library's.
struct SongText {
  std::string title, artist, album, year, genre, playlist, charter;
  std::filesystem::path folder;  // the song's own folder (its cover: album.png / .jpg there)
};
bool SongTextOf(uint32_t key, SongText& out);

// The library's songs' charts; any thread.
std::vector<Chart> Charts();
// A chart's pak, whole and inflated; empty when it cannot be read.
std::vector<uint8_t> ReadChart(const Chart& chart);

// The songs added to the game's song list: the "Clone Hero" source in gh_songlist, its list and props, and the props
// referenced from gh_songlist_props (as the disc's songs, so the game loads them from the disc's paths). From the
// imported characters' hook at LoadArchive (src/imported_characters.cpp), once. The songs added, or -1.
int Register(uint8_t* base, rex::kernel::ISystemHeap* memory);

// Songs converted while the game runs, playable without a restart (from the phone's page: the game's own song list is
// made at its start). Prepare, on any thread, reads the library again and lays the new songs' files over game:; it
// returns how many, or -1 when none can be added (no song at the start). AddPrepared, on the game's thread with the song
// list open, puts them into the game's memory and returns them.
struct Added {
  std::string id;
  uint32_t key = 0;
  std::string title, artist, album, genre, source;
  std::array<int32_t, 8> numbers{};  // as ghwor::phone::Song's
};
int Prepare();
std::vector<Added> AddPrepared(uint8_t* base);

}  // namespace clonehero_songs
