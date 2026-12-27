// ghwor - the song list sorted by source: the player's own songs (the Clone Hero and Rock Band sources) under a red row
// per list (local_docs/150, docs/technical/song-list-lists.md).
//
// A list is a playlist that holds songs itself: the library's list= line of a song (Clone Hero's playlist, the first
// folder below the chosen one or song.ini's, then those inside it down to the song's), named by its last one ("Tier 01 -
// Djent Hero Returns!"). A playlist that holds songs and playlists of their own has its songs in "<playlist> / Sin
// lista". Two lists of one name get " (1)", " (2)". Their order is the launcher's: by name, numbers by their value, a
// playlist's own songs after the ones inside it, the songs in no playlist last. A list's songs go in the charter's order
// (track=), those without a number after them by title; by title alone when none has one.
//
// How the game makes the source sort (local_docs/150, "The C side"):
// - the sort: std::sort with sub_820F9900 (r3 = {key, alt key, descending}, r4 / r5 = two songs' ui structs, r6 = 1
//   for the key, 0 for the alt key; 1 when r4's song goes first). Sorted by source, two of our songs of one source in
//   different lists go in their lists' order (GHWoRSongListSortHook); the rest as the game sorts them (the same list:
//   by title, the alt key).
// - the headers: sub_82115DE0 walks the sorted, filtered songs and makes a header struct (header = 1, header_text = the
//   song's source text) at each song whose text differs from the last one's, into the list's header vector
//   (component + 180) and $g_songlist_headers.source (the jump menu's). Our song's text is read as its list's marker,
//   "<source>\x01<index>" (a short guest string of ours, one a list, sorted right after the source's own text, as the
//   jump's seek needs), so there is a header a list; the first song of our source is walked twice, first with its
//   source's own text (the source's row), then with the marker. A list's header also gets header_text_override = its
//   name (the row and the jump menu show it) and imported_list = its title, "<source> / <name>" (the sticky bar's):
//   both added by the game's own call that adds an override (0x82115F5C, AddString of r5 under the key in r27), the
//   walk sent back to it once a text. (A call of the game's AddInteger from the hook broke the script pools' memory with
//   hundreds of lists: a crash or the main heap's walk never ending at the next venue's load; local_docs/150.)
// - the rows: sub_82115460 walks the page's songs and the header vector together and puts a copy of a header before
//   the first song of it on the page (never at the page's first row: the sticky bar shows that one). Our song's text
//   is read as its marker; the source's header, which the walk would pass over to reach the marker, counts as equal
//   when the song is the first of the source on the page (a row besides the first), so the source's row is put there
//   and the list's row after it.
// - the jump: a header's header_text is the seek text (songlist_options_jump_to_header); sub_820F9D30 gives the first
//   song whose sort text compares >= it. A list's marker: our songs of that source compare >= from that list on.
// - the sticky bar: our songlist_update_sticky_header shows a list's title (imported_list).
//
// ghwor.song_lists = false: the sources as the game makes them (one row a source).

#include "song_lists.h"

#include "guest_qb.h"
#include "settings.h"

#include <rex/kernel/heap.h>
#include <rex/kernel/thread_state.h>
#include <rex/logging/log_category.h>
#include <rex/ppc/call.h>
#include <rex/ppc/context.h>
#include <rex/ppc/hook.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdio>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

REX_IMPORT(__imp__sub_82396E08, CleanUpArray, uint32_t(uint32_t));  // an array: its elements and their block given back
REX_IMPORT(__imp__sub_820E6650, DeleteArray, uint32_t(uint32_t));   // the array itself (12 bytes)

namespace {

using namespace guest_qb;

constexpr uint32_t kSongSourceTxt = 0x08943FEB;  // song_source_txt: the source sort's key
constexpr uint32_t kSongChecksum = 0x8A4C762D;   // song_checksum: a song's ui struct's first component
const uint32_t kImportedList = QbKey("imported_list");
constexpr uint32_t kHeaderTextOverride = 0xB8EFD399;  // header_text_override (r27 in sub_82115DE0)


struct List {
  int source = 0;
  uint32_t marker = 0;  // "<source>\x01<index>", UTF-16 big-endian in guest memory
  uint32_t name = 0;    // "<name>"
  uint32_t title = 0;   // "<source> / <name>"
  std::vector<uint32_t> levels;  // its playlist and those inside it (ghwor_l1 ...; kLevels at most)
  std::u16string marker_text;
};

// The jump menu's tree (more than 50 lists in a source): each list's header carries its playlists, ghwor_l1 to
// ghwor_l4; the list of a playlist's own songs has "Sin lista" as its last; those deeper than 4 are joined into the 4th
// ("a / b").
constexpr size_t kLevels = 4;
const uint32_t kLevelKeys[kLevels] = {QbKey("ghwor_l1"), QbKey("ghwor_l2"), QbKey("ghwor_l3"), QbKey("ghwor_l4")};

// A name as the game's fonts can draw it: they have no square or curly brackets ("[AH2]" drew as "¦AH2¦").
std::string Shown(std::string s) {
  for (char& c : s) {
    if (c == '[' || c == '{') c = '(';
    else if (c == ']' || c == '}') c = ')';
  }
  return s;
}

struct State {
  std::vector<List> lists;                        // in their order, a source's together
  std::unordered_map<uint32_t, int> song_list;    // a song's checksum -> its list
  std::unordered_map<uint32_t, int> song_rank;    // and its place in it, of a list in the charter's order
  std::unordered_map<uint32_t, int> marker_list;  // a marker's address -> its list
  std::unordered_map<std::u16string, int> by_text;
  std::vector<std::u16string> sources;            // the sources' texts
};
std::atomic<const State*> g_state{nullptr};

const State* Ready() {
  const State* s = g_state.load(std::memory_order_acquire);
  return s && ghwor::GetSettings().song_lists.Get() ? s : nullptr;
}

std::u16string Utf16(const std::string& utf8) {
  std::u16string out;
  for (size_t i = 0; i < utf8.size();) {
    const unsigned char c = utf8[i];
    uint32_t cp = c;
    int more = 0;
    if (c >= 0xF0) cp = c & 0x07, more = 3;
    else if (c >= 0xE0) cp = c & 0x0F, more = 2;
    else if (c >= 0xC0) cp = c & 0x1F, more = 1;
    ++i;
    for (; more && i < utf8.size(); --more, ++i) cp = (cp << 6) | (utf8[i] & 0x3F);
    if (cp >= 0x10000) {
      cp -= 0x10000;
      out.push_back(char16_t(0xD800 + (cp >> 10)));
      out.push_back(char16_t(0xDC00 + (cp & 0x3FF)));
    } else {
      out.push_back(char16_t(cp));
    }
  }
  return out;
}

// A guest wide string (UTF-16 big-endian, 0-terminated), at most `max` characters.
std::u16string ReadWide(const uint8_t* base, uint32_t a, size_t max = 512) {
  std::u16string s;
  if (!a) return s;
  for (size_t i = 0; i < max; ++i) {
    const char16_t c = char16_t((base[a + 2 * i] << 8) | base[a + 2 * i + 1]);
    if (!c) break;
    s.push_back(c);
  }
  return s;
}

// A song's checksum by its ui struct (its first component is song_checksum), 0 when it has none.
uint32_t ChecksumOf(const uint8_t* base, uint32_t ui) {
  if (!ui) return 0;
  uint32_t c = L32(base, ui + 4);
  if (!c || L32(base, c + 4) != kSongChecksum) c = Component(base, ui, kSongChecksum);
  return c ? L32(base, c + 8) : 0;
}

// A song's list, -1 for a song of the game's.
int ListOf(const uint8_t* base, const State& s, uint32_t ui) {
  const auto it = s.song_list.find(ChecksumOf(base, ui));
  return it == s.song_list.end() ? -1 : it->second;
}

// Folder names compared as the launcher's lists are ordered (case and accents aside, by letters).
std::string Fold(const std::string& s) {
  std::string out;
  for (unsigned char c : s) out.push_back(char(std::tolower(c)));
  return out;
}

// Folded names in order, a run of digits by its value ("pack #9" before "pack #10"), as the launcher's: < 0, 0, > 0.
int Compare(const std::string& a, const std::string& b) {
  auto digit = [](char c) { return c >= '0' && c <= '9'; };
  size_t i = 0, j = 0;
  while (i < a.size() && j < b.size()) {
    if (digit(a[i]) && digit(b[j])) {
      while (i < a.size() && a[i] == '0') ++i;
      while (j < b.size() && b[j] == '0') ++j;
      size_t m = i, n = j;
      while (m < a.size() && digit(a[m])) ++m;
      while (n < b.size() && digit(b[n])) ++n;
      if (m - i != n - j) return m - i < n - j ? -1 : 1;
      if (const int c = a.compare(i, m - i, b, j, n - j)) return c;
      i = m, j = n;
      continue;
    }
    if (a[i] != b[j]) return static_cast<unsigned char>(a[i]) < static_cast<unsigned char>(b[j]) ? -1 : 1;
    ++i, ++j;
  }
  return int(i == a.size() ? 0 : 1) - int(j == b.size() ? 0 : 1);
}

// The songs in no playlist, as the launcher names them.
std::string NoPlaylist() {
  switch (ghwor::SettingValue<uint32_t>("kernel.user_language", 1)) {
    case 3: return "Ohne Playlist";
    case 4: return "Sans playlist";
    case 5: return "Sin playlist";
    case 6: return "Senza playlist";
    default: return "No playlist";
  }
}

// A playlist's own songs, beside the playlists inside it.
std::string Unsorted() {
  switch (ghwor::SettingValue<uint32_t>("kernel.user_language", 1)) {
    case 3: return "Ohne Liste";
    case 4: return "Sans liste";
    case 5: return "Sin lista";
    case 6: return "Senza lista";
    default: return "Unsorted";
  }
}

// sub_82115DE0's walk (the header list), on the thread that runs it.
struct HeaderWalk {
  bool active = false;  // sorted by source
  int source = -1;      // the source of the last song walked, when it was ours
  bool repeat = false;  // the song walked again (its source's row made, now its list's)
  int pending = -1;     // the list whose header the walk is making
  int added = 0;        // its texts added: 1 the name, 2 the title
};
thread_local HeaderWalk t_walk;

}  // namespace

namespace song_lists {

void Build(uint8_t* base, rex::kernel::ISystemHeap* memory, const std::vector<std::string>& sources,
           const std::vector<Song>& songs) {
  if (!base || !memory || g_state.load()) return;
  auto state = std::make_unique<State>();
  for (const std::string& s : sources) state->sources.push_back(Utf16(s));
  const std::string unsorted = Unsorted(), no_playlist = NoPlaylist();
  const std::string separator = " / ";  // the game's fonts have no "›"

  // Each source's lists: their paths, ordered as the launcher orders them.
  std::vector<std::map<std::vector<std::string>, int>> paths(sources.size());
  for (const Song& song : songs) {
    if (song.source >= 0 && size_t(song.source) < sources.size()) paths[size_t(song.source)][song.path] = -1;
  }
  auto before = [](const std::vector<std::string>& a, const std::vector<std::string>& b) {
    for (size_t i = 0; i < a.size() && i < b.size(); ++i) {
      if (const int c = Compare(Fold(a[i]), Fold(b[i]))) return c < 0;
      if (a[i] != b[i]) return a[i] < b[i];
    }
    return a.size() > b.size();  // a folder's own songs after its folders' lists
  };
  uint32_t bytes = 0;
  struct Named {
    int source;
    std::vector<std::string> path;
    std::string name;
    std::vector<std::string> levels;
  };
  std::vector<Named> named;
  for (size_t src = 0; src < sources.size(); ++src) {
    std::vector<std::vector<std::string>> order;
    for (const auto& [path, unused] : paths[src]) order.push_back(path);
    std::stable_sort(order.begin(), order.end(), before);
    std::map<std::string, int> count, seen;
    std::vector<std::string> names;
    for (const auto& path : order) {
      // A folder with lists below it: its own songs' list.
      const bool loose = !path.empty() && std::any_of(order.begin(), order.end(), [&](const std::vector<std::string>& other) {
        return other.size() > path.size() && std::equal(path.begin(), path.end(), other.begin());
      });
      std::string name = Shown(path.empty() ? no_playlist : path.back());
      if (loose) name += separator + unsorted;
      names.push_back(name);
      ++count[name];
    }
    for (size_t i = 0; i < order.size(); ++i) {
      std::string name = names[i];
      if (count[name] > 1) name += " (" + std::to_string(++seen[name]) + ")";
      paths[src][order[i]] = int(named.size());
      std::vector<std::string> levels;
      for (const std::string& f : order[i]) levels.push_back(Shown(f));
      const bool loose = std::any_of(order.begin(), order.end(), [&](const std::vector<std::string>& other) {
        return other.size() > order[i].size() && std::equal(order[i].begin(), order[i].end(), other.begin());
      });
      if (levels.empty()) levels.push_back(no_playlist);
      else if (loose) levels.push_back(unsorted);
      while (levels.size() > kLevels) {
        levels[kLevels - 1] += separator + levels[kLevels];
        levels.erase(levels.begin() + kLevels);
      }
      for (const std::string& l : levels) bytes += uint32_t(2 * l.size() + 8);
      named.push_back({int(src), order[i], name, std::move(levels)});
      bytes += uint32_t(2 * (name.size() + sources[src].size() + 8) * 2);
    }
  }
  const uint32_t size = bytes + 48 * uint32_t(named.size()) + 1024;
  const uint32_t block = memory->SystemHeapAlloc(size);
  if (!block) {
    REXLOG_WARN("[song lists] no guest memory for the lists' texts: the sources as the game makes them");
    return;
  }
  Arena arena(base, block, size);
  std::map<std::string, uint32_t> level_texts;  // a folder's name once
  for (size_t i = 0; i < named.size(); ++i) {
    List list;
    list.source = named[i].source;
    char code[8];
    std::snprintf(code, sizeof code, "\x01%04X", unsigned(i));
    const std::string marker = sources[size_t(list.source)] + code;
    list.marker = GuestWideString(base, arena, marker);
    list.marker_text = Utf16(marker);
    list.name = GuestWideString(base, arena, named[i].name);
    list.title = GuestWideString(base, arena, sources[size_t(list.source)] + separator + named[i].name);
    for (const std::string& level : named[i].levels) {
      auto [it, fresh] = level_texts.emplace(level, 0u);
      if (fresh) it->second = GuestWideString(base, arena, level);
      list.levels.push_back(it->second);
    }
    if (!list.marker || !list.name || !list.title ||
        std::find(list.levels.begin(), list.levels.end(), 0u) != list.levels.end()) {
      REXLOG_WARN("[song lists] the lists' texts not made: the sources as the game makes them");
      return;
    }
    state->marker_list[list.marker] = int(i);
    state->by_text[list.marker_text] = int(i);
    state->lists.push_back(std::move(list));
  }
  for (const Song& song : songs) {
    if (song.source < 0 || size_t(song.source) >= sources.size()) continue;
    state->song_list[song.checksum] = paths[size_t(song.source)][song.path];
  }
  // The charter's order, of the lists where a song has a number.
  std::vector<std::vector<const Song*>> songs_of(state->lists.size());
  for (const Song& song : songs) {
    const auto it = state->song_list.find(song.checksum);
    if (it != state->song_list.end()) songs_of[size_t(it->second)].push_back(&song);
  }
  int ordered = 0;
  for (std::vector<const Song*>& list : songs_of) {
    if (std::none_of(list.begin(), list.end(), [](const Song* s) { return s->track > 0; })) continue;
    ++ordered;
    std::stable_sort(list.begin(), list.end(), [](const Song* a, const Song* b) {
      const uint32_t x = a->track > 0 ? uint32_t(a->track) : UINT32_MAX, y = b->track > 0 ? uint32_t(b->track) : UINT32_MAX;
      return x != y ? x < y : Compare(Fold(a->title), Fold(b->title)) < 0;
    });
    for (size_t i = 0; i < list.size(); ++i) state->song_rank[list[i]->checksum] = int(i);
  }

  REXLOG_INFO("[song lists] {} lists of {} songs in {} sources, {} in their charter's order", state->lists.size(),
              songs.size(), sources.size(), ordered);
  g_state.store(state.release(), std::memory_order_release);
}

}  // namespace song_lists

// [[midasm_hook]] at 0x820F9900 (the entry of sub_820F9900, the sort's compare), return_on_true: r3 = {key, alt key,
// descending byte at +8}, r4 / r5 = the two songs' ui structs, r6 = 1 for the key. Two of our songs of one source: r3 = 1
// when r4's list goes first, or in one list when its place in the charter's order does.
bool GHWoRSongListSortHook(PPCRegister& r3, PPCRegister& r4, PPCRegister& r5, PPCRegister& r6) {
  const State* s = Ready();
  if (!s || !(r6.u32 & 0xFF)) return false;
  const uint8_t* base = GuestBase();
  if (!base || L32(base, r3.u32) != kSongSourceTxt) return false;
  const int a = ListOf(base, *s, r4.u32), b = ListOf(base, *s, r5.u32);
  if (a < 0 || b < 0 || s->lists[size_t(a)].source != s->lists[size_t(b)].source) return false;
  bool first = a < b;
  if (a == b) {
    const auto x = s->song_rank.find(ChecksumOf(base, r4.u32)), y = s->song_rank.find(ChecksumOf(base, r5.u32));
    if (x == s->song_rank.end() || y == s->song_rank.end() || x->second == y->second) return false;
    first = x->second < y->second;
  }
  if (base[r3.u32 + 8]) first = !first;
  r3.u64 = first ? 1 : 0;
  return true;
}

// [[midasm_hook]] at 0x82115E58 (sub_82115DE0, the header list: before its walk): [r1+84] the sort's key.
void GHWoRSongListHeadersStartHook(PPCRegister& r1) {
  t_walk = {};
  const uint8_t* base = GuestBase();
  t_walk.active = Ready() && base && L32(base, r1.u32 + 84) == kSongSourceTxt;
}

// [[midasm_hook]] at 0x82115E74 (the walk's loop head, every pass): r25 = the song's offset (8 a song), r26 = its
// index. The song walked again once its source's row is made.
void GHWoRSongListHeadersLoopHook(PPCRegister& r25, PPCRegister& r26) {
  if (!t_walk.repeat) return;
  t_walk.repeat = false;
  r26.u64 = r26.u32 - 1;
  r25.u64 = r25.u32 - 8;
}

// [[midasm_hook]] at 0x82115EA8 (after the song's text is read into [r1+80]): r25 = the song's offset in the walked
// list ([r1+124] its entries, 8 bytes each: the ui struct first).
void GHWoRSongListHeadersSongHook(PPCRegister& r1, PPCRegister& r25) {
  t_walk.pending = -1;
  t_walk.added = 0;
  if (!t_walk.active) return;
  const State* s = Ready();
  uint8_t* base = GuestBase();
  if (!s || !base) return;
  const int list = ListOf(base, *s, L32(base, L32(base, r1.u32 + 124) + r25.u32));
  if (list < 0) {
    t_walk.source = -1;
    return;
  }
  const int source = s->lists[size_t(list)].source;
  if (t_walk.source != source) {  // the source's own row first, then this song again
    t_walk.source = source;
    t_walk.repeat = true;
    return;
  }
  S32(base, r1.u32 + 80, s->lists[size_t(list)].marker);
  t_walk.pending = list;
}

// [[midasm_hook]] at 0x82115F68 (before the new header is pushed; every path), jump_address_on_true = 0x82115F5C (the
// game's own call that adds the override: AddString(r28, key r27, text r5), then back here): r28 = the header struct.
// A list's header gets header_text_override = its name, imported_list = its title, then ghwor_l1 ... its folders (r27
// changed for those calls, then given back its key).
bool GHWoRSongListHeadersMadeHook(PPCRegister& r5, PPCRegister& r27, PPCRegister& r28) {
  const int list = t_walk.pending;
  const State* s = Ready();
  const size_t texts = s && list >= 0 ? 2 + s->lists[size_t(list)].levels.size() : 0;
  if (list < 0 || !r28.u32 || !s || size_t(t_walk.added) >= texts) {
    if (t_walk.added) r27.u64 = kHeaderTextOverride;
    t_walk.pending = -1;
    t_walk.added = 0;
    return false;
  }
  const List& l = s->lists[size_t(list)];
  const int step = t_walk.added++;
  if (step == 0) r27.u64 = kHeaderTextOverride, r5.u64 = l.name;
  else if (step == 1) r27.u64 = kImportedList, r5.u64 = l.title;
  else r27.u64 = kLevelKeys[step - 2], r5.u64 = l.levels[size_t(step - 2)];
  return true;
}

// [[midasm_hook]] at 0x82115584 (sub_82115460, the page's rows: after a song's text is read into [r1+84]): r21 = the
// song's offset in the page (component + 160 -> +32), r24 = the component; [r1+300] the sort's key.
void GHWoRSongListRowSongHook(PPCRegister& r1, PPCRegister& r21, PPCRegister& r24) {
  const State* s = Ready();
  uint8_t* base = GuestBase();
  if (!s || !base || L32(base, r1.u32 + 300) != kSongSourceTxt) return;
  const uint32_t page = L32(base, L32(base, r24.u32 + 160) + 32);
  const int list = page ? ListOf(base, *s, L32(base, page + r21.u32)) : -1;
  if (list >= 0) S32(base, r1.u32 + 84, s->lists[size_t(list)].marker);
}

// [[midasm_hook]] at 0x8211560C (the walk on to the song's header: r3 = the next header's text compared with the
// song's, 0 when equal): r18 = 1 when rows are put in, r19 = the row. Our source's own header counts as the song's
// when the song is the first of the source on the page and not its first row: its row is put in, then the list's.
void GHWoRSongListRowHeaderHook(PPCRegister& r1, PPCRegister& r3, PPCRegister& r18, PPCRegister& r19) {
  if (r3.u32 == 0 || !(r18.u32 & 0xFF) || r19.u32 == 0) return;
  const State* s = Ready();
  const uint8_t* base = GuestBase();
  if (!s || !base || L32(base, r1.u32 + 300) != kSongSourceTxt) return;
  const auto it = s->marker_list.find(L32(base, r1.u32 + 84));
  if (it == s->marker_list.end()) return;
  const std::u16string& source = s->sources[size_t(s->lists[size_t(it->second)].source)];
  if (ReadWide(base, L32(base, r1.u32 + 80), source.size() + 1) == source) r3.u64 = 0;
}

// [[midasm_hook]] at 0x820F9E04 (sub_820F9D30, the jump: after a song's sort text is compared with the seek text, r3
// >= 0 stops there): r29 = the seek text's node (+2 its type, 4 a wide string; +8 the text), r31 = the song's entry
// (+4 its checksum). A list's marker: our songs of its source stop from that list on.
void GHWoRSongListSeekHook(PPCRegister& r3, PPCRegister& r29, PPCRegister& r31) {
  const State* s = Ready();
  const uint8_t* base = GuestBase();
  if (!s || !base || !r29.u32 || base[r29.u32 + 2] != kTypeWideString) return;
  const auto target = s->by_text.find(ReadWide(base, L32(base, r29.u32 + 8)));
  if (target == s->by_text.end()) return;
  const auto song = s->song_list.find(L32(base, r31.u32 + 4));
  if (song == s->song_list.end()) return;
  const List& want = s->lists[size_t(target->second)];
  if (s->lists[size_t(song->second)].source != want.source) return;
  r3.u64 = song->second >= target->second ? 0 : uint64_t(int64_t(-1));
}

// The page's rows (component + 160 -> +28: a vector of 4-byte entries, +4 begin, +8 end, +12 the end of its room) are
// given room for 32 entries when the page is cleared (sub_821145C0), and sub_82115460 puts a header row in by moving
// the rows after it one place on, without a look at the room: the game's 16-song page with a header or two fits. With
// lists of a few songs a page has a row for each list in it, so a page could pass 32 rows and the rows were written
// past the room, over the script pools' memory (a crash, "call to invalid function", or the main heap's walk never
// ending at the next load; local_docs/150). The room is made kPageRoom entries.
namespace {
constexpr uint32_t kPageRoom = 128;
}

// [[midasm_hook]] at 0x821146A4 (cmplwi cr6,r11,32: the room is made again when r11, its entries, is under 32).
void GHWoRSongListPageRoomCheckHook(PPCRegister& r11) {
  if (!ghwor::GetSettings().song_lists.Get()) return;
  r11.u64 = r11.u32 < kPageRoom ? 0 : 32;
}

// [[midasm_hook]] at 0x821146C0 (bl 0x82392380: r4 = the room's bytes, 128).
void GHWoRSongListPageRoomSizeHook(PPCRegister& r4) {
  if (!ghwor::GetSettings().song_lists.Get()) return;
  r4.u64 = kPageRoom * 4;
}

// [[midasm_hook]] at 0x82114720 (stw r10,12(r31): r10 = the room's end, r29 + 128).
void GHWoRSongListPageRoomEndHook(PPCRegister& r10, PPCRegister& r29) {
  if (!ghwor::GetSettings().song_lists.Get()) return;
  r10.u64 = r29.u32 + kPageRoom * 4;
}

// The header vector (component + 180: +4 begin, +8 end, +12 the end of its room) gets room for the list's page size
// (component + 160 -> +8, setlistpagesize: ~16) when sub_82115DE0 clears it (sub_82114738), and sub_82115DE0 pushes a
// header past its room without making more (the game's sources or genres fit in a page). Our lists' headers would be
// written far past it: the room is made larger by the lists and a margin.
// [[midasm_hook]] at 0x82114820 (cmplw cr6,r11,r10: r11 = the room, r10 = the entries wanted).
void GHWoRSongListHeaderRoomHook(PPCRegister& r10) {
  const State* s = Ready();
  if (!s) return;
  r10.u64 = r10.u32 + uint32_t(s->lists.size()) + 64;
}

// The headers lost at every opening of the list, a leak of the game's own (local_docs/222). For the sorts by source and by
// genre sub_82115DE0 puts a copy of every header in a new array and gives it to songlist_set_header_array as a parameter:
// AddArray (sub_82398AC0) copies it once more, the parameters' copy is given back after the call, and the first array
// never is. A disc's list has some 20 headers; a player's library has one for each of its lists, with three or more texts,
// so each opening (3 or 4 for a song played) kept thousands of the engine's small blocks until its pools were empty and
// each new block came from the main heap, slower every time until the game was started again. The array is given back
// here as the game does with a parameter's (sub_82397128, type 12). The other sorts keep theirs in the component.
// [[midasm_hook]] at 0x821161AC (sub_82115DE0, after bl sub_82398AC0): r28 = the array.
void GHWoRSongListHeadersFreeHook(PPCRegister& r1, PPCRegister& r28) {
  rex::kernel::ThreadState* thread = rex::kernel::ThreadState::Get();
  PPCContext* ctx = thread ? thread->GetContext() : nullptr;
  uint8_t* base = GuestBase();
  // The live context's r1 is under the red zone (src/imported_characters.cpp, LiveContext); the calls' frames below it.
  if (!base || !r28.u32 || !ctx || ctx->r1.u32 + rex::ppc::kRedZone != r1.u32 || r1.u32 <= 0x80) return;
  const PPCContext saved = *ctx;
  ctx->r1.u64 = saved.r1.u32 - 0x80;
  CleanUpArray(*ctx, base, r28.u32);
  ctx->r1.u64 = saved.r1.u32 - 0x80;
  DeleteArray(*ctx, base, r28.u32);
  *ctx = saved;
  ctx->fpscr.RestoreGuestBits(saved.fpscr.csr);
}
