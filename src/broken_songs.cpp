// ghwor - the songs that do not load (broken_songs.h; docs/technical/broken-songs.md, local_docs/220, issue #50).
//
// The game never says which song it could not load: load_songqpak and SongAudioLoad throw the song away and call
// downloadcontentlost, whose dialog names a package at most, and get_random_song (Party Play's next song, among others)
// may pick the same one again. A damaged file may also stop the game before any of that.
//
// The scripts tell this file of each song (ghwor_song_note, src/imported_scripts.cpp): it is loading, its files or its
// audio failed, it was given up. A downloadable (or imported) song's file that cannot be opened never gets that far: the
// engine runs file_media_lost_event itself, whose downloadcontentlost ends the scripts that were loading the song. So
// downloadcontentlost, which every failure goes through, tells it too, and the song still loading is the one that failed.
// The host does the rest:
//  - Its name goes in the log before it loads, and in <user data>\loading_song.txt until its music starts. That file
//    still there at the next start: the game ended while loading it.
//  - One that fails goes in <user data>\broken_songs.txt, a line each: the date, the song, the artist, where it is
//    from, what happened and its key. The player may read it, and delete a line or the whole file.
//  - get_random_song passes over the songs of the list ($ghwor_song_broken), for its first thousand tries: with nothing
//    else left it picks as the game does.
//  - A song of the list whose music starts is taken off it.
//
// The state is the main thread's, under a mutex: the files are written from it whole, on the spot when a song starts
// loading or fails (a crash may come next), on a thread of their own when the music starts.

#include "broken_songs.h"

#include "guest_qb.h"
#include "settings.h"
#include "song_texts.h"

#include <rex/logging/log_category.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

namespace {

using namespace guest_qb;

// What ghwor_song_note says ($ghwor_song_note_what).
enum Note : uint32_t { kLoading = 1, kGivenUp = 2, kFilesFailed = 3, kAudioFailed = 4, kContentLost = 5 };

// A song still loading after this long, when the game is closed, is taken as one that never would.
constexpr std::chrono::seconds kTooLong{90};

struct Song {
  std::string title, artist, source;  // UTF-8, without the file's separators
};
struct Entry {
  Song song;
  std::string date, reason;
};
struct Loading {
  uint32_t key = 0;
  Song song;
  std::chrono::steady_clock::time_point since;
};

std::mutex g_mutex;
std::map<uint32_t, Entry> g_broken;
std::optional<Loading> g_loading;
bool g_list_changed = false;

std::filesystem::path File(const char* name) {
  return ghwor::SettingValue<std::filesystem::path>("app.user_root", {}) / name;
}
std::filesystem::path ListPath() { return File("broken_songs.txt"); }
std::filesystem::path LoadingPath() { return File("loading_song.txt"); }

// A path for the log (UTF-8 whatever the letters of the player's folders).
std::string PathText(const std::filesystem::path& path) {
  const std::u8string text = path.u8string();
  return std::string(text.begin(), text.end());
}

// A text for a line of the files.
std::string Clean(std::string s) {
  for (char& c : s) {
    if (c == '|') c = '/';
    if (uint8_t(c) < 0x20) c = ' ';
  }
  return s;
}

std::string Trimmed(std::string_view s) {
  while (!s.empty() && (s.front() == ' ' || s.front() == '\r')) s.remove_prefix(1);
  while (!s.empty() && (s.back() == ' ' || s.back() == '\r')) s.remove_suffix(1);
  return std::string(s);
}

std::string Today() {
  const std::time_t now = std::time(nullptr);
  std::tm local{};
#ifdef _WIN32
  localtime_s(&local, &now);
#else
  localtime_r(&now, &local);
#endif
  char text[32];
  std::strftime(text, sizeof(text), "%Y-%m-%d %H:%M", &local);
  return text;
}

std::string Label(const Song& s) {
  return (s.title.empty() ? "a song without a title" : "\"" + s.title + "\"") +
         (s.artist.empty() ? "" : " by " + s.artist) + (s.source.empty() ? "" : " (" + s.source + ")");
}

Song SongOf(const uint8_t* base, uint32_t key) {
  Song s;
  const std::optional<ghwor::SongTexts> t = ghwor::TextsOfSong(base, key);
  if (!t) return s;
  s.title = Clean(t->title);
  s.artist = Clean(t->artist);
  if (t->own) {
    s.source = Clean("own song, " + PathText(t->folder));
  } else {
    s.source = Clean((t->downloaded ? "downloadable content" : "the game's disc") +
                     (t->name.empty() ? std::string() : ", " + t->name));
  }
  return s;
}

// A line of the list: "date | song | artist | source | reason | key".
std::string Line(uint32_t key, const Entry& e) {
  char hex[16];
  std::snprintf(hex, sizeof(hex), "%08X", key);
  return e.date + " | " + e.song.title + " | " + e.song.artist + " | " + e.song.source + " | " + e.reason + " | " + hex;
}

std::optional<std::pair<uint32_t, Entry>> ParseLine(const std::string& line) {
  std::vector<std::string> parts;
  std::istringstream in(line);
  for (std::string part; std::getline(in, part, '|');) parts.push_back(Trimmed(part));
  if (parts.size() != 6 || parts[5].size() != 8) return std::nullopt;
  char* end = nullptr;
  const uint32_t key = uint32_t(std::strtoul(parts[5].c_str(), &end, 16));
  if (!key || !end || *end) return std::nullopt;
  return std::pair{key, Entry{{parts[1], parts[2], parts[3]}, parts[0], parts[4]}};
}

// The files as the state says (g_mutex held).
void WriteFiles() {
  std::error_code ec;
  if (g_loading) {
    std::ofstream f(LoadingPath(), std::ios::binary | std::ios::trunc);
    f << Line(g_loading->key, {g_loading->song, Today(), "loading"}) << "\n";
  } else {
    std::filesystem::remove(LoadingPath(), ec);
  }
  if (!g_list_changed) return;
  g_list_changed = false;
  if (g_broken.empty()) {
    std::filesystem::remove(ListPath(), ec);
    return;
  }
  std::ofstream f(ListPath(), std::ios::binary | std::ios::trunc);
  f << "# The songs that did not load. The game writes a line when one fails and leaves it out of its random picks (Party\r\n"
       "# Play). A song that loads again is taken off. Delete a line, or this file, to let a song back in.\r\n"
       "# date | song | artist | where it is from | what happened | its key\r\n";
  for (const auto& [key, entry] : g_broken) f << Line(key, entry) << "\r\n";
  if (!f) REXLOG_WARN("[songs] {} not written", PathText(ListPath()));
}

// A song into the list (g_mutex held).
void Add(uint32_t key, const Song& song, const std::string& reason) {
  g_broken[key] = {song, Today(), reason};
  g_list_changed = true;
  REXLOG_WARN("[songs] {:08X} {} did not load: {}. Written to {}", key, Label(song), reason, PathText(ListPath()));
}

uint32_t GlobalWord(const uint8_t* base, const char* name) {
  const uint32_t node = GlobalNode(base, QbKey(name));
  return node ? L32(base, node + 12) : 0;
}

void TakeNote(uint8_t* base, uint32_t key, uint32_t what) {
  static const uint32_t none = QbKey("none"), jam = QbKey("jamsession");
  std::lock_guard lock(g_mutex);
  if (what == kGivenUp) {
    if (g_loading) {
      g_loading.reset();
      WriteFiles();
    }
    return;
  }
  if (what == kContentLost) {
    // After a note of its files or its audio, or with no song on its way (a venue, the song list): nothing to add.
    if (!g_loading) return;
    const Loading lost = *g_loading;
    g_loading.reset();
    Add(lost.key, lost.song,
        GlobalWord(base, "current_song_qpak") == lost.key ? "a file was lost while loading it" : "its files did not load");
    WriteFiles();
    // For the game's message (create_downloadcontentlost_menu).
    if (const uint32_t node = GlobalNode(base, QbKey("ghwor_song_failed"))) S32(base, node + 12, lost.key);
    return;
  }
  if (!key || key == none || key == jam) return;
  if (what == kLoading) {
    if (g_loading && g_loading->key == key) return;  // its files, then the song itself: one load
    g_loading = {key, SongOf(base, key), std::chrono::steady_clock::now()};
    REXLOG_INFO("[songs] loading {:08X} {}", key, Label(g_loading->song));
    WriteFiles();
  } else if (what == kFilesFailed || what == kAudioFailed) {
    Add(key, SongOf(base, key), what == kFilesFailed ? "its files did not load" : "its audio did not load");
    g_loading.reset();
    WriteFiles();
  }
}

}  // namespace

namespace ghwor::broken_songs {

bool On() {
  static const bool on = ghwor::GetSettings().broken_songs.Get();
  return on;
}

void Start() {
  if (!On()) return;
  std::lock_guard lock(g_mutex);
  std::string line;
  if (std::ifstream f(ListPath(), std::ios::binary); f) {
    while (std::getline(f, line)) {
      if (auto entry = ParseLine(line)) g_broken.insert_or_assign(entry->first, std::move(entry->second));
    }
  }
  if (!g_broken.empty()) {
    REXLOG_INFO("[songs] {} songs in {}: left out of the random picks", g_broken.size(), PathText(ListPath()));
  }
  line.clear();
  if (std::ifstream f(LoadingPath(), std::ios::binary); f) std::getline(f, line);
  if (line.empty()) return;
  if (auto left = ParseLine(line)) Add(left->first, left->second.song, "the game ended while loading it");
  WriteFiles();
}

void Stop(bool crashed) {
  if (!On()) return;
  std::lock_guard lock(g_mutex);
  if (!g_loading) return;
  const auto time = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - g_loading->since);
  if (crashed) {
    Add(g_loading->key, g_loading->song, "the game stopped while loading it");
  } else if (time >= kTooLong) {
    Add(g_loading->key, g_loading->song,
        "still loading after " + std::to_string(time.count()) + " s, when the game was closed");
  }
  g_loading.reset();
  WriteFiles();
}

size_t GlobalsBytes() { return On() ? 5 * 20 : 0; }

void SetGlobals(uint8_t* base, Arena& arena) {
  if (!On()) return;
  if (!SetGlobal(base, arena, QbKey("ghwor_song_note_song"), kTypeName, QbKey("none")) ||
      !SetGlobal(base, arena, QbKey("ghwor_song_note_what"), kTypeInteger, 0) ||
      !SetGlobal(base, arena, QbKey("ghwor_song_note_done"), kTypeInteger, 0) ||
      !SetGlobal(base, arena, QbKey("ghwor_song_broken"), kTypeInteger, 0) ||
      !SetGlobal(base, arena, QbKey("ghwor_song_failed"), kTypeName, QbKey("none"))) {
    REXLOG_WARN("[songs] the scripts' globals not made: the songs that do not load are not written");
  }
}

bool OnResolve(uint8_t* base, uint32_t component) {
  static const uint32_t kDone = QbKey("ghwor_song_note_done"), kBroken = QbKey("ghwor_song_broken");
  const uint32_t global = L32(base, component + 8);
  if (global != kDone && global != kBroken) return false;
  const uint8_t type = base[component + 2];  // a name, or a global's alias (26) as an expression's $name is
  if ((type != kTypeName && type != 26) || !On()) return false;
  const uint32_t song = GlobalWord(base, "ghwor_song_note_song");
  uint32_t answer = 0;
  if (global == kDone) {
    TakeNote(base, song, GlobalWord(base, "ghwor_song_note_what"));
  } else {
    std::lock_guard lock(g_mutex);
    answer = g_broken.contains(song) ? 1 : 0;
  }
  base[component + 2] = kTypeInteger;
  S32(base, component + 8, answer);
  return true;
}

void SongStarted() {
  if (!On()) return;
  std::lock_guard lock(g_mutex);
  if (!g_loading) return;
  if (g_broken.erase(g_loading->key)) {
    g_list_changed = true;
    REXLOG_INFO("[songs] {:08X} {} loads again: taken off the list", g_loading->key, Label(g_loading->song));
  }
  g_loading.reset();
  // Off the main thread: the music starts now.
  std::thread([] {
    std::lock_guard lock(g_mutex);
    WriteFiles();
  }).detach();
}

}  // namespace ghwor::broken_songs
