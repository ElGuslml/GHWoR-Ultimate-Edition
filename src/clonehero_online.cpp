// ghwor - the player's own songs (src/clonehero_songs.cpp) in online play (docs/technical/own-songs-online.md, local_docs/139,
// local_docs/163).
//
// A song crosses the network as its 32-bit key only, and each machine loads its own files: both must have the same
// notes, or the other machine's game crashes. The game asks the other machine for a song that is not on the disc
// (songlistmatch, func = is_available_on_other_client) but only by a dlcNNN name: it takes any other as there.
//
// A song of ours is told by its notes: a hash of every section of its converted chart, what the game plays (the print).
// Not its title, artist, list or audio; nor its id alone, which a chart edited in its folder keeps. Each game gives the
// others the list of its songs' keys and prints (the SDK's title data, rex::xam::IXAMOnline), and:
//   - issongavailable (compiled, sub_82295D60; every song list, the random songs and the saved setlists ask it) says
//     yes to a song of ours only when everyone in the party's sessions has its print;
//   - a song chosen on another machine (a script call it sent, SendStructure's message 118, sub_8212B9F0) is given by
//     its key here, which can be another (the same chart from a file with other texts), and a call with a song that is
//     not here or not everyone's is left out: the safety net, as the lists offer none. When it is the host's final
//     list, this game leaves the match as if it had ended (the lobby, with the game's notice).
// The host sends a guest's choice on as its own, so a key is always one of the sender's.
//
// ghwor.own_songs_online = false, or a friend's game without this: none of them with someone else in the game. Alone,
// with online play on too, they stay.

#include "clonehero_online.h"

#include "clonehero_songs.h"
#include "guest_qb.h"
#include "settings.h"

#include <rex/kernel/title_runtime.h>
#include <rex/logging/log_category.h>
#include <rex/module.h>
#include <rex/ppc/context.h>
#include <rex/xam/online.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <sstream>
#include <stop_token>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace clonehero_online {
namespace {

using namespace guest_qb;
using Clock = std::chrono::steady_clock;

// --- The print --------------------------------------------------------------------------------------------------------

constexpr uint32_t kPakLast = 0x2CB3EF3B;   // QBKey(".last"): the pak's last entry
constexpr uint32_t kNoteMagic = 0x40A000D2;  // a .note's first word

uint32_t Be32(const std::vector<uint8_t>& d, size_t at) {
  return uint32_t(d[at]) << 24 | uint32_t(d[at + 1]) << 16 | uint32_t(d[at + 2]) << 8 | d[at + 3];
}

uint64_t Fnv(uint64_t h, const uint8_t* data, size_t size) {
  for (size_t i = 0; i < size; ++i) h = (h ^ data[i]) * 0x100000001B3ull;
  return h;
}

// The print of a song's pak: its .note's sections by their names, each with its size. The beats only up to the last
// note, as they go on to the audio's end. 0 when the pak has no .note as we know it.
uint64_t Print(const std::vector<uint8_t>& pak) {
  size_t note = 0;
  for (size_t entry = 0; entry + 32 <= pak.size(); entry += 32) {
    if (Be32(pak, entry) == kPakLast) break;
    const uint64_t at = uint64_t(entry) + Be32(pak, entry + 4);
    if (at + 28 <= pak.size() && Be32(pak, size_t(at)) == kNoteMagic) {
      note = size_t(at);
      break;
    }
  }
  if (!note) return 0;
  struct Section {
    size_t at, size;
    uint32_t element;
  };
  std::map<uint32_t, Section> sections;
  const uint32_t count = Be32(pak, note + 8);
  size_t p = note + 28;
  for (uint32_t i = 0; i < count; ++i) {
    if (p + 16 > pak.size()) return 0;
    const uint32_t name = Be32(pak, p), elements = Be32(pak, p + 4), element = Be32(pak, p + 12);
    p += 16;
    const uint64_t size = uint64_t(elements) * element;
    if (size > pak.size() - p) return 0;
    sections[name] = {p, size_t(size), element};
    p += size_t(size);
  }
  static const uint32_t kBeats = QbKey("fretbar"), kMarkers = QbKey("guitarmarkers");
  uint32_t last = 0;
  for (const auto& [name, s] : sections) {
    if (s.element == 8 && s.size && name != kMarkers) last = std::max(last, Be32(pak, s.at + s.size - 8));
  }
  uint64_t h = 0xCBF29CE484222325ull;
  for (const auto& [name, s] : sections) {
    size_t size = s.size;
    if (name == kBeats && s.element == 4) {
      size = 0;
      while (size + 4 <= s.size && Be32(pak, s.at + size) <= last) size += 4;
    }
    const uint32_t head[2] = {name, uint32_t(size)};
    h = Fnv(h, reinterpret_cast<const uint8_t*>(head), sizeof head);
    h = Fnv(h, pak.data() + s.at, size);
  }
  return h ? h : 1;
}

// --- Our list ---------------------------------------------------------------------------------------------------------

// The list the others get: kListMagic, the count, then each song's key (4) and print (8); little endian. Its first
// words change with the print's rules, so that games that do not agree on them match nothing.
constexpr uint32_t kListMagic = 0x31534F57;  // "WOS1"

struct Song {
  uint32_t key;
  uint64_t print;
};

std::mutex g_mutex;
std::unordered_map<uint32_t, uint64_t> g_prints;  // our songs': by their keys
std::unordered_map<uint64_t, uint32_t> g_keys;    // the key here of a print
std::jthread g_thread;

void Put(std::vector<uint8_t>& out, uint64_t v, int bytes) {
  for (int i = 0; i < bytes; ++i) out.push_back(uint8_t(v >> (8 * i)));
}

uint64_t Get(const uint8_t* p, int bytes) {
  uint64_t v = 0;
  for (int i = 0; i < bytes; ++i) v |= uint64_t(p[i]) << (8 * i);
  return v;
}

std::vector<uint8_t> MakeList(const std::vector<Song>& songs) {
  std::vector<uint8_t> out;
  out.reserve(8 + 12 * songs.size());
  Put(out, kListMagic, 4);
  Put(out, songs.size(), 4);
  for (const Song& song : songs) {
    Put(out, song.key, 4);
    Put(out, song.print, 8);
  }
  return out;
}

std::vector<Song> ReadList(const std::vector<uint8_t>& data) {
  std::vector<Song> songs;
  if (data.size() < 8 || Get(data.data(), 4) != kListMagic) return songs;
  const uint64_t count = Get(data.data() + 4, 4);
  if (data.size() != 8 + 12 * count) return songs;
  songs.reserve(size_t(count));
  for (const uint8_t* p = data.data() + 8; p < data.data() + data.size(); p += 12) {
    songs.push_back({uint32_t(Get(p, 4)), Get(p + 4, 8)});
  }
  return songs;
}

// The prints already made, by the chart's file as it was (its size and time): <user data>\clonehero\note_prints.txt.
constexpr const char* kCacheHead = "note prints 1";

struct Known {
  uint64_t size = 0;
  int64_t time = 0;
  uint64_t print = 0;
};

std::filesystem::path CachePath() {
  return ghwor::SettingValue<std::filesystem::path>("app.user_root", {}) / "clonehero" / "note_prints.txt";
}

std::unordered_map<std::string, Known> ReadCache(const std::filesystem::path& path) {
  std::unordered_map<std::string, Known> known;
  std::ifstream in(path);
  std::string line;
  if (!std::getline(in, line) || line != kCacheHead) return known;
  while (std::getline(in, line)) {
    std::istringstream words(line);
    std::string id;
    Known k;
    if (words >> id >> k.size >> k.time >> std::hex >> k.print) known[id] = k;
  }
  return known;
}

void WriteCache(const std::filesystem::path& path, const std::map<std::string, Known>& known) {
  std::filesystem::path temp = path;
  temp += ".new";
  {
    std::ofstream out(temp, std::ios::trunc);
    out << kCacheHead << '\n';
    for (const auto& [id, k] : known) {
      out << id << ' ' << std::dec << k.size << ' ' << k.time << ' ' << std::hex << k.print << '\n';
    }
    if (!out.flush()) return;
  }
  std::error_code ec;
  std::filesystem::rename(temp, path, ec);
  if (ec) REXLOG_WARN("[own songs online] {} not written: {}", path.filename().string(), ec.message());
}

void Run(std::stop_token stop) {
  const auto begun = Clock::now();
  const std::vector<clonehero_songs::Chart> charts = clonehero_songs::Charts();
  const std::filesystem::path path = CachePath();
  const std::unordered_map<std::string, Known> before = ReadCache(path);
  std::map<std::string, Known> now;
  std::vector<Song> songs;
  std::unordered_map<uint32_t, uint64_t> prints;
  std::unordered_map<uint64_t, uint32_t> keys;
  size_t read = 0, unread = 0;
  for (const clonehero_songs::Chart& chart : charts) {
    if (stop.stop_requested()) return;
    std::error_code ec;
    Known k;
    k.size = std::filesystem::file_size(chart.host, ec);
    if (!ec) k.time = std::filesystem::last_write_time(chart.host, ec).time_since_epoch().count();
    if (ec) {
      ++unread;
      continue;
    }
    const auto it = before.find(chart.id);
    if (it != before.end() && it->second.size == k.size && it->second.time == k.time) {
      k.print = it->second.print;
    } else {
      k.print = Print(clonehero_songs::ReadChart(chart));
      ++read;
    }
    if (!k.print) {
      ++unread;
      continue;
    }
    now[chart.id] = k;
    songs.push_back({chart.key, k.print});
    prints.emplace(chart.key, k.print);
    keys.emplace(k.print, chart.key);
  }
  if (read || now.size() != before.size()) WriteCache(path, now);
  {
    std::lock_guard lock(g_mutex);
    g_prints = std::move(prints);
    g_keys = std::move(keys);
  }
  if (rex::xam::IXAMOnline* online = REX_INTERFACE(rex::xam::IXAMOnline)) online->SetTitleData(MakeList(songs));
  REXLOG_INFO("[own songs online] {} songs ({} charts read now, {} could not be) in {:.1f} s: their notes' list is there "
              "for the others' games", songs.size(), read, unread,
              std::chrono::duration<double>(Clock::now() - begun).count());
}

// --- What everyone has ------------------------------------------------------------------------------------------------

// The other players' lists against ours, as they were at the last look.
struct Others {
  size_t peers = 0, waiting = 0;                // in a session with us; those whose list has not come
  std::unordered_set<uint32_t> shared;          // our keys of the songs everyone has
  std::unordered_map<uint32_t, uint32_t> keys;  // their keys of those songs: ours (0: two songs')
  std::unordered_set<uint32_t> theirs;          // every key in their lists
};

struct Look {
  Clock::time_point at{};
  std::vector<std::pair<uint64_t, std::shared_ptr<const std::vector<uint8_t>>>> from;
  size_t own = 0;
  Others others;
};
std::mutex g_look_mutex;
Look g_look;

// `use` with what everyone has now: their lists looked at again every quarter of a second at most, and read again only
// when one changed.
template <typename Use>
auto WithOthers(Use use) {
  std::lock_guard look_lock(g_look_mutex);
  const auto now = Clock::now();
  if (g_look.at == Clock::time_point{} || now - g_look.at >= std::chrono::milliseconds(250)) {
    g_look.at = now;
    decltype(g_look.from) from;
    if (rex::xam::IXAMOnline* online = REX_INTERFACE(rex::xam::IXAMOnline)) {
      for (rex::xam::IXAMOnline::TitlePeer& peer : online->GetTitlePeers()) {
        if (peer.in_session) from.emplace_back(peer.xuid, std::move(peer.data));
      }
    }
    std::lock_guard lock(g_mutex);
    if (from != g_look.from || g_prints.size() != g_look.own) {
      Others others;
      others.peers = from.size();
      std::vector<std::vector<Song>> lists;
      std::unordered_map<uint64_t, size_t> times;  // in how many of their lists a print is
      for (const auto& [xuid, data] : from) {
        if (!data) ++others.waiting;
        lists.push_back(data ? ReadList(*data) : std::vector<Song>());
        std::unordered_set<uint64_t> once;
        for (const Song& song : lists.back()) {
          others.theirs.insert(song.key);
          if (once.insert(song.print).second) ++times[song.print];
        }
      }
      const auto everyones = [&](uint64_t print) {
        const auto it = times.find(print);
        return it != times.end() && it->second == from.size();
      };
      for (const auto& [key, print] : g_prints) {
        if (everyones(print)) others.shared.insert(key);
      }
      for (const std::vector<Song>& list : lists) {
        for (const Song& song : list) {
          const auto ours = g_keys.find(song.print);
          if (ours == g_keys.end() || !everyones(song.print)) continue;
          const auto [it, added] = others.keys.emplace(song.key, ours->second);
          if (!added && it->second != ours->second) it->second = 0;
        }
      }
      if (others.peers) {
        REXLOG_INFO("[own songs online] {} other games in the session, {} without their list: {} of our {} songs are "
                    "everyone's", others.peers, others.waiting, others.shared.size(), g_prints.size());
      }
      g_look.others = std::move(others);
      g_look.from = std::move(from);
      g_look.own = g_prints.size();
    }
  }
  return use(static_cast<const Others&>(g_look.others));
}

// --- The game's side --------------------------------------------------------------------------------------------------

// The game's players: how many there can be, and their list (sub_821F1990, GetNumPlayersInGame).
constexpr uint32_t kPlayerCount = 0x828BC510;
constexpr uint32_t kPlayers = 0x828BC514;
constexpr uint32_t kPlayerInGame = 156;
constexpr uint32_t kPlayerLocal = 1284;

// Whether a player in the game is another machine's.
bool RemotePlayer(const uint8_t* base) {
  const uint32_t count = L32(base, kPlayerCount), list = L32(base, kPlayers);
  if (!list || count > 16) return false;
  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t player = L32(base, list + 4 * i);
    if (player && L32(base, player + kPlayerInGame) == 1 && L32(base, player + kPlayerLocal) == 0) return true;
  }
  return false;
}

// Whether the game here has a song: its key in `props` (gh_songlist_props), whose sources are $global references
// without a name.
bool HasSong(const uint8_t* base, uint32_t props, uint32_t key, int depth = 0) {
  constexpr uint8_t kTypeGlobalReference = 26;
  for (uint32_t c = props ? L32(base, props + 4) : 0; c; c = L32(base, c + 12)) {
    if (L32(base, c + 4) == key && base[c + 2] == kTypeStruct) return true;
    if (L32(base, c + 4) == 0 && base[c + 2] == kTypeGlobalReference && depth < 4) {
      const uint32_t node = GlobalNode(base, L32(base, c + 8));
      if (node && base[node + 2] == kTypeStruct && HasSong(base, L32(base, node + 12), key, depth + 1)) return true;
    }
  }
  return false;
}

// The key here of a song chosen on another machine; 0 when it cannot be played here.
uint32_t KeyHere(const uint8_t* base, uint32_t key) {
  return WithOthers([&](const Others& others) -> uint32_t {
    const auto it = others.keys.find(key);
    if (it != others.keys.end()) return it->second;
    if (others.theirs.contains(key) || clonehero_songs::IsOwnSong(key)) return 0;
    return HasSong(base, GlobalStruct(base, "gh_songlist_props"), key) ? key : 0;
  });
}

// The songs in the params of a script call from another machine given by their keys here; false when one cannot be
// played here.
bool TranslateSongs(uint8_t* base, uint32_t params) {
  static const uint32_t kSong = QbKey("song"), kSongChecksum = QbKey("song_checksum"),
                        kPlaylist = QbKey("randomized_playlist");
  const auto translate = [base](uint32_t at) {
    const uint32_t theirs = L32(base, at), ours = KeyHere(base, theirs);
    if (!ours) {
      REXLOG_WARN("[own songs online] the song {:08X} chosen on another machine is not one that everyone has", theirs);
      return false;
    }
    if (ours != theirs) {
      REXLOG_INFO("[own songs online] the song {:08X} of another machine is {:08X} here", theirs, ours);
      S32(base, at, ours);
    }
    return true;
  };
  for (uint32_t c = L32(base, params + 4); c; c = L32(base, c + 12)) {
    const uint32_t name = L32(base, c + 4);
    if ((name == kSong || name == kSongChecksum) && base[c + 2] == kTypeName) {
      if (!translate(c + 8)) return false;
    } else if (name == kPlaylist && base[c + 2] == kTypeArray) {
      const uint32_t array = L32(base, c + 8);
      const uint32_t count = array ? L32(base, array + 4) : 0;
      if (!array || base[array + 2] != kTypeName || count > 1024) continue;
      for (uint32_t i = 0; i < count; ++i) {
        // One element is in the header itself.
        if (!translate(count == 1 ? array + 8 : L32(base, array + 8) + 4 * i)) return false;
      }
    }
  }
  return true;
}

bool Enabled() {
  static const bool enabled = ghwor::GetSettings().own_songs_online.Get() &&
                              ghwor::SettingValue<bool>("kernel.online_play", false);
  return enabled;
}

}  // namespace

void Start() {
  if (!Enabled() || g_thread.joinable()) return;
  g_thread = std::jthread(Run);
}

void Stop() {
  if (!g_thread.joinable()) return;
  g_thread.request_stop();
  g_thread.join();
}

}  // namespace clonehero_online

using namespace clonehero_online;

// [[midasm_hook]] 0x82295E40 (sub_82295D60: r11 = the song is one of the game's, then `cmplwi cr6,r11,0`; r24 = its
// key's place).
void GHWoRCloneHeroAvailableHook(PPCRegister& r11, PPCRegister& r24) {
  if (!r11.u32) return;
  const uint8_t* base = GuestBase();
  if (!base) return;
  const uint32_t key = L32(base, r24.u32);
  if (!clonehero_songs::IsOwnSong(key) || !RemotePlayer(base)) return;
  if (Enabled() && WithOthers([key](const Others& others) { return others.shared.contains(key); })) return;
  r11.u64 = 0;
}

// [[midasm_hook]] 0x8212BAC4 (sub_8212B9F0, a script call from another machine: r31 -> the script's key, r1 + 120 its
// params, a struct; its callback's key may be changed); true leaves the call out.
bool GHWoROwnSongMessageHook(PPCRegister& r1, PPCRegister& r31) {
  if (!Enabled()) return false;
  uint8_t* base = GuestBase();
  if (!base) return false;
  static const uint32_t kScripts[] = {QbKey("server_add_song"), QbKey("net_add_song_to_playlist"),
                                      QbKey("server_remove_song"), QbKey("net_remove_song_from_playlist"),
                                      QbKey("net_set_randomized_playlist"), QbKey("net_songlist_continue_msg")};
  if (std::ranges::find(kScripts, L32(base, r31.u32)) == std::end(kScripts)) return false;
  if (TranslateSongs(base, r1.u32 + 120)) return false;
  // The host's final list: the host starts the song all the same, so this game leaves it (our script,
  // src/imported_scripts.cpp). A song only added to it is left out.
  static const uint32_t kPlaylist = QbKey("net_set_randomized_playlist"), kOne = QbKey("net_songlist_continue_msg");
  const uint32_t script = L32(base, r31.u32);
  if (script != kPlaylist && script != kOne) return true;
  REXLOG_WARN("[own songs online] the host's list cannot be played here: leaving the game");
  S32(base, r31.u32, QbKey("own_songs_leave_game"));
  return false;
}
