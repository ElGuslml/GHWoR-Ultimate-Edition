// See own_menus.h.
#include "own_menus.h"

#include <array>
#include <bitset>
#include <filesystem>
#include <unordered_set>
#include <vector>

#include <rex/logging/log_category.h>

#include "phone_page.h"
#include "save_backups.h"
#include "settings.h"
#include "streamer.h"
#include "timing_report.h"

namespace ghwor::own_menus {
namespace {

using namespace guest_qb;

constexpr int kShown = 5;  // backups in the list

// The menus' fixed texts.
constexpr std::pair<const char*, const char*> kTexts[] = {
    {"ghwor_t_settings", "SETTINGS"},
    {"ghwor_t_sound", "SOUND"},
    {"ghwor_t_controls", "CONTROLS"},
    {"ghwor_t_controls_help", "CALIBRATE LAG AND SET THE LEFTY MODES"},
    {"ghwor_t_saves", "SAVES"},
    {"ghwor_t_cheats", "CHEATS"},
    {"ghwor_t_cheats_help", "ENTER A CHEAT"},
    {"ghwor_t_none", ""},
    {"ghwor_t_ok", "OK"},
    {"ghwor_t_cancel", "CANCEL"},
    {"ghwor_t_statistics", "STATISTICS"},
    {"ghwor_t_get_songs", "GET SONGS"},
    {"ghwor_t_backups", "BACKUPS"},
    {"ghwor_t_backups_help", "RESTORE EARLIER SAVES"},
    {"ghwor_t_backups_body", "The game keeps a backup of your saves at each start. Choose one to restore it."},
    {"ghwor_t_backups_none", "There are no backups yet."},
    {"ghwor_t_restore", "RESTORE"},
    {"ghwor_t_restore_stop", "CANCEL THE RESTORE"},
    {"ghwor_t_restore_done",
     "The backup comes back at the next start. Close the game from the PS5's menu and start it again. Your saves of now "
     "are kept as a backup too."},
    {"ghwor_t_restore_stopped", "Your saves stay as they are."},
    {"ghwor_t_restore_failed", "This did not work. Your saves are not changed."},
};
// The Hero Feed's tips of ours, in turn. The feed keeps a text's address: each has its own memory for good.
constexpr const char* kTips[] = {
    "Add songs from your phone. My Stuff, Get Songs shows the address.",
    "The game keeps backups of your saves. Options, Saves, Backups restores one.",
    "My Stuff, Statistics shows your stars and the song you play most.",
    "Options, Settings changes the note highway, the hit window and the graphics.",
    "Search for a song with the blue button in the Quickplay+ song list.",
    "The Timing page on your phone shows if you play early or late.",
    "Add a song to the playlist from your phone while you play.",
    "Rockers from the other Guitar Hero games are in the Rocker Creator.",
};
// Set by the scripts.
constexpr const char* kNumbers[] = {"ghwor_stat_songs", "ghwor_stat_times", "ghwor_stat_stars",
                                    "ghwor_stat_full",  "ghwor_stat_most_times", "ghwor_backup_pick"};
// Answered here: texts with room for so many characters, and numbers.
constexpr std::pair<const char*, uint32_t> kAnswers[] = {
    {"ghwor_stat_text", 400}, {"ghwor_get_songs_text", 300}, {"ghwor_backup_1", 64}, {"ghwor_backup_2", 64},
    {"ghwor_backup_3", 64},   {"ghwor_backup_4", 64},        {"ghwor_backup_5", 64}, {"ghwor_backup_ask_text", 300}};
constexpr const char* kAsked[] = {"ghwor_stat_first",      "ghwor_stat_next",       "ghwor_backup_count",
                                  "ghwor_backup_waiting", "ghwor_backup_put_back", "ghwor_backup_stop",
                                  "ghwor_tip_turn",       "ghwor_tip"};

std::array<uint32_t, std::size(kAnswers)> g_room{};  // each text's memory
std::array<uint32_t, std::size(kTips)> g_tips{};
std::vector<uint32_t> g_songs;
size_t g_song = 0;
std::vector<save_backups::Backup> g_backups;

std::filesystem::path User() { return SettingValue<std::filesystem::path>("app.user_root", {}); }

uint32_t Value(const uint8_t* base, const char* global) {
  const uint32_t node = GlobalNode(base, QbKey(global));
  return node ? L32(base, node + 12) : 0;
}

// Every song of the game's lists once.
void FindSongs(const uint8_t* base) {
  g_songs.clear();
  g_song = 0;
  std::unordered_set<uint32_t> seen;
  for (const uint32_t source : ArrayStructs(base, GlobalArray(base, "gh_songlist"))) {
    const uint32_t props = Component(base, source, QbKey("props"));
    const uint32_t node = props ? GlobalNode(base, L32(base, props + 8)) : 0;
    if (!node || base[node + 2] != kTypeStruct) continue;
    for (uint32_t c = L32(base, L32(base, node + 12) + 4); c; c = L32(base, c + 12)) {
      if (base[c + 2] == kTypeStruct && L32(base, c + 4) && seen.insert(L32(base, c + 4)).second) {
        g_songs.push_back(L32(base, c + 4));
      }
    }
  }
}

std::string BackupText(size_t i) {
  if (i >= g_backups.size()) return {};
  const save_backups::Backup& b = g_backups[i];
  return When(b.name) + (b.current ? " (in use)" : b.before ? " (before a restore)" : "");
}

std::string TextFor(const uint8_t* base, size_t answer) {
  if (answer == 0) {
    Played p{int(Value(base, "ghwor_stat_songs")), int(Value(base, "ghwor_stat_times")),
             int(Value(base, "ghwor_stat_stars")), int(Value(base, "ghwor_stat_full")),
             {},                                   int(Value(base, "ghwor_stat_most_times"))};
    if (p.most_times > 0) p.most = streamer::TitleOf(base, Value(base, "ghwor_stat_most"));
    const timing_report::Totals t = timing_report::Notes();
    REXLOG_INFO("[own menus] statistics: {} songs, {} times, {} stars, {} with six, of {} songs in the lists", p.songs,
                p.times, p.stars, p.full, g_songs.size());
    return StatisticsText(p, t.hit, t.missed, t.songs);
  }
  if (answer == 1) return SongsText(phone_page::Address());
  if (answer < 7) return BackupText(answer - 2);
  const uint32_t pick = Value(base, "ghwor_backup_pick");
  return "The saves of " + BackupText(pick - 1) + " come back at the next start of the game.";
}

int NumberFor(const uint8_t* base, size_t asked) {
  switch (asked) {
    case 2:
      g_backups = save_backups::List(User());
      return int(std::min<size_t>(g_backups.size(), kShown));
    case 3: return save_backups::Asked(User()).empty() ? 0 : 1;
    case 4: {
      const uint32_t pick = Value(base, "ghwor_backup_pick");
      if (pick < 1 || pick > g_backups.size()) return 0;
      const std::string& name = g_backups[pick - 1].name;
      const auto [status, json] = save_backups::Handle(User(), "POST", "/saves/restore/" + name);
      REXLOG_INFO("[own menus] the backup {} is asked for in the game: {}", name, status);
      return status == 200 ? 1 : 0;
    }
    case 6: {
      static bool ours = false;
      ours = !ours;
      return ours ? 1 : 0;
    }
    default: return save_backups::Handle(User(), "POST", "/saves/cancel").first == 200 ? 1 : 0;
  }
}

}  // namespace

uint32_t GlobalsBytes() {
  uint32_t bytes = 64 + 20 * uint32_t(std::size(kTexts) + std::size(kNumbers) + std::size(kAnswers) + std::size(kAsked) + 1);
  for (const auto& [name, text] : kTexts) bytes += uint32_t(std::string_view(text).size() + 3) * 2;
  for (const auto& [name, room] : kAnswers) bytes += (room + 2) * 2;
  for (const char* tip : kTips) bytes += uint32_t(std::string_view(tip).size() + 3) * 2;
  return bytes;
}

void SetGlobals(uint8_t* base, Arena& arena) {
  bool ok = SetGlobal(base, arena, QbKey("ghwor_stat_most"), kTypeName, QbKey("none"));
  for (const auto& [name, text] : kTexts) {
    ok = ok && SetGlobal(base, arena, QbKey(name), kTypeWideString, GuestWideString(base, arena, text));
  }
  for (const char* name : kNumbers) ok = ok && SetGlobal(base, arena, QbKey(name), kTypeInteger, 0);
  for (const char* name : kAsked) ok = ok && SetGlobal(base, arena, QbKey(name), kTypeInteger, 0);
  for (size_t i = 0; i < std::size(kAnswers); ++i) {
    g_room[i] = arena.Alloc((kAnswers[i].second + 1) * 2);
    ok = ok && g_room[i] && SetGlobal(base, arena, QbKey(kAnswers[i].first), kTypeWideString, g_room[i]);
  }
  for (size_t i = 0; i < std::size(kTips); ++i) g_tips[i] = GuestWideString(base, arena, kTips[i]);
  ok = ok && !arena.failed();
  if (!ok) REXLOG_WARN("[own menus] the scripts' globals not made: menus without their texts");
}

bool OnResolve(uint8_t* base, uint32_t component) {
  const uint8_t type = base[component + 2];  // as song_search::OnResolve
  if (type != kTypeName && type != 26) return false;
  static const auto answers = [] {
    std::array<uint32_t, std::size(kAnswers)> keys;
    for (size_t i = 0; i < keys.size(); ++i) keys[i] = QbKey(kAnswers[i].first);
    return keys;
  }();
  static const auto asked = [] {
    std::array<uint32_t, std::size(kAsked)> keys;
    for (size_t i = 0; i < keys.size(); ++i) keys[i] = QbKey(kAsked[i]);
    return keys;
  }();
  // Every "$name" of every script comes here: nearly all leave at this one test.
  static const auto maybe = [] {
    std::bitset<1024> bits;
    for (const uint32_t key : answers) bits.set(key & 1023);
    for (const uint32_t key : asked) bits.set(key & 1023);
    return bits;
  }();
  const uint32_t name = L32(base, component + 8);
  if (!maybe[name & 1023]) return false;
  for (size_t i = 0; i < answers.size(); ++i) {
    if (name != answers[i] || !g_room[i]) continue;
    Arena room(base, g_room[i], (kAnswers[i].second + 1) * 2);
    std::string text = TextFor(base, i);
    if (text.size() > kAnswers[i].second) text.resize(kAnswers[i].second);
    GuestWideString(base, room, text);
    base[component + 2] = kTypeWideString;
    S32(base, component + 8, g_room[i]);
    return true;
  }
  for (size_t i = 0; i < asked.size(); ++i) {
    if (name != asked[i]) continue;
    if (i < 2) {
      if (i == 0) FindSongs(base);
      static const uint32_t none = QbKey("none");
      base[component + 2] = kTypeName;
      S32(base, component + 8, g_song < g_songs.size() ? g_songs[g_song++] : none);
      return true;
    }
    if (i == 7) {
      static size_t next = 0;
      const uint32_t tip = g_tips[next++ % g_tips.size()];
      if (!tip) return false;
      base[component + 2] = kTypeWideString;
      S32(base, component + 8, tip);
      return true;
    }
    base[component + 2] = kTypeInteger;
    S32(base, component + 8, uint32_t(NumberFor(base, i)));
    return true;
  }
  return false;
}

}  // namespace ghwor::own_menus
