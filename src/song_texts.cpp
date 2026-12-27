// ghwor - a song's texts (song_texts.h).
//
// The player's own songs' come from their library (clonehero_songs::SongTextOf); the others' from their props in
// gh_songlist_props (the disc's, the downloaded content's: title, artist, year, album_title and genre when it is a
// text). The disc's titles and artists are localized keys (title = qs'Again'): their text in the player's language is
// the game's own lookup's, sub_823D7288 -> sub_82521418, a hash table at 0x82994AC0 ([+0] its bits, [+4] its buckets of
// 12 bytes {key, the string's object, next}, the text at the object's +4), read here on the main thread.

#include "song_texts.h"

#include "clonehero_songs.h"
#include "guest_qb.h"

#include <system_error>

namespace {

using namespace guest_qb;

// The game's localized texts: a key -> its text (sub_823D7288's table).
constexpr uint32_t kTextTable = 0x82994AC0;
// $name: a struct's component that brings in a global's components (gh_songlist_props' own).
constexpr uint8_t kTypeGlobalReference = 26;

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

// A song's props struct in `all` (gh_songlist_props), the last one, as the game's lookup keeps it: its own component, or
// one in the structs it refers to (the disc's gh6_songlist_props, download_songlist_props, the player's own songs'),
// which refer to others in turn: download_songlist_props holds no song itself, only a struct for each source of
// downloaded content, the imported songs' among them.
uint32_t SongProps(const uint8_t* base, uint32_t all, uint32_t song, int depth = 0) {
  uint32_t found = 0;
  for (uint32_t c = all ? L32(base, all + 4) : 0, guard = 0; c && guard < 100000; c = L32(base, c + 12), ++guard) {
    const uint32_t key = L32(base, c + 4);
    if (key == song && base[c + 2] == kTypeStruct) {
      found = L32(base, c + 8);
    } else if (!key && depth < 4 && (base[c + 2] == kTypeGlobalReference || base[c + 2] == kTypeName)) {
      const uint32_t node = GlobalNode(base, L32(base, c + 8));
      if (!node || base[node + 2] != kTypeStruct) continue;
      if (const uint32_t props = SongProps(base, L32(base, node + 12), song, depth + 1)) found = props;
    }
  }
  return found;
}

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

}  // namespace

namespace ghwor {

std::optional<SongTexts> TextsOfSong(const uint8_t* base, uint32_t song) {
  SongTexts t;
  clonehero_songs::SongText own;
  if (clonehero_songs::SongTextOf(song, own)) {
    t.title = own.title;
    t.artist = own.artist;
    t.album = own.album;
    t.year = own.year;
    t.genre = own.genre;
    t.playlist = own.playlist;
    t.charter = own.charter;
    t.cover = CoverOf(own.folder);
    t.folder = own.folder;
    t.own = true;
    return t;
  }
  const uint32_t props = SongProps(base, GlobalStruct(base, "gh_songlist_props"), song);
  if (!props) return std::nullopt;
  t.title = ComponentText(base, LastComponent(base, props, QbKey("title")));
  t.artist = ComponentText(base, LastComponent(base, props, QbKey("artist")));
  t.album = ComponentText(base, LastComponent(base, props, QbKey("album_title")));
  t.year = ComponentText(base, LastComponent(base, props, QbKey("year")));
  t.genre = ComponentText(base, LastComponent(base, props, QbKey("genre")));
  t.name = ComponentText(base, LastComponent(base, props, QbKey("name")));
  t.downloaded = SongProps(base, GlobalStruct(base, "download_songlist_props"), song) != 0;
  return t;
}

}  // namespace ghwor
