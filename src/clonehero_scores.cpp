// ghwor - the Clone Hero songs' scores, in a file of ours and a tag table of ours (local_docs/132, section 13).
//
// The game keeps a song's results (Quickplay+ stars, each challenge's best score and grade, plays) in global tags
// keyed by the song's checksum, in one table every save holds: sub_822A9938 sets a tag (r3 the table, r4 the key, r5
// the params struct, r6 the tags' schema), sub_822A96D0 finds one (r3 the table, r4 the key; the node's value or 0),
// sub_822A9878 takes a node from the table's fixed free list (+0 the buckets, +4 their count, +8 the free list, +24
// the nodes used). SetupSongtags makes a tag for every song at the start and that free list ran out at 3,747 songs
// (local_docs/132, P4).
//
// A Clone Hero song's tags live in a table of ours instead (the same layout, in guest memory, never saved by the game):
//   - finding or setting a Clone Hero key swaps r3 for our table, so the game's own code reads and writes them there
//     (the song list's stars, the results' best scores, the challenges) as it does its own songs';
//   - at the start (SetupSongtags, the only native call of SetGlobalTags: a flag set around it, 0x822A8DC8) every song
//     gets its tag in our table, with scores.txt's record of it laid over the defaults the game passes; every song
//     needs one: the end of a song reads its tags for the achievements (FetchAchievementData, sub_824B2238), and a
//     missing tag gave it a null component (a crash reading guest address 2);
//   - every other set of a Clone Hero song's tags (the end of a song) has its fields added to the song's record and
//     scores.txt written again.
// <app.user_root>\clonehero\scores.txt: a block per song, "[<id>]" then "<field key>=<type>:<value>" (i int, f float
// bits, n name), field keys in hex.
// The blocks of songs no longer in the library are kept as they are, so a song taken out and put back keeps its scores.

#include "clonehero_scores.h"

#include "guest_qb.h"
#include "settings.h"

#include <rex/kernel/heap.h>
#include <rex/logging/log_category.h>
#include <rex/ppc/context.h>

#include <atomic>
#include <cstring>
#include <map>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace clonehero_scores {
namespace {

using namespace guest_qb;

constexpr uint32_t kBuckets = 4096;
constexpr uint32_t kSpareNodes = 256;  // a margin; every song's tag is made at the start
constexpr uint32_t kCloneBlock = 256 * 1024;

struct Field {
  uint8_t type = 0;
  uint32_t value = 0;
};
using Record = std::map<uint32_t, Field>;  // by the field's key, in order

std::mutex g_mutex;
std::map<uint32_t, std::string> g_ids;            // song key -> id
std::unordered_map<uint32_t, Record> g_records;   // song key -> its saved fields
std::string g_others;                             // the blocks of songs not in the library now, kept as they are
std::atomic<uint32_t> g_table{0};                 // our table in guest memory, 0 until Init
rex::kernel::ISystemHeap* g_memory = nullptr;
std::vector<Arena> g_clones;                      // the structs made for SetupSongtags
thread_local bool t_in_setup = false;

std::filesystem::path ScoresPath() {
  return ghwor::SettingValue<std::filesystem::path>("app.user_root", {}) / "clonehero" / "scores.txt";
}

void Read() {
  std::ifstream in(ScoresPath(), std::ios::binary);
  std::map<std::string, uint32_t> by_id;
  for (const auto& [key, id] : g_ids) by_id[id] = key;
  std::string line;
  Record* record = nullptr;
  bool other = false;
  g_others.clear();
  while (std::getline(in, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line.size() > 2 && line.front() == '[' && line.back() == ']') {
      const auto it = by_id.find(line.substr(1, line.size() - 2));
      record = it == by_id.end() ? nullptr : &g_records[it->second];
      other = !record;  // a song taken out of the library: its record is written back as it was
    }
    if (other) {
      g_others += line + "\n";
      continue;
    }
    if (line.empty() || line.front() == '[') continue;
    const size_t eq = line.find('=');
    if (!record || eq == std::string::npos || line.size() < eq + 3 || line[eq + 2] != ':') continue;
    Field f;
    f.type = line[eq + 1] == 'i' ? kTypeInteger : line[eq + 1] == 'f' ? kTypeFloat : line[eq + 1] == 'n' ? kTypeName : 0;
    if (!f.type) continue;
    f.value = uint32_t(std::strtoul(line.c_str() + eq + 3, nullptr, f.type == kTypeInteger ? 10 : 16));
    (*record)[uint32_t(std::strtoul(line.substr(0, eq).c_str(), nullptr, 16))] = f;
  }
}

void Write() {
  const std::filesystem::path path = ScoresPath();
  std::error_code ec;
  std::filesystem::create_directories(path.parent_path(), ec);
  const std::filesystem::path temp = path.string() + ".new";
  {
    std::ofstream out(temp, std::ios::binary | std::ios::trunc);
    out << "# The Clone Hero songs' scores (GHWoRRecomp, local_docs/132): their tags as the game sets them.\n";
    for (const auto& [key, id] : g_ids) {
      const auto it = g_records.find(key);
      if (it == g_records.end() || it->second.empty()) continue;
      out << "[" << id << "]\n";
      for (const auto& [field, f] : it->second) {
        char text[48];
        if (f.type == kTypeInteger) {
          std::snprintf(text, sizeof(text), "%08X=i:%d\n", field, int32_t(f.value));
        } else {
          std::snprintf(text, sizeof(text), "%08X=%c:%08X\n", field, f.type == kTypeFloat ? 'f' : 'n', f.value);
        }
        out << text;
      }
    }
    out << g_others;
  }
  std::filesystem::rename(temp, path, ec);
  if (ec) REXLOG_WARN("[clone hero] {} not written: {}", path.string(), ec.message());
}

// A params struct's int, float and name fields (a struct: +4 its first component; a component: +2 its type, +4 its
// name, +8 its value, +12 the next).
void Capture(const uint8_t* base, uint32_t s, Record& into) {
  for (uint32_t c = s ? L32(base, s + 4) : 0, guard = 0; c && guard < 1000; c = L32(base, c + 12), ++guard) {
    const uint8_t type = base[c + 2];
    const uint32_t key = L32(base, c + 4);
    if (key && (type == kTypeInteger || type == kTypeFloat || type == kTypeName)) into[key] = {type, L32(base, c + 8)};
  }
}

// The params of SetupSongtags with a record's fields laid over them, in a block of ours (0 when it is full and no
// other block can be had: the record is not applied).
uint32_t WithRecord(uint8_t* base, uint32_t params, const Record& record) {
  std::vector<Override> set;
  for (const auto& [key, f] : record) set.push_back({key, f.type, f.value});
  for (int attempt = 0; attempt < 2; ++attempt) {
    if (!g_clones.empty()) {
      const uint32_t made = CloneStruct(base, g_clones.back(), params, {}, set);
      if (made) return made;
    }
    const uint32_t block = g_memory ? g_memory->SystemHeapAlloc(kCloneBlock) : 0;
    if (!block) return 0;
    g_clones.emplace_back(base, block, kCloneBlock);
  }
  return 0;
}

}  // namespace

bool Init(uint8_t* base, rex::kernel::ISystemHeap* memory, const std::map<uint32_t, std::string>& songs) {
  std::lock_guard lock(g_mutex);
  g_ids = songs;
  g_memory = memory;
  g_records.clear();
  Read();
  const uint32_t nodes = uint32_t(g_ids.size()) + kSpareNodes;  // a node a song (16 bytes: its tag packed in 8)
  const uint32_t size = 32 + kBuckets * 4 + nodes * 16;
  const uint32_t table = memory ? memory->SystemHeapAlloc(size) : 0;
  if (!table) {
    REXLOG_WARN("[clone hero] the scores' table not made: the songs' scores are not kept");
    return false;
  }
  std::memset(base + table, 0, size);
  const uint32_t buckets = table + 32;
  const uint32_t first = buckets + kBuckets * 4;
  S32(base, table + 0, buckets);
  S32(base, table + 4, kBuckets);
  S32(base, table + 8, first);
  for (uint32_t i = 0; i < nodes; ++i) {
    S32(base, first + i * 16, i + 1 < nodes ? first + (i + 1) * 16 : 0);  // the free list's next
  }
  g_table.store(table, std::memory_order_release);
  REXLOG_INFO("[clone hero] scores: {} songs with a record ({}), a table of {} nodes", g_records.size(),
              ScoresPath().string(), nodes);
  return true;
}

}  // namespace clonehero_scores

using namespace clonehero_scores;

// [[midasm_hook]] 0x822A8DC8 (hooks/clonehero.toml; SetupSongtags sub_822A8AB0, before its bl SetGlobalTags) and
// 0x822A8DCC (after it): the sets SetupSongtags makes at the start are told apart from the songs' results.
void GHWoRCloneHeroSetupTagsEnter(PPCRegister& r3) {
  (void)r3;
  t_in_setup = true;
}
void GHWoRCloneHeroSetupTagsLeave(PPCRegister& r3) {
  (void)r3;
  t_in_setup = false;
}

// [[midasm_hook]] 0x822A96D0 (hooks/clonehero.toml; the entry of sub_822A96D0, a tag table's find): r3 = the table,
// r4 = the key. A Clone Hero song's key is looked for in our table.
void GHWoRCloneHeroTagFindHook(PPCRegister& r3, PPCRegister& r4) {
  const uint32_t table = g_table.load(std::memory_order_acquire);
  if (table && g_ids.count(r4.u32)) r3.u32 = table;  // g_ids is read-only once g_table is set
}

// [[midasm_hook]] 0x822A9944 (hooks/clonehero.toml; sub_822A9938 sets a global tag, after its prologue): r3 = the
// table, r4 = the key, r5 = the params. A Clone Hero song's tags go to our table: at the start with its record laid over
// the defaults; a song's results are added to its record and the file written.
bool GHWoRCloneHeroTagHook(PPCRegister& r3, PPCRegister& r4, PPCRegister& r5) {
  const uint32_t table = g_table.load(std::memory_order_acquire);
  if (!table) return false;
  std::lock_guard lock(g_mutex);
  if (!g_ids.count(r4.u32)) return false;
  uint8_t* base = GuestBase();
  if (!base) return true;
  if (t_in_setup) {
    const auto it = g_records.find(r4.u32);
    if (it != g_records.end() && !it->second.empty()) {
      const uint32_t params = WithRecord(base, r5.u32, it->second);
      if (params) r5.u32 = params;  // else the defaults (the record is still in the file)
    }
  }
  // More free nodes if they ran out (sub_822A9878 writes through a null node).
  if (!L32(base, table + 8)) {
    const uint32_t more = g_memory ? g_memory->SystemHeapAlloc(kSpareNodes * 16) : 0;
    if (!more) return true;
    for (uint32_t i = 0; i < kSpareNodes; ++i) {
      S32(base, more + i * 16, i + 1 < kSpareNodes ? more + (i + 1) * 16 : 0);
    }
    S32(base, table + 8, more);
  }
  r3.u32 = table;
  if (t_in_setup) return false;
  Record& record = g_records[r4.u32];
  Capture(base, r5.u32, record);
  Write();
  REXLOG_INFO("[clone hero] {}: its scores kept ({} fields)", g_ids[r4.u32], record.size());
  return false;
}
