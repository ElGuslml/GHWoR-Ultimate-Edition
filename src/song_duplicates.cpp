// ghwor - one entry a song in the song list (ghwor.hide_duplicate_songs).
//
// The same song can come from several places: two of the imported games, the downloadable content, a Guitar Hero III disc
// and a Clone Hero chart. issongavailable is the script that the song lists, the random songs and the saved setlists ask
// about each song (compiled: sub_82295D60). Its every "yes" passes 0x82296548 (r4 = the result, r30 + 80 for true and
// r30 for false; the song's key at r29 + 60). There a song is answered "no" when a better version of it has been
// answered "yes": so a song is never hidden for one that is not installed. Nothing is deleted, and a song's scores stay.
//
// The best first: the sources in gh_songlist's order (each game with its downloads after it), a Guitar Hero III disc's
// songs, then the other songs of the player's own. The game asks in that order, but for the player's own songs, which are
// always there.

#include "song_duplicates.h"

#include "clonehero_songs.h"
#include "guest_qb.h"
#include "settings.h"
#include "song_match.h"
#include "streamer.h"

#include <rex/logging/log_category.h>
#include <rex/ppc/context.h>

#include <algorithm>
#include <chrono>
#include <mutex>

namespace {

using namespace guest_qb;

std::mutex g_mutex;
std::unordered_map<uint32_t, std::vector<uint32_t>> g_better;  // a song -> its better versions
std::unordered_set<uint32_t> g_there;                          // the songs answered "yes" by the game
std::unordered_set<uint32_t> g_hidden;
std::chrono::steady_clock::time_point g_last{};  // the last question
size_t g_told = 0;

// The songs of every source with their texts.
std::vector<song_match::Entry> Songs(const uint8_t* base) {
  std::vector<song_match::Entry> out;
  int place = 0;
  for (const uint32_t source : ArrayStructs(base, GlobalArray(base, "gh_songlist"))) {
    ++place;
    const uint32_t crc = Component(base, source, QbKey("crc")), props = Component(base, source, QbKey("props"));
    const uint32_t node = props ? GlobalNode(base, L32(base, props + 8)) : 0;
    if (!node || base[node + 2] != kTypeStruct) continue;
    const uint32_t id = crc ? L32(base, crc + 8) : 0;
    const int rank = id == QbKey("gh3") ? 1000 : id == QbKey("clonehero") ? 2000 : place;
    for (uint32_t c = L32(base, L32(base, node + 12) + 4); c; c = L32(base, c + 12)) {
      if (base[c + 2] != kTypeStruct || !L32(base, c + 4)) continue;
      const uint32_t song = L32(base, c + 8);
      song_match::Entry e;
      e.key = L32(base, c + 4);
      e.source = rank;
      e.own = clonehero_songs::IsOwnSong(e.key);
      e.title = ghwor::streamer::TextOf(base, Component(base, song, QbKey("title")));
      e.artist = ghwor::streamer::TextOf(base, Component(base, song, QbKey("artist")));
      e.coop = e.title.find("(Co-op)") != std::string::npos || e.title.find("(Co-Op)") != std::string::npos;
      out.push_back(std::move(e));
    }
  }
  return out;
}

bool Hidden(const uint8_t* base, uint32_t key) {
  if (!ghwor::GetSettings().hide_duplicate_songs.Get()) return false;
  std::lock_guard lock(g_mutex);
  // A list asks about every song in one go: the songs are read again for each (one downloaded since, a text loaded).
  const auto now = std::chrono::steady_clock::now();
  if (now - g_last > std::chrono::seconds(3)) {
    const std::vector<song_match::Entry> songs = Songs(base);
    g_better = song_match::Better(songs);
    for (const song_match::Entry& e : songs) {
      if (e.own) g_there.insert(e.key);
    }
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - now);
    if (g_better.size() + g_hidden.size() != g_told) {
      g_told = g_better.size() + g_hidden.size();
      REXLOG_INFO("[duplicates] {} songs read in {} ms: {} have a better version, {} left out so far", songs.size(),
                  ms.count(), g_better.size(), g_hidden.size());
    }
  }
  g_last = std::chrono::steady_clock::now();
  g_there.insert(key);
  const auto it = g_better.find(key);
  if (it == g_better.end()) return false;
  if (std::none_of(it->second.begin(), it->second.end(), [](uint32_t k) { return g_there.contains(k); })) return false;
  g_hidden.insert(key);
  return true;
}

}  // namespace

// [[midasm_hook]] 0x82296548 (sub_82295D60, issongavailable about to answer yes).
void GHWoRSongDuplicateHook(PPCRegister& r4, PPCRegister& r29, PPCRegister& r30) {
  const uint8_t* base = GuestBase();
  if (base && Hidden(base, L32(base, r29.u32 + 60))) r4.u64 = r30.u32;
}
