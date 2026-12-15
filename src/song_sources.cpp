// The song list's sources as the downloadable content names them: see song_sources.h.

#include "song_sources.h"

#include "guest_qb.h"

#include <rex/kernel/heap.h>
#include <rex/logging/log_category.h>
#include <rex/path_settings.h>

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

struct Change {
  uint32_t crc = 0, desc = 0, icon = 0;
};

bool Hex(const std::string& s, uint32_t& out) {
  if (s.empty() || s.size() > 8) return false;
  char* end = nullptr;
  const unsigned long v = std::strtoul(s.c_str(), &end, 16);
  if (!end || *end) return false;
  out = uint32_t(v);
  return true;
}

std::vector<Change> ReadChanges(const std::filesystem::path& file) {
  std::vector<Change> changes;
  std::ifstream in(file);
  std::string line;
  while (std::getline(in, line)) {
    if (line.empty() || line[0] == '#') continue;
    std::istringstream words(line);
    std::string word;
    Change c;
    if (!(words >> word) || !Hex(word, c.crc)) continue;
    while (words >> word) {
      const size_t eq = word.find('=');
      if (eq == std::string::npos) continue;
      const std::string name = word.substr(0, eq), value = word.substr(eq + 1);
      if (name == "frontend_desc") Hex(value, c.desc);
      if (name == "icon") Hex(value, c.icon);
    }
    if (c.desc || c.icon) changes.push_back(c);
  }
  return changes;
}

}  // namespace

int Apply(uint8_t* base, rex::kernel::ISystemHeap* memory) {
  const std::filesystem::path user_root = REX_PATHS().user_root.Get();
  if (user_root.empty()) return 0;
  const std::filesystem::path file = user_root / "0000000000000000" / "41560883" / "00000002" / "gxnova-dlc-index" /
                                     "songlist_sources.txt";
  std::error_code ec;
  if (!std::filesystem::exists(file, ec)) return 0;
  const std::vector<Change> changes = ReadChanges(file);
  if (changes.empty()) return 0;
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
  return changed;
}

}  // namespace song_sources
