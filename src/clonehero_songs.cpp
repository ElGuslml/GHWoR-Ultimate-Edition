// ghwor - Clone Hero songs played from the player's own folders (local_docs/132).
//
// The library: <app.user_root>\clonehero\library.txt (GH Warriors of Rock Launcher writes it; UTF-8), one block per
// song:
//   [song]
//   id=ch_<hash>            the song's name in the game: its checksum (QBKey) and the stem of its files
//   title=...  artist=...  year=2019  genre=Modern Rock  duration=283  singer=male
//   guitar=4  bass=0  drums=0  vocals=0  band=4   the song list's difficulty bars (0 = no part)
//   file=<game path>|<host path>   a file the game opens, served from the host (data\songs\<id>_song.pak.xen)
//                                  (a host path without a drive: beside library.txt, charts\<id>_song.pak.xen)
//   stem=<Clone Hero stem>|<host path>   the song's own audio (song, guitar, bass, drums_1 ...): its banks
//                                  data\music\<id>_1/_2/_3/_preview.fsb.xen are made from them (src/clonehero_audio.cpp)
//   stem_part=<stem>|<offset>+<size>,...|<hex>   that audio is a part of the file (a .sng), its bytes masked
//   preview_start=8000  rate=48000  frames=13590129  gain_db=-16.5   the preview's start (ms), the audio's rate and
//                                  length and its gain: given, the files are not opened at the start
//   drum_lanes=4            the drums' lanes: on four the highway has four whatever the kit (src/drums.cpp)
//   double_kick=1           the drums have the second pedal's notes
//   source=rockband         a song of a Rock Band package (local_docs/137): in the list's "Rock Band" source, its
//                           banks made from the one Ogg Vorbis inside the package:
//   package=<host path>  package_size=<bytes>  extents=<offset>+<size>,...   the package and where the Ogg is in it
//   mix=<stem>|<channel>:<left>:<right>,...    the Ogg's channels that play in each stem's place
// Nothing is copied into the game's data: the files are a read-only tree of ours (rex::filesystem::IFileSystemProvider)
// laid over game: before the title loads, so the game finds them where it finds its own disc songs'. A disc song's pak
// is data\compressed\songs\<name>_song.pak.xen (CHNK-compressed, listed in the disc's compress.toc); a song the toc
// lacks is asked for at data\songs\<name>_song.pak.xen, uncompressed (probe P1, local_docs/132); the banks are
// data\music\<name>_1/_2/_3/_preview.fsb.xen.
//
// The songs are disc-like: their props are referenced from gh_songlist_props directly, not from
// download_songlist_props (whose sources, the GH5-era slots among them, are downloaded content the game looks for in a
// content folder), so is_song_downloaded says no and load_songqpak / SongAudioLoad use the disc's paths. Their source
// in gh_songlist has no encryption_type: get_song_encryption_type gives 0 and SAP_Load the loader's scheme 0, GH5's
// (the bank's key made from its file name; local_docs/97).
//
// ghwor.clonehero_songs = false: nothing is added (the game as it ships).

#include "clonehero_songs.h"

#include "clonehero_audio.h"
#include "clonehero_scores.h"

#include "guest_qb.h"
#include "settings.h"

#include <rex/filesystem/file_system_error.h>
#include <rex/filesystem/file_system_provider.h>
#include <rex/kernel/heap.h>
#include <rex/logging/log_category.h>
#include <rex/ppc/context.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <unordered_set>
#include <vector>

namespace clonehero_songs {
namespace {

using namespace guest_qb;
namespace fs = rex::filesystem;

constexpr uint8_t kTypeGlobalReference = 26;  // $name: a struct's component that brings in a global's components

// The WoR song whose Quickplay+ challenges our songs share (challenge_props: the game's own goals, by part).
constexpr const char* kChallengeSong = "again";

struct Song {
  std::string id;
  std::map<std::string, std::string> fields;
  std::vector<std::pair<std::string, std::filesystem::path>> files;  // game path, host path
  clonehero_audio::SongAudio audio;  // the song's own audio files (stem=<name>|<path>), its banks made from them
  std::string Get(const std::string& key) const {
    const auto it = fields.find(key);
    return it == fields.end() ? std::string() : it->second;
  }
  int GetInt(const std::string& key, int fallback) const {
    const std::string v = Get(key);
    return v.empty() ? fallback : std::atoi(v.c_str());
  }
};

std::mutex g_mutex;
std::vector<Song> g_songs;  // the library read by CreateProvider, used by Register
std::unordered_set<uint32_t> g_keys;  // their keys (Register)

std::filesystem::path LibraryPath() {
  return ghwor::SettingValue<std::filesystem::path>("app.user_root", {}) / "clonehero" / "library.txt";
}

std::vector<Song> ReadLibrary(const std::filesystem::path& path) {
  std::vector<Song> songs;
  std::ifstream in(path, std::ios::binary);
  std::string line;
  while (std::getline(in, line)) {
    if (line.starts_with("\xEF\xBB\xBF")) line.erase(0, 3);  // a UTF-8 BOM
    line = Trim(line);
    if (line.empty() || line[0] == '#') continue;
    if (line == "[song]") {
      songs.emplace_back();
      continue;
    }
    const size_t eq = line.find('=');
    if (songs.empty() || eq == std::string::npos) continue;
    const std::string key = Trim(line.substr(0, eq));
    const std::string value = Trim(line.substr(eq + 1));
    if (key == "file") {
      const size_t bar = value.find('|');
      if (bar == std::string::npos) continue;
      const std::u8string host(value.begin() + bar + 1, value.end());
      // A path without a drive is beside the library (the launcher's charts\<id>_song.pak.xen).
      songs.back().files.emplace_back(value.substr(0, bar), path.parent_path() / std::filesystem::path(host));
    } else if (key == "stem") {
      const size_t bar = value.find('|');
      if (bar == std::string::npos) continue;
      const std::u8string host(value.begin() + bar + 1, value.end());
      songs.back().audio.stems[value.substr(0, bar)].path = std::filesystem::path(host);
    } else if (key == "stem_part") {
      const size_t bar = value.find('|'), bar2 = bar == std::string::npos ? bar : value.find('|', bar + 1);
      if (bar2 == std::string::npos) continue;
      clonehero_audio::FileSpan& span = songs.back().audio.stems[value.substr(0, bar)];
      span.parts = clonehero_audio::ParseParts(value.substr(bar + 1, bar2 - bar - 1));
      span.mask = clonehero_audio::ParseMask(value.substr(bar2 + 1));
    } else if (key == "package") {
      songs.back().audio.package.path = std::filesystem::path(std::u8string(value.begin(), value.end()));
    } else if (key == "package_size") {
      songs.back().audio.package.size = uint64_t(std::atoll(value.c_str()));
    } else if (key == "extents") {
      songs.back().audio.package.parts = clonehero_audio::ParseParts(value);
    } else if (key == "mix") {
      const size_t bar = value.find('|');
      if (bar == std::string::npos) continue;
      songs.back().audio.package.mixes[value.substr(0, bar)] = clonehero_audio::ParseMix(value.substr(bar + 1));
    } else if (key == "rate") {
      songs.back().audio.rate = uint32_t(std::atoi(value.c_str()));
    } else if (key == "frames") {
      songs.back().audio.frames = uint64_t(std::atoll(value.c_str()));
    } else if (key == "gain_db") {
      songs.back().audio.gain_db = float(std::atof(value.c_str()));
      songs.back().audio.gain_given = true;
    } else if (key == "preview_start") {
      songs.back().audio.preview_start_ms = uint32_t(std::atoi(value.c_str()));
    } else if (key == "id") {
      songs.back().id = value;
    } else {
      songs.back().fields[key] = value;
    }
  }
  std::erase_if(songs, [](const Song& s) { return s.id.empty(); });
  return songs;
}

std::string Lower(std::string s) {
  for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

// The library's files as a tree: folders made from the paths, each file a host file read where it is.
class LibraryProvider final : public fs::IFileSystemProvider {
 public:
  void AddFile(const std::string& game_path, const std::filesystem::path& host) {
    std::error_code ec;
    const uint64_t size = std::filesystem::file_size(host, ec);
    if (ec) {
      REXLOG_WARN("[clone hero] {} not found: {} left out", host.string(), game_path);
      return;
    }
    for (size_t start = 0; start < game_path.size();) {
      size_t end = game_path.find('\\', start);
      const bool last = end == std::string::npos;
      if (last) end = game_path.size();
      Entry& entry = entries_[Lower(game_path.substr(0, end))];
      entry.path = game_path.substr(0, end);
      entry.name = game_path.substr(start, end - start);
      if (last) {
        entry.size = size;
        entry.open = [host, size]() -> std::unique_ptr<fs::IFileReader> {
          std::FILE* file = _wfopen(host.c_str(), L"rb");
          if (!file) return nullptr;
          return std::make_unique<HostReader>(file, size);
        };
      } else {
        entry.directory = true;
      }
      start = end + 1;
    }
    ++files_;
  }
  // A file made by `open` at each opening, `size` bytes.
  void AddMade(const std::string& game_path, uint64_t size, std::function<std::unique_ptr<fs::IFileReader>()> open) {
    for (size_t start = 0; start < game_path.size();) {
      size_t end = game_path.find('\\', start);
      const bool last = end == std::string::npos;
      if (last) end = game_path.size();
      Entry& entry = entries_[Lower(game_path.substr(0, end))];
      entry.path = game_path.substr(0, end);
      entry.name = game_path.substr(start, end - start);
      if (last) {
        entry.size = size;
        entry.open = std::move(open);
      } else {
        entry.directory = true;
      }
      start = end + 1;
    }
    ++files_;
  }
  int files() const { return files_; }

  rex::Result<fs::FileStat> Stat(std::string_view path) override {
    if (path.empty()) {
      fs::FileStat root;
      root.attributes = fs::FileAttributes::kDirectory;
      return root;
    }
    const auto it = entries_.find(Lower(std::string(path)));
    if (it == entries_.end()) {
      return rex::Err<fs::FileStat>(fs::BuildError(fs::FileSystemError::kNotFound, "not in the Clone Hero library"));
    }
    return Describe(it->second);
  }

  rex::Result<std::vector<fs::FileStat>> List(std::string_view path) override {
    std::vector<fs::FileStat> result;
    const std::string prefix = path.empty() ? std::string() : Lower(std::string(path)) + "\\";
    for (const auto& [key, entry] : entries_) {
      if (key.size() > prefix.size() && key.starts_with(prefix) && key.find('\\', prefix.size()) == std::string::npos) {
        result.push_back(Describe(entry));
      }
    }
    return result;
  }

  rex::Result<std::unique_ptr<fs::IFileReader>> Open(std::string_view path) override {
    const auto it = entries_.find(Lower(std::string(path)));
    if (it == entries_.end() || it->second.directory) {
      return rex::Err<std::unique_ptr<fs::IFileReader>>(
          fs::BuildError(fs::FileSystemError::kNotFound, "not in the Clone Hero library"));
    }
    std::unique_ptr<fs::IFileReader> reader = it->second.open ? it->second.open() : nullptr;
    if (!reader) {
      return rex::Err<std::unique_ptr<fs::IFileReader>>(
          fs::BuildError(fs::FileSystemError::kNotFound, "the Clone Hero library's file is gone"));
    }
    REXLOG_INFO("[clone hero] {} opened", it->second.path);
    return reader;
  }

 private:
  struct Entry {
    std::string name, path;
    bool directory = false;
    uint64_t size = 0;
    std::function<std::unique_ptr<fs::IFileReader>()> open;
  };

  // A host file read at offsets, from any thread.
  class HostReader final : public fs::IFileReader {
   public:
    HostReader(std::FILE* file, uint64_t size) : file_(file), size_(size) {}
    ~HostReader() override { std::fclose(file_); }
    uint64_t GetSize() const override { return size_; }
    rex::Result<size_t> Read(std::span<uint8_t> buffer, uint64_t offset) override {
      std::lock_guard lock(mutex_);
      if (offset >= size_) return size_t(0);
      if (_fseeki64(file_, int64_t(offset), SEEK_SET) != 0) {
        return rex::Err<size_t>(fs::BuildError(fs::FileSystemError::kIO, "seek failed"));
      }
      return std::fread(buffer.data(), 1, buffer.size(), file_);
    }

   private:
    std::FILE* file_;
    uint64_t size_;
    std::mutex mutex_;
  };

  static fs::FileStat Describe(const Entry& e) {
    fs::FileStat info;
    info.name = e.name;
    info.path = e.path;
    info.attributes = e.directory ? fs::FileAttributes::kDirectory : fs::FileAttributes::kReadOnly;
    info.size = e.size;
    info.allocation_size = (e.size + fs::kBytesPerSector - 1) / fs::kBytesPerSector * fs::kBytesPerSector;
    info.create_time = info.access_time = info.write_time = 0x01D0000000000000ull;
    return info;
  }

  std::map<std::string, Entry> entries_;  // by the lower-case path
  int files_ = 0;
};

// One song's props, as the disc's (gh6_songlist_props.again's components), its texts as wide strings.
uint32_t SongProps(uint8_t* base, Arena& arena, const Song& song, uint32_t challenges) {
  StructBuilder s(base, arena);
  s.Add(QbKey("allowed_in_quickplay"), kTypeInteger, 1);
  s.Add(QbKey("artist"), kTypeWideString, GuestWideString(base, arena, song.Get("artist")));
  s.Add(QbKey("checksum"), kTypeName, QbKey(song.id));
  s.Add(QbKey("duration"), kTypeInteger, uint32_t(song.GetInt("duration", 0)));
  s.Add(QbKey("genre"), kTypeName, QbKey(song.Get("genre").empty() ? "Modern Rock" : song.Get("genre")));
  s.Add(QbKey("name"), kTypeString, GuestString(base, arena, song.id));
  s.Add(QbKey("singer"), kTypeName, QbKey(song.Get("singer").empty() ? "male" : song.Get("singer")));
  s.Add(QbKey("title"), kTypeWideString, GuestWideString(base, arena, song.Get("title")));
  s.Add(QbKey("year"), kTypeInteger, uint32_t(song.GetInt("year", 0)));
  for (const char* part : {"guitar", "bass", "vocals", "drums", "band"}) {
    s.Add(QbKey(std::string(part) + "_difficulty_rating"), kTypeInteger, uint32_t(song.GetInt(part, 0)));
  }
  s.Add(QbKey("artist_text"), kTypeGlobalReference, QbKey("artist_text_by"));
  s.Add(QbKey("double_kick"), kTypeInteger, uint32_t(song.GetInt("double_kick", 0)));
  s.Add(QbKey("flags"), kTypeInteger, 0);
  s.Add(QbKey("leaderboard"), kTypeInteger, 0);
  s.Add(QbKey("original_artist"), kTypeInteger, 1);
  s.Add(QbKey("thin_fretbar_8note_params_low_bpm"), kTypeInteger, 1);
  s.Add(QbKey("thin_fretbar_8note_params_high_bpm"), kTypeInteger, 150);
  s.Add(QbKey("thin_fretbar_16note_params_low_bpm"), kTypeInteger, 1);
  s.Add(QbKey("thin_fretbar_16note_params_high_bpm"), kTypeInteger, 120);
  // The drum kit's sounds: WoR's generic kit (a song's own kick / snare are paks of its name, data\compressed\pak\
  // <name>_kick.pak.xen, which our songs do not have).
  for (const char* piece : {"cymbal", "drum_kit", "hihat", "kick", "snare", "tom1", "tom2"}) {
    s.Add(QbKey(piece), kTypeString, GuestString(base, arena, "ModernRock"));
  }
  s.Add(QbKey("overall_song_volume"), kTypeFloat, 0);
  if (challenges) s.Add(QbKey("challenge_props"), kTypeStruct, challenges);
  return s.address();
}

}  // namespace

std::shared_ptr<rex::filesystem::IFileSystemProvider> CreateProvider() {
  std::lock_guard lock(g_mutex);
  g_songs.clear();
  if (!ghwor::GetSettings().clonehero_songs.Get()) return nullptr;
  const std::filesystem::path path = LibraryPath();
  std::error_code ec;
  if (!std::filesystem::exists(path, ec)) {
    REXLOG_INFO("[clone hero] no library ({})", path.string());
    return nullptr;
  }
  g_songs = ReadLibrary(path);
  // A Rock Band song whose package is gone or is another one now: left out until the launcher scans again.
  std::erase_if(g_songs, [](const Song& song) {
    const clonehero_audio::PackageAudio& package = song.audio.package;
    if (package.path.empty()) return false;
    std::error_code error;
    const uint64_t size = std::filesystem::file_size(package.path, error);
    if (!error && size == package.size && !package.parts.empty()) return false;
    const std::u8string name = package.path.u8string();
    REXLOG_WARN("[clone hero] {}: its package {} {}: left out", song.id, std::string(name.begin(), name.end()),
                error ? "is not there" : "has changed");
    return true;
  });
  auto provider = std::make_shared<LibraryProvider>();
  for (Song& song : g_songs) {
    for (const auto& [game_path, host] : song.files) provider->AddFile(game_path, host);
    if (song.audio.empty()) continue;
    // The launcher's index gives the rate, the length and the gain: the files are not opened at the start.
    const bool known = song.audio.rate && song.audio.frames && song.audio.gain_given;
    if (!known && !clonehero_audio::Measure(song.audio)) {
      REXLOG_WARN("[clone hero] {}: no audio file read, its banks not made", song.id);
      continue;
    }
    using clonehero_audio::Bank;
    for (const auto& [bank, suffix] : {std::pair{Bank::k1, "1"}, std::pair{Bank::k2, "2"}, std::pair{Bank::k3, "3"},
                                       std::pair{Bank::kPreview, "preview"}}) {
      const std::string name = song.id + "_" + suffix;
      const Bank b = bank;
      provider->AddMade("data\\music\\" + name + ".fsb.xen", clonehero_audio::BankSize(song.audio, b),
                        [audio = song.audio, b, name]() { return clonehero_audio::OpenBank(audio, b, name); });
    }
    REXLOG_INFO("[clone hero] {}: {}, {} Hz, {:.1f} s, gain {:+.1f} dB{}", song.id,
                song.audio.package.path.empty() ? std::to_string(song.audio.stems.size()) + " audio files"
                                                : "a Rock Band package's audio",
                song.audio.rate, double(song.audio.frames) / song.audio.rate, song.audio.gain_db,
                song.audio.gain_given ? " (the library's)" : " (measured)");
  }
  REXLOG_INFO("[clone hero] library {}: {} songs, {} files laid over game:", path.string(), g_songs.size(),
              provider->files());
  if (g_songs.empty()) return nullptr;
  return provider;
}

uint32_t SongCount() {
  std::lock_guard lock(g_mutex);
  return uint32_t(g_songs.size());
}

bool IsOwnSong(uint32_t key) {
  std::lock_guard lock(g_mutex);
  return g_keys.contains(key);
}

std::vector<uint32_t> FourLaneSongs() {
  std::lock_guard lock(g_mutex);
  std::vector<uint32_t> keys;
  for (const Song& song : g_songs) {
    if (song.GetInt("drum_lanes", 0) == 4) keys.push_back(QbKey(song.id));
  }
  return keys;
}

int Register(uint8_t* base, rex::kernel::ISystemHeap* memory) {
  std::lock_guard lock(g_mutex);
  if (g_songs.empty() || !base || !memory) return 0;
  const uint32_t size = 4096 + 1024 * uint32_t(g_songs.size());  // a song's props take ~600 bytes
  const uint32_t block = memory->SystemHeapAlloc(size);
  if (!block) return -1;
  Arena arena(base, block, size);
  const uint32_t gh_songlist = GlobalArray(base, "gh_songlist");
  const uint32_t gh_songlist_props = GlobalStruct(base, "gh_songlist_props");
  if (!gh_songlist || !gh_songlist_props) {
    REXLOG_WARN("[clone hero] the game's gh_songlist / gh_songlist_props not found: no song added");
    return -1;
  }
  uint32_t challenges = 0;
  if (const uint32_t disc = GlobalStruct(base, "gh6_songlist_props")) {
    const uint32_t like = Component(base, disc, QbKey(kChallengeSong));
    const uint32_t like_struct = like && base[like + 2] == kTypeStruct ? L32(base, like + 8) : 0;
    const uint32_t c = like_struct ? Component(base, like_struct, QbKey("challenge_props")) : 0;
    challenges = c && base[c + 2] == kTypeStruct ? L32(base, c + 8) : 0;
  }
  // The sources: Clone Hero's songs and Rock Band's, each when it has any.
  struct Source {
    const char *key, *name, *list, *props;  // the library's source=, the list's heading, our globals
  };
  static constexpr Source kSources[] = {{"", "Clone Hero", "clonehero_songlist", "clonehero_songlist_props"},
                                        {"rockband", "Rock Band", "rockband_songlist", "rockband_songlist_props"}};
  for (const Source& kind : kSources) {
    StructBuilder props(base, arena);
    std::vector<uint32_t> list;
    for (const Song& song : g_songs) {
      if (song.Get("source") != kind.key) continue;
      props.Add(QbKey(song.id), kTypeStruct, SongProps(base, arena, song, challenges));
      list.push_back(QbKey(song.id));
    }
    if (list.empty()) continue;
    StructBuilder source(base, arena);
    source.Add(QbKey("list"), kTypeName, QbKey(kind.list));
    source.Add(QbKey("props"), kTypeName, QbKey(kind.props));
    source.Add(QbKey("frontend_desc"), kTypeWideString, GuestWideString(base, arena, kind.name));
    source.Add(QbKey("crc"), kTypeName, QbKey(*kind.key ? kind.key : "clonehero"));
    if (arena.failed() ||
        !SetGlobal(base, arena, QbKey(kind.list), kTypeArray, MakeArray(base, arena, kTypeName, list, 0)) ||
        !SetGlobal(base, arena, QbKey(kind.props), kTypeStruct, props.address()) ||
        !AppendToArray(base, arena, gh_songlist, {source.address()}) ||
        !AppendComponent(base, arena, gh_songlist_props, 0, kTypeGlobalReference, QbKey(kind.props))) {
      REXLOG_WARN("[clone hero] the songs' data not made (the arena of {} bytes is full?): no song added", size);
      return -1;
    }
    REXLOG_INFO("[clone hero] {} songs in the song list's \"{}\" source", list.size(), kind.name);
  }
  std::map<uint32_t, std::string> ids;
  for (const Song& song : g_songs) {
    ids[QbKey(song.id)] = song.id;
    g_keys.insert(QbKey(song.id));
  }
  clonehero_scores::Init(base, memory, ids);
  return int(g_songs.size());
}

}  // namespace clonehero_songs
