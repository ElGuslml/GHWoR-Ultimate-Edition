// ghwor - the song list's search (blue, Quickplay+; local_docs/150, docs/technical/song-search.md).
//
// The scripts (src/imported_scripts.cpp, ghwor_song_search_*) open a panel of five fields (song, artist, album, charter,
// genre), the keyboard, and set $ghwor_song_search_field and $ghwor_song_search_text. Before the list is filtered they
// read $ghwor_song_search_count: the songs of the list that match (here, over the song list's content source: its
// every song's ui struct). None: the list stays as it was and the panel says so. Else they add a condition of ours,
// {key = ghwor_song_search union_list = [1] comparator = equal}, to the list's filterspec.
//
// The game tests a song against a filterspec in sub_823EB128 (r3 = the filter, at the content source + 116; r4 = the
// song's ui struct): each condition's key looked up in the song, its values compared one by one (a union_list of
// thousands is thousands of temporary values a song, three times a page request). Our key is in no ui struct, so the
// game's own test fails it; GHWoRSongSearchTestHook answers it first: a match passes (0x823EB2C0, the condition met).
//
// A song matches when every word typed (spaces apart) is in the field's text, case and accents aside: the ui struct's
// song_title, song_artist, song_album_title, song_genre_string; the charter only for the player's own songs (their
// library's, SetCharters). A field the song lacks, or a localized text (a key, not a text), does not match.

#include "song_search.h"

#include "guest_qb.h"
#include "streamer.h"

#include <rex/logging/log_category.h>
#include <rex/ppc/context.h>

#include <atomic>
#include <cstring>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

using namespace guest_qb;

const uint32_t kSearchKey = QbKey("ghwor_song_search");
const uint32_t kCountKey = QbKey("ghwor_song_search_count");
const uint32_t kTextKey = QbKey("ghwor_song_search_text");
const uint32_t kFieldKey = QbKey("ghwor_song_search_field");
const uint32_t kSongChecksum = QbKey("song_checksum");
const uint32_t kSongSource = QbKey("song_source");
const uint32_t kGhTunes = QbKey("ghtunes");

enum class Field { kTitle, kArtist, kAlbum, kCharter, kGenre };

std::mutex g_mutex;
std::unordered_map<uint32_t, std::u16string> g_charters;  // folded
std::atomic<uint32_t> g_source{0};                       // the last content source a filter was tested for

// Folded: lower case, the Latin-1 letters without their accents.
char16_t Fold(char16_t c) {
  if (c >= 'A' && c <= 'Z') return char16_t(c + 32);
  if (c < 0xC0 || c > 0xFF) return c;
  static constexpr char kBase[] = "aaaaaaaceeeeiiiidnooooo*ouuuuyts" "aaaaaaaceeeeiiiidnooooo/ouuuuyty";
  const char b = kBase[c - 0xC0];
  return b == '*' || b == '/' ? c : char16_t(b);
}

std::u16string Folded(std::u16string s) {
  for (char16_t& c : s) c = Fold(c);
  return s;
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
    out.push_back(cp >= 0x10000 ? u'?' : char16_t(cp));
  }
  return out;
}

// A text of `type` at `a`: a wide string or a C string; none for a localized key.
bool TextAt(const uint8_t* base, uint8_t type, uint32_t a, std::u16string& out) {
  out.clear();
  if (!a) return false;
  if (type == kTypeWideString) {
    for (size_t i = 0; i < 1024; ++i) {
      const char16_t c = char16_t((base[a + 2 * i] << 8) | base[a + 2 * i + 1]);
      if (!c) break;
      out.push_back(c);
    }
    return true;
  }
  if (type == kTypeString) {
    for (size_t i = 0; i < 1024 && base[a + i]; ++i) out.push_back(char16_t(base[a + i]));
    return true;
  }
  return false;
}

// A component's text (+2 its type, +8 its value).
bool TextOf(const uint8_t* base, uint32_t component, std::u16string& out) {
  return component && TextAt(base, base[component + 2], L32(base, component + 8), out);
}

// The search the scripts set: its field and its words, folded.
struct Query {
  Field field = Field::kTitle;
  std::vector<std::u16string> words;
};

bool ReadQuery(const uint8_t* base, Query& q) {
  const uint32_t text = GlobalNode(base, kTextKey);
  const uint32_t field = GlobalNode(base, kFieldKey);
  std::u16string typed;
  // A global's node: +2 its type, +12 its value.
  if (!text || !TextAt(base, base[text + 2], L32(base, text + 12), typed)) return false;
  const uint32_t f = field ? L32(base, field + 12) : 0;
  q.field = f == QbKey("artist") ? Field::kArtist
          : f == QbKey("album")  ? Field::kAlbum
          : f == QbKey("charter") ? Field::kCharter
          : f == QbKey("genre")  ? Field::kGenre
                                 : Field::kTitle;
  q.words.clear();
  std::u16string word;
  for (char16_t c : Folded(typed)) {
    if (c == u' ') {
      if (!word.empty()) q.words.push_back(word), word.clear();
    } else {
      word.push_back(c);
    }
  }
  if (!word.empty()) q.words.push_back(word);
  return !q.words.empty();
}

uint32_t ChecksumOf(const uint8_t* base, uint32_t ui) {
  uint32_t c = L32(base, ui + 4);
  if (!c || L32(base, c + 4) != kSongChecksum) c = Component(base, ui, kSongChecksum);
  return c ? L32(base, c + 8) : 0;
}

bool Matches(const uint8_t* base, const Query& q, uint32_t ui) {
  std::u16string text;
  if (q.field == Field::kCharter) {
    std::lock_guard lock(g_mutex);
    const auto it = g_charters.find(ChecksumOf(base, ui));
    if (it == g_charters.end()) return false;
    text = it->second;
  } else {
    const char* key = q.field == Field::kArtist ? "song_artist"
                    : q.field == Field::kAlbum  ? "song_album_title"
                    : q.field == Field::kGenre  ? "song_genre_string"
                                                : "song_title";
    if (!TextOf(base, Component(base, ui, QbKey(key)), text)) return false;
    text = Folded(std::move(text));
  }
  for (const std::u16string& w : q.words) {
    if (text.find(w) == std::u16string::npos) return false;
  }
  return true;
}

// The query read once a filter pass (its text changes only between passes).
thread_local Query t_query;
thread_local uint32_t t_query_text = 0;
thread_local uint32_t t_query_field = 0;

const Query* CurrentQuery(const uint8_t* base) {
  const uint32_t text = GlobalNode(base, kTextKey), field = GlobalNode(base, kFieldKey);
  const uint32_t text_value = text ? L32(base, text + 12) : 0, field_value = field ? L32(base, field + 12) : 0;
  if (text_value != t_query_text || field_value != t_query_field) {
    t_query_text = text_value;
    t_query_field = field_value;
    if (!ReadQuery(base, t_query)) t_query.words.clear();
  }
  return t_query.words.empty() ? nullptr : &t_query;
}

}  // namespace

namespace song_search {

void SetCharters(std::unordered_map<uint32_t, std::string> charters) {
  std::unordered_map<uint32_t, std::u16string> folded;
  for (auto& [song, charter] : charters) {
    if (!charter.empty()) folded.emplace(song, Folded(Utf16(charter)));
  }
  std::lock_guard lock(g_mutex);
  g_charters = std::move(folded);
}

bool OnResolve(uint8_t* base, uint32_t component) {
  const uint8_t type = base[component + 2];  // a name, or a global's alias (26) as an expression's $name is
  if ((type != kTypeName && type != 26) || L32(base, component + 8) != kCountKey) return false;
  Query q;
  int32_t count = 0;
  const uint32_t source = g_source.load(std::memory_order_acquire);
  if (source && ReadQuery(base, q)) {
    // The content source's songs: +92 / +96 its vector of {ui struct, checksum}.
    const uint32_t begin = L32(base, source + 92), end = L32(base, source + 96);
    for (uint32_t e = begin; e && e < end; e += 8) {
      const uint32_t ui = L32(base, e);
      if (!ui) continue;
      const uint32_t s = Component(base, ui, kSongSource);
      if (s && L32(base, s + 8) == kGhTunes) continue;  // the GH Tracks songs, hidden in the song list
      if (Matches(base, q, ui)) ++count;
    }
  }
  REXLOG_INFO("[song search] {} songs match", count);
  base[component + 2] = kTypeInteger;
  S32(base, component + 8, uint32_t(count));
  return true;
}

bool SongsIfChanged(const uint8_t* base, bool again, std::vector<ghwor::phone::Song>& songs) {
  static uint32_t last_source = 0, last_begin = 0, last_end = 0;
  const uint32_t source = g_source.load(std::memory_order_acquire);
  if (!source) return false;
  const uint32_t begin = L32(base, source + 92), end = L32(base, source + 96);
  if (!begin || end <= begin) return false;
  if (!again && source == last_source && begin == last_begin && end == last_end) return false;
  last_source = source;
  last_begin = begin;
  last_end = end;
  const auto text = [&](uint32_t s, const char* key) { return ghwor::streamer::TextOf(base, Component(base, s, QbKey(key))); };
  const auto number = [&](uint32_t s, const char* key) -> int32_t {
    const uint32_t c = Component(base, s, QbKey(key));
    if (!c) return 0;
    const uint32_t v = L32(base, c + 8);
    if (base[c + 2] == kTypeInteger) return int32_t(v);
    if (base[c + 2] != kTypeFloat) return 0;
    float f;
    std::memcpy(&f, &v, 4);
    return f > -1e9f && f < 1e9f ? int32_t(f + 0.5f) : 0;
  };
  const uint32_t sources = GlobalStruct(base, "gh_songlist");
  std::unordered_map<uint32_t, std::string> names;  // a source's name, by its key
  // The fields that the game sorts its list by ($g_songlist_sort_array).
  for (uint32_t e = begin; e < end; e += 8) {  // as OnResolve
    const uint32_t ui = L32(base, e);
    if (!ui) continue;
    const uint32_t s = Component(base, ui, kSongSource);
    const uint32_t key = s ? L32(base, s + 8) : 0;
    if (key == kGhTunes) continue;
    ghwor::phone::Song song;
    song.id = ChecksumOf(base, ui);
    song.title = text(ui, "song_title");
    if (!song.id || song.title.empty()) continue;
    song.artist = text(ui, "song_artist");
    song.album = text(ui, "song_album_title");
    song.genre = text(ui, "song_genre_string");
    const auto [name, first] = names.try_emplace(key);
    if (first) {
      name->second = text(ui, "song_source_txt");
      const uint32_t c = name->second.empty() && sources && key ? Component(base, sources, key) : 0;
      if (c && base[c + 2] == kTypeStruct) name->second = text(L32(base, c + 8), "frontend_desc");
    }
    song.source = name->second;
    song.numbers = {number(ui, "song_year"), number(ui, "song_duration"), number(ui, "song_num_times_played"),
                    number(ui, "song_stars"), number(ui, "song_guitar_difficulty_rating"),
                    number(ui, "song_bass_difficulty_rating"), number(ui, "song_drums_difficulty_rating"),
                    number(ui, "song_vocals_difficulty_rating")};
    songs.push_back(std::move(song));
  }
  return true;
}

}  // namespace song_search

// [[midasm_hook]] at 0x823EB128 (the entry of sub_823EB128, a song tested against a filter): r3 = the filter, at the
// content source + 116. The song list's source is the last one tested before a search is typed.
void GHWoRSongSearchSourceHook(PPCRegister& r3) {
  if (r3.u32 > 116) g_source.store(r3.u32 - 116, std::memory_order_release);
}

// [[midasm_hook]] at 0x823EB18C (a condition's key about to be looked up in the song; r11 + r26 the condition, its key
// first; r18 the song's ui struct), jump_address_on_true = 0x823EB2C0 (the condition met). Ours: the song matches the
// search. Not ours, or no match: the game's own test (our key is in no song: no match).
bool GHWoRSongSearchTestHook(PPCRegister& r11, PPCRegister& r18, PPCRegister& r26) {
  const uint8_t* base = GuestBase();
  if (!base || L32(base, r11.u32 + r26.u32) != kSearchKey || !r18.u32) return false;
  const Query* q = CurrentQuery(base);
  return q && Matches(base, *q, r18.u32);
}
