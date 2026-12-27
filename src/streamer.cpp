// ghwor - streamer mode (streamer.h; docs/technical/streamer-mode.md, local_docs/180).
//
// One file, <user data>\streamer\currentsong.txt (UTF-8), written when a song's
// music starts and emptied when it stops, so an OBS Text source reading it shows the song while it plays and nothing in
// the menus. Its text is ghwor.streamer_format with its placeholders: %s the song, %a the
// artist, %b the album, %y the year, %g the genre, %p the playlist, %c the charter, %n a new line and %i the
// cover picture's path (the player's own songs' album.png / .jpg in their folder; empty for the others).
//
// The song is the first player in the game's current_song_name when SAP_Play starts its music (Quickplay+, a
// setlist's songs, Party Play's, practice, online; WoR leaves $current_song at none). Its texts: the player's own songs' from their library (clonehero_songs::SongTextOf); the others' from their
// props in gh_songlist_props (the disc's, the downloaded content's: title, artist, year, album_title and genre when it
// is a text). The disc's titles and artists are localized keys (title = qs'Again'): their text in the player's
// language is the game's own lookup's, sub_823D7288 -> sub_82521418, a hash table at 0x82994AC0 ([+0] its bits, [+4]
// its buckets of 12 bytes {key, the string's object, next}, the text at the object's +4), read here on the main
// thread. Left out: the calibration screen's song (calibrate_lag_enabled). The file is written on a thread of its own,
// through a temporary file renamed over it (OBS never reads half of it).

#include "streamer.h"

#include "clonehero_songs.h"
#include "guest_qb.h"
#include "phone_page.h"
#include "settings.h"
#include "timing_report.h"

#include <rex/logging/log_category.h>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <optional>
#include <string>
#include <system_error>
#include <thread>

namespace {

using namespace guest_qb;

// The game's localized texts: a key -> its text (sub_823D7288's table).
constexpr uint32_t kTextTable = 0x82994AC0;
// $name: a struct's component that brings in a global's components (gh_songlist_props' own).
constexpr uint8_t kTypeGlobalReference = 26;

std::filesystem::path FilePath() {
  return ghwor::SettingValue<std::filesystem::path>("app.user_root", {}) / "streamer" / "currentsong.txt";
}

// A UTF-16 code unit sequence as UTF-8.
void AppendUtf8(std::string& out, uint32_t cp) {
  if (cp < 0x80) {
    out += char(cp);
  } else if (cp < 0x800) {
    out += char(0xC0 | (cp >> 6));
    out += char(0x80 | (cp & 0x3F));
  } else if (cp < 0x10000) {
    out += char(0xE0 | (cp >> 12));
    out += char(0x80 | ((cp >> 6) & 0x3F));
    out += char(0x80 | (cp & 0x3F));
  } else {
    out += char(0xF0 | (cp >> 18));
    out += char(0x80 | ((cp >> 12) & 0x3F));
    out += char(0x80 | ((cp >> 6) & 0x3F));
    out += char(0x80 | (cp & 0x3F));
  }
}

std::string WideText(const uint8_t* base, uint32_t a) {
  std::string out;
  for (size_t i = 0; i < 1024; ++i) {
    uint32_t c = (base[a + 2 * i] << 8) | base[a + 2 * i + 1];
    if (!c) break;
    if (c >= 0xD800 && c < 0xDC00) {
      const uint32_t low = (base[a + 2 * i + 2] << 8) | base[a + 2 * i + 3];
      if (low >= 0xDC00 && low < 0xE000) {
        c = 0x10000 + ((c - 0xD800) << 10) + (low - 0xDC00);
        ++i;
      }
    }
    AppendUtf8(out, c);
  }
  return out;
}

std::string NarrowText(const uint8_t* base, uint32_t a) {
  std::string out;
  for (size_t i = 0; i < 1024 && base[a + i]; ++i) AppendUtf8(out, base[a + i]);  // Latin-1
  return out;
}

// A localized key's text in the player's language (the game's table); empty when it has none.
std::string LocalizedText(const uint8_t* base, uint32_t key) {
  const uint32_t bits = L32(base, kTextTable);
  const uint32_t buckets = L32(base, kTextTable + 4);
  if (!buckets || bits > 24) return {};
  uint32_t entry = buckets + 12 * (key & ((1u << bits) - 1));
  for (int guard = 0; entry && guard < 100000; ++guard) {
    if (L32(base, entry) == key && L32(base, entry + 4)) {
      // The entry holds the string's object; its text is at +4 (sub_823D7288: lwz r3,4(r3) after the look-up), wide
      // (UTF-16, big-endian) as all the game's texts.
      const uint32_t text = L32(base, L32(base, entry + 4) + 4);
      return text ? WideText(base, text) : std::string();
    }
    entry = L32(base, entry + 8);
  }
  return {};
}

// A component's text: a wide or C string, or a localized key's text.
std::string ComponentText(const uint8_t* base, uint32_t c) {
  if (!c) return {};
  const uint32_t v = L32(base, c + 8);
  switch (base[c + 2]) {
    case kTypeWideString:
      return v ? WideText(base, v) : std::string();
    case kTypeString:
      return v ? NarrowText(base, v) : std::string();
    case kTypeLocalized:
      return LocalizedText(base, v);
    case kTypeInteger:
      return std::to_string(int32_t(v));
    default:
      return {};
  }
}

// A struct's component of `key`, the last one, as the game's lookup keeps it.
uint32_t LastComponent(const uint8_t* base, uint32_t s, uint32_t key) {
  uint32_t found = 0;
  for (uint32_t c = L32(base, s + 4), guard = 0; c && guard < 100000; c = L32(base, c + 12), ++guard) {
    if (L32(base, c + 4) == key) found = c;
  }
  return found;
}

// A song's props struct in gh_songlist_props: its own component, or one of the structs it refers to (the disc's
// gh6_songlist_props, download_songlist_props, the player's own songs').
uint32_t SongProps(const uint8_t* base, uint32_t song) {
  const uint32_t all = GlobalStruct(base, "gh_songlist_props");
  if (!all) return 0;
  uint32_t found = 0;
  for (uint32_t c = L32(base, all + 4), guard = 0; c && guard < 1000; c = L32(base, c + 12), ++guard) {
    const uint32_t key = L32(base, c + 4);
    if (key == song && base[c + 2] == kTypeStruct) {
      found = L32(base, c + 8);
    } else if (!key && (base[c + 2] == kTypeGlobalReference || base[c + 2] == kTypeName)) {
      const uint32_t node = GlobalNode(base, L32(base, c + 8));
      if (!node || base[node + 2] != kTypeStruct) continue;
      const uint32_t props = LastComponent(base, L32(base, node + 12), song);
      if (props && base[props + 2] == kTypeStruct) found = L32(base, props + 8);
    }
  }
  return found;
}

struct Texts {
  std::string title, artist, album, year, genre, playlist, charter, cover;
};

std::string CoverOf(const std::filesystem::path& folder) {
  if (folder.empty()) return {};
  std::error_code ec;
  for (const char* name : {"album.png", "album.jpg", "album.jpeg"}) {
    const std::filesystem::path p = folder / name;
    if (std::filesystem::is_regular_file(p, ec)) {
      const std::u8string u = p.u8string();
      return std::string(u.begin(), u.end());
    }
  }
  return {};
}

std::optional<Texts> SongTexts(const uint8_t* base, uint32_t song) {
  Texts t;
  clonehero_songs::SongText own;
  if (clonehero_songs::SongTextOf(song, own)) {
    t = {own.title, own.artist, own.album, own.year, own.genre, own.playlist, own.charter, CoverOf(own.folder)};
    return t;
  }
  const uint32_t props = SongProps(base, song);
  if (!props) return std::nullopt;
  t.title = ComponentText(base, LastComponent(base, props, QbKey("title")));
  t.artist = ComponentText(base, LastComponent(base, props, QbKey("artist")));
  t.album = ComponentText(base, LastComponent(base, props, QbKey("album_title")));
  t.year = ComponentText(base, LastComponent(base, props, QbKey("year")));
  t.genre = ComponentText(base, LastComponent(base, props, QbKey("genre")));
  return t;
}

// The format with the song's texts in place of the placeholders.
std::string Formatted(const std::string& format, const Texts& t) {
  std::string out;
  for (size_t i = 0; i < format.size(); ++i) {
    if (format[i] != '%' || i + 1 >= format.size()) {
      out += format[i];
      continue;
    }
    switch (format[++i]) {
      case 's': out += t.title; break;
      case 'a': out += t.artist; break;
      case 'b': out += t.album; break;
      case 'y': out += t.year; break;
      case 'g': out += t.genre; break;
      case 'p': out += t.playlist; break;
      case 'c': out += t.charter; break;
      case 'i': out += t.cover; break;
      case 'n': out += "\r\n"; break;
      case '%': out += '%'; break;
      default:
        out += '%';
        out += format[i];
    }
  }
  return out;
}

// The writer: the latest text, written on a thread of its own.
std::mutex g_mutex;
std::condition_variable g_wake;
std::optional<std::string> g_pending;
bool g_started = false;

void WriteFile(const std::string& text) {
  const std::filesystem::path path = FilePath();
  std::error_code ec;
  std::filesystem::create_directories(path.parent_path(), ec);
  const std::filesystem::path temp = path.parent_path() / "currentsong.tmp";
  {
    std::ofstream f(temp, std::ios::binary | std::ios::trunc);
    if (!f) {
      REXLOG_WARN("[streamer] {} not written", path.string());
      return;
    }
    f.write(text.data(), std::streamsize(text.size()));
  }
  // OBS opens the file to read it now and then: a replace refused while it does is tried again.
  for (int attempt = 0; attempt < 25; ++attempt) {
    ec.clear();
    std::filesystem::rename(temp, path, ec);
    if (!ec) return;
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
  }
  REXLOG_WARN("[streamer] {} not replaced: {}", path.string(), ec.message());
}

void Post(std::string text) {
  std::lock_guard lock(g_mutex);
  g_pending = std::move(text);
  if (!g_started) {
    g_started = true;
    std::thread([] {
      for (;;) {
        std::string text;
        {
          std::unique_lock lock(g_mutex);
          g_wake.wait(lock, [] { return g_pending.has_value(); });
          text = std::move(*g_pending);
          g_pending.reset();
        }
        WriteFile(text);
      }
    }).detach();
  }
  g_wake.notify_one();
}

bool On() {
  static const bool on = ghwor::GetSettings().streamer.Get();
  return on;
}

bool g_showing = false;  // the main thread's: a song's texts are in the file

// The players: their count and the array of pointers to their structs (as src/lyrics.cpp reads them).
constexpr uint32_t kPlayerCount = 0x828BC510;
constexpr uint32_t kPlayerArray = 0x828BC514;
constexpr uint32_t kPlayerInGame = 156;
constexpr uint32_t kPlayerSong = 336;  // current_song_name, set as its notes are made (setup_gemarrays)

// The song playing: the first player in the game's current_song_name. The global $current_song is not it: WoR leaves
// it at none (its scripts ask Playlist_GetCurrentSong), so it is only the last resort.
uint32_t CurrentSong(const uint8_t* base) {
  static const uint32_t none = QbKey("none");
  const uint32_t array = L32(base, kPlayerArray);
  const int32_t count = std::min(int32_t(L32(base, kPlayerCount)), 16);
  for (int32_t i = 0; array && i < count; ++i) {
    const uint32_t player = L32(base, array + 4 * i);
    if (!player || L32(base, player + kPlayerInGame) != 1) continue;
    const uint32_t song = L32(base, player + kPlayerSong);
    if (song && song != none) return song;
  }
  const uint32_t current = GlobalNode(base, QbKey("current_song"));
  if (current && base[current + 2] == kTypeName) {
    const uint32_t song = L32(base, current + 12);
    if (song && song != none) return song;
  }
  return 0;
}

}  // namespace

namespace ghwor::streamer {

std::string TextOf(const uint8_t* base, uint32_t component) { return ComponentText(base, component); }

void Start() {
  if (!On()) return;
  REXLOG_INFO("[streamer] the song playing written to {} (format \"{}\")", FilePath().string(),
              ghwor::GetSettings().streamer_format.Get());
  Post({});
}

void SongStarted() {
  const bool phone = !phone_page::Address().empty();
  if (!On() && !phone) return;
  uint8_t* base = GuestBase();
  if (!base) return;
  const uint32_t calibrating = GlobalNode(base, QbKey("calibrate_lag_enabled"));
  if (calibrating && base[calibrating + 2] == kTypeInteger && L32(base, calibrating + 12) == 1) return;
  const uint32_t song = CurrentSong(base);
  if (!song) {
    REXLOG_INFO("[streamer] the music starts but no player has a song: nothing written");
    return;
  }
  if (phone) timing_report::Begin(song);
  const std::optional<Texts> texts = SongTexts(base, song);
  if (!texts) {
    REXLOG_INFO("[streamer] song {:08X} has no props: nothing written", song);
    return;
  }
  if (phone) phone_page::Playing(texts->title, texts->artist);
  if (!On()) return;
  const std::string text = Formatted(ghwor::GetSettings().streamer_format.Get(), *texts);
  REXLOG_INFO("[streamer] now playing: {} - {}{}", texts->title, texts->artist,
              texts->cover.empty() ? "" : " (with a cover)");
  g_showing = true;
  Post(text);
}

std::string TitleOf(const uint8_t* base, uint32_t song) {
  const std::optional<Texts> texts = SongTexts(base, song);
  return texts ? texts->title : std::string();
}

void SongEnded() {
  timing_report::End();
  phone_page::Playing({}, {});
  if (!On() || !g_showing) return;
  g_showing = false;
  Post({});
}

}  // namespace ghwor::streamer
