// The song list's sources as the downloadable content names them: see song_sources.h.

#include "song_sources.h"

#include "guest_qb.h"
#include "settings.h"

#include <rex/kernel/heap.h>
#include <rex/logging/log_category.h>
#include <rex/path_settings.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace song_sources {

namespace {

using namespace guest_qb;

constexpr uint8_t kTypeGlobalReference = 26;  // a struct's "$name" component (src/clonehero_songs.cpp)
constexpr uint32_t kEmptyArray = 0x00010000;  // the disc's own empty lists (gh6_dlc_songlist)

// What a package changes of one of the disc's sources.
struct Change {
  uint32_t crc = 0, desc = 0, icon = 0;
};
// A source of the player's.
struct Source {
  uint32_t crc = 0, list = 0, props = 0, icon = 0;
  std::string name;
};
struct File {
  std::vector<Change> changes;
  std::vector<Source> sources;
};

bool Hex(const std::string& s, uint32_t& out) {
  if (s.empty() || s.size() > 8) return false;
  char* end = nullptr;
  const unsigned long v = std::strtoul(s.c_str(), &end, 16);
  if (!end || *end) return false;
  out = uint32_t(v);
  return true;
}

File ReadFile(const std::filesystem::path& path) {
  File file;
  std::ifstream in(path);
  std::string line;
  while (std::getline(in, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line.empty() || line[0] == '#') continue;
    // The name of a source is the rest of its line, spaces and all.
    std::string name;
    if (const size_t at = line.find(" name="); line.starts_with("source ") && at != std::string::npos) {
      name = line.substr(at + 6);
      line.resize(at);
    }
    std::istringstream words(line);
    std::string word;
    if (!(words >> word)) continue;
    const bool source = word == "source";
    uint32_t crc = 0;
    if ((source && !(words >> word)) || !Hex(word, crc)) continue;
    Change c{.crc = crc};
    Source s{.crc = crc, .name = name};
    while (words >> word) {
      const size_t eq = word.find('=');
      if (eq == std::string::npos) continue;
      const std::string key = word.substr(0, eq), value = word.substr(eq + 1);
      if (key == "frontend_desc") Hex(value, c.desc);
      if (key == "icon") Hex(value, source ? s.icon : c.icon);
      if (key == "list") Hex(value, s.list);
      if (key == "props") Hex(value, s.props);
    }
    if (source) {
      if (s.crc && s.list && s.props && !s.name.empty()) file.sources.push_back(std::move(s));
    } else if (c.desc || c.icon) {
      file.changes.push_back(c);
    }
  }
  return file;
}

// The player's sources, after the ones there are. The number added.
int AddSources(uint8_t* base, rex::kernel::ISystemHeap* memory, uint32_t gh_songlist,
               const std::vector<Source>& sources) {
  // Their props go where the downloaded songs' are, so the game takes their songs as downloaded ones.
  const uint32_t downloaded_props = GlobalStruct(base, "download_songlist_props");
  const uint32_t kCrc = QbKey("crc"), kList = QbKey("list"), kProps = QbKey("props"), kIcon = QbKey("icon");
  const uint32_t kDesc = QbKey("frontend_desc"), kDescEu = QbKey("frontend_desc_eu");
  const uint32_t kDownloaded = QbKey("gh6_dlc");
  uint32_t like = 0;
  std::vector<uint32_t> taken;
  for (const uint32_t s : ArrayStructs(base, gh_songlist)) {
    const uint32_t crc = Component(base, s, kCrc);
    if (!crc || base[crc + 2] != kTypeName) continue;
    taken.push_back(L32(base, crc + 8));
    if (taken.back() == kDownloaded) like = s;
  }
  if (!downloaded_props || !like) {
    REXLOG_WARN("[song sources] the game's downloaded songs' source or props not found: the player's sources not added, "
                "their songs are not in the list");
    return -1;
  }
  // The other components of the downloaded songs' source.
  std::vector<Override> rest;
  for (uint32_t c = L32(base, like + 4), guard = 0; c && guard < 64; c = L32(base, c + 12), ++guard) {
    const uint32_t key = L32(base, c + 4);
    if (key == kCrc || key == kList || key == kProps || key == kDesc || key == kDescEu) continue;
    rest.push_back({key, base[c + 2], L32(base, c + 8)});
  }
  // Each: a source's struct and its components, two empty values, two globals (20 bytes each), a reference, and its
  // name; gh_songlist's longer list.
  size_t size = 256 + 4 * (taken.size() + sources.size() + 8);
  for (const Source& s : sources) size += 256 + 16 * rest.size() + 2 * (s.name.size() + 2);
  const uint32_t block = memory->SystemHeapAlloc(uint32_t(size));
  if (!block) return -1;
  Arena arena(base, block, uint32_t(size));
  std::vector<uint32_t> add;
  for (const Source& s : sources) {
    if (std::find(taken.begin(), taken.end(), s.crc) != taken.end()) {
      REXLOG_WARN("[song sources] a source {:08X} is there already: \"{}\" not added", s.crc, s.name);
      continue;
    }
    taken.push_back(s.crc);
    StructBuilder source(base, arena);
    source.Add(kList, kTypeName, s.list);
    source.Add(kProps, kTypeName, s.props);
    source.Add(kDesc, kTypeWideString, GuestWideString(base, arena, s.name));
    source.Add(kCrc, kTypeName, s.crc);
    for (const Override& c : rest) source.Add(c.key, c.type, c.key == kIcon && s.icon ? s.icon : c.value);
    const uint32_t list = MakeArray(base, arena, kTypeName, {}, kEmptyArray);
    StructBuilder props(base, arena);
    if (arena.failed() || !SetGlobal(base, arena, s.list, kTypeArray, list) ||
        !SetGlobal(base, arena, s.props, kTypeStruct, props.address()) ||
        !AppendComponent(base, arena, downloaded_props, 0, kTypeGlobalReference, s.props)) {
      REXLOG_WARN("[song sources] \"{}\" ({:08X}) not added", s.name, s.crc);
      continue;
    }
    add.push_back(source.address());
    REXLOG_INFO("[song sources] the player's source \"{}\" ({:08X})", s.name, s.crc);
  }
  if (!add.empty() && !AppendToArray(base, arena, gh_songlist, add)) {
    REXLOG_WARN("[song sources] the song list's sources not made longer: the player's not added");
    return -1;
  }
  return int(add.size());
}

}  // namespace

int Apply(uint8_t* base, rex::kernel::ISystemHeap* memory) {
  const std::filesystem::path user_root = REX_PATHS().user_root.Get();
  if (user_root.empty()) return 0;
  const std::filesystem::path file = user_root / "0000000000000000" / "41560883" / "00000002" / "gxnova-dlc-index" /
                                     "songlist_sources.txt";
  std::error_code ec;
  if (!std::filesystem::exists(file, ec)) return 0;
  const File read = ReadFile(file);
  const std::vector<Change>& changes = read.changes;
  if (changes.empty() && read.sources.empty()) return 0;
  if (!base || !memory) return -1;
  const uint32_t gh_songlist = GlobalArray(base, "gh_songlist");
  if (!gh_songlist) {
    REXLOG_WARN("[song sources] the game's gh_songlist not found: the packages' names of its sources not given");
    return -1;
  }
  // A component each source may gain (its icon): 16 bytes.
  const uint32_t size = 16 * uint32_t(changes.size()) + 64;
  const uint32_t block = memory->SystemHeapAlloc(size);
  if (!block) return -1;
  Arena arena(base, block, size);
  const uint32_t kCrc = QbKey("crc"), kDesc = QbKey("frontend_desc"), kIcon = QbKey("icon");
  int changed = 0;
  for (const uint32_t source : ArrayStructs(base, gh_songlist)) {
    const uint32_t crc = Component(base, source, kCrc);
    if (!crc || base[crc + 2] != kTypeName) continue;
    for (const Change& c : changes) {
      if (c.crc != L32(base, crc + 8)) continue;
      bool any = false;
      if (c.desc) {
        const uint32_t desc = Component(base, source, kDesc);
        if (desc) {
          // The disc's sources name a localized text; a wide string would be the game's own Clone Hero sources'.
          base[desc + 2] = kTypeLocalized;
          S32(base, desc + 8, c.desc);
          any = true;
        }
      }
      if (c.icon) {
        if (const uint32_t icon = Component(base, source, kIcon)) {
          S32(base, icon + 8, c.icon);
          any = true;
        } else if (AppendComponent(base, arena, source, kIcon, kTypeName, c.icon)) {
          any = true;
        }
      }
      if (any) {
        ++changed;
        REXLOG_INFO("[song sources] source {:08X}: frontend_desc {:08X}, icon {:08X} (the packages' own)", c.crc, c.desc,
                    c.icon);
      }
    }
  }
  if (!read.sources.empty()) changed += std::max(0, AddSources(base, memory, gh_songlist, read.sources));
  return changed;
}

int NameDownloads(uint8_t* base) {
  if (!ghwor::GetSettings().dlc_with_its_game.Get()) return 0;
  const std::vector<uint32_t> sources = ArrayStructs(base, GlobalArray(base, "gh_songlist"));
  const auto find = [&](const char* crc) -> uint32_t {
    for (const uint32_t s : sources) {
      const uint32_t c = Component(base, s, QbKey("crc"));
      if (c && L32(base, c + 8) == QbKey(crc)) return Component(base, s, QbKey("frontend_desc"));
    }
    return 0;
  };
  int renamed = 0;
  for (const char* game : {"gh6", "gh5", "gh4"}) {
    const uint32_t from = find(game), to = find((std::string(game) + "_dlc").c_str());
    if (!from || !to) continue;
    base[to + 2] = base[from + 2];
    S32(base, to + 8, L32(base, from + 8));
    ++renamed;
  }
  REXLOG_INFO("[song sources] {} games' downloads under their own game's name", renamed);
  return renamed;
}

}  // namespace song_sources
