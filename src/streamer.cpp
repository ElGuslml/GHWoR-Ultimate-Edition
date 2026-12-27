// ghwor - streamer mode (streamer.h; docs/technical/streamer-mode.md, local_docs/180).
//
// One file, <user data>\streamer\currentsong.txt (UTF-8), written when a song's
// music starts and emptied when it stops, so an OBS Text source reading it shows the song while it plays and nothing in
// the menus. Its text is ghwor.streamer_format with its placeholders: %s the song, %a the
// artist, %b the album, %y the year, %g the genre, %p the playlist, %c the charter, %n a new line and %i the
// cover picture's path (the player's own songs' album.png / .jpg in their folder; empty for the others).
//
// The song is the first player in the game's current_song_name when SAP_Play starts its music (Quickplay+, a
// setlist's songs, Party Play's, practice, online; WoR leaves $current_song at none). Its texts are
// src/song_texts.cpp's, read on the main thread. Left out: the calibration screen's song (calibrate_lag_enabled). The
// file is written on a thread of its own, through a temporary file renamed over it (OBS never reads half of it).

#include "streamer.h"

#include "guest_qb.h"
#include "settings.h"
#include "song_texts.h"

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

std::filesystem::path FilePath() {
  return ghwor::SettingValue<std::filesystem::path>("app.user_root", {}) / "streamer" / "currentsong.txt";
}

// The format with the song's texts in place of the placeholders.
std::string Formatted(const std::string& format, const ghwor::SongTexts& t) {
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

void Start() {
  if (!On()) return;
  REXLOG_INFO("[streamer] the song playing written to {} (format \"{}\")", FilePath().string(),
              ghwor::GetSettings().streamer_format.Get());
  Post({});
}

void SongStarted() {
  if (!On()) return;
  uint8_t* base = GuestBase();
  if (!base) return;
  const uint32_t calibrating = GlobalNode(base, QbKey("calibrate_lag_enabled"));
  if (calibrating && base[calibrating + 2] == kTypeInteger && L32(base, calibrating + 12) == 1) return;
  const uint32_t song = CurrentSong(base);
  if (!song) {
    REXLOG_INFO("[streamer] the music starts but no player has a song: nothing written");
    return;
  }
  const std::optional<SongTexts> texts = TextsOfSong(base, song);
  if (!texts) {
    REXLOG_INFO("[streamer] song {:08X} has no props: nothing written", song);
    return;
  }
  const std::string text = Formatted(ghwor::GetSettings().streamer_format.Get(), *texts);
  REXLOG_INFO("[streamer] now playing: {} - {}{}", texts->title, texts->artist,
              texts->cover.empty() ? "" : " (with a cover)");
  g_showing = true;
  Post(text);
}

void SongEnded() {
  if (!On() || !g_showing) return;
  g_showing = false;
  Post({});
}

}  // namespace ghwor::streamer
