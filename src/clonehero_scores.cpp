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
//   - the packed values live in our system-heap blocks. The game still packs and unpacks them with its own schema,
//     but the fixed PackedStruct pool is available for the game's own tags;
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
#include "safe_file.h"
#include "settings.h"

#include <rex/kernel/heap.h>
#include <rex/logging/log_category.h>
#include <rex/ppc/context.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstring>
#include <map>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace clonehero_scores {
namespace {

using namespace guest_qb;

constexpr uint32_t kBuckets = 4096;
constexpr uint32_t kSpareNodes = 256;  // a margin; every song's tag is made at the start
constexpr uint32_t kCloneBlock = 256 * 1024;
constexpr uint32_t kPackedBlock = 256 * 1024;

struct PackedBlock {
  uint32_t start;
  Arena arena;
};

struct Field {
  uint8_t type = 0;
  uint32_t value = 0;
};
using Record = std::map<uint32_t, Field>;  // by the field's key, in order

std::mutex g_mutex;
std::map<uint32_t, std::string> g_ids;            // song key -> id
// The keys of AddSong's songs: the find hook reads them and g_ids without the lock, so g_ids keeps the songs of the start
// and g_late_ids has these.
constexpr uint32_t kLateSongs = 64;
std::array<uint32_t, kLateSongs> g_late;
std::atomic<uint32_t> g_late_count{0};
std::map<uint32_t, std::string> g_late_ids;
std::unordered_map<uint32_t, Record> g_records;   // song key -> its saved fields
std::string g_others;                             // the blocks of songs not in the library now, kept as they are
std::atomic<uint32_t> g_table{0};                 // our table in guest memory, 0 until Init
rex::kernel::ISystemHeap* g_memory = nullptr;
std::atomic<bool> g_defaults{false};  // $ghwor_song_tags made
std::vector<Arena> g_clones;                      // the structs made for SetupSongtags
std::vector<PackedBlock> g_packed;
std::unordered_map<uint32_t, std::vector<uint32_t>> g_packed_free;  // aligned item size -> reusable slots
thread_local bool t_in_setup = false;
thread_local uint32_t t_own_set_frame = 0;

bool Ours(uint32_t key) {
  if (g_ids.count(key)) return true;
  const uint32_t count = g_late_count.load(std::memory_order_acquire);
  return std::find(g_late.begin(), g_late.begin() + count, key) != g_late.begin() + count;
}

// Whether a tag table has a key, as sub_822A96D0 looks (a node: +0 the key, +12 the next).
bool HasTag(const uint8_t* base, uint32_t table, uint32_t key) {
  const uint32_t count = L32(base, table + 4);
  uint32_t node = count ? L32(base, L32(base, table) + key % count * 4) : 0;
  for (; node; node = L32(base, node + 12)) {
    if (L32(base, node) == key) return true;
  }
  return false;
}

// The values that SetupSongtags gives a song, kept as $ghwor_song_tags for the songs added later.
void KeepDefaults(uint8_t* base, uint32_t params) {
  static bool done = false;
  if (done || !g_memory) return;
  done = true;
  std::vector<uint32_t> drop;
  int kept = 0;
  for (uint32_t c = params ? L32(base, params + 4) : 0, guard = 0; c && guard < 1000; c = L32(base, c + 12), ++guard) {
    const uint8_t type = base[c + 2];
    if (type == kTypeInteger || type == kTypeFloat || type == kTypeName) ++kept;
    else drop.push_back(L32(base, c + 4));  // its value would point to memory of the game that it may free
  }
  const uint32_t block = g_memory->SystemHeapAlloc(kCloneBlock);
  if (!block) return;
  Arena arena(base, block, kCloneBlock);
  const uint32_t made = CloneStruct(base, arena, params, drop, {});
  if (!made || !SetGlobal(base, arena, QbKey("ghwor_song_tags"), kTypeStruct, made)) {
    REXLOG_WARN("[clone hero] ghwor_song_tags not made: a new song needs a restart");
    return;
  }
  g_defaults = true;
  REXLOG_INFO("[clone hero] a song's first tags kept for new songs: {} fields, {} left out", kept, drop.size());
}

std::filesystem::path ScoresPath() {
  return ghwor::SettingValue<std::filesystem::path>("app.user_root", {}) / "clonehero" / "scores.txt";
}

void Read() {
  std::istringstream in(ghwor::safe_file::Read(ScoresPath()).value_or(std::string()));
  std::map<std::string, uint32_t> by_id;
  for (const auto* ids : {&g_ids, &g_late_ids}) {
    for (const auto& [key, id] : *ids) by_id[id] = key;
  }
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

// False when the drive did not take it: the file is then as it was, and the next result tries again with all of them.
bool Write() {
  const std::filesystem::path path = ScoresPath();
  std::ostringstream out;
  {
    out << "# The Clone Hero songs' scores (GHWoRRecomp, local_docs/132): their tags as the game sets them.\n";
    std::map<uint32_t, std::string> ids = g_ids;
    ids.insert(g_late_ids.begin(), g_late_ids.end());
    for (const auto& [key, id] : ids) {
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
  const std::string error = ghwor::safe_file::Replace(path, out.view(), true);
  if (!error.empty()) REXLOG_WARN("[clone hero] {} not written: {}", path.string(), error);
  return error.empty();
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

uint32_t PackedSlotSize(const uint8_t* base, uint32_t pool) {
  // The native pool gives its item size at +96. Preserve 16-byte alignment for the guest's packed data.
  return (L32(base, pool + 96) + 15) & ~15u;
}

uint32_t AllocatePacked(uint8_t* base, uint32_t size) {
  if (!size || size > kPackedBlock || !g_memory) return 0;
  auto& free = g_packed_free[size];
  if (!free.empty()) {
    const uint32_t address = free.back();
    free.pop_back();
    std::memset(base + address, 0, size);
    return address;
  }
  if (!g_packed.empty()) {
    if (const uint32_t address = g_packed.back().arena.Alloc(size)) return address;
  }
  const uint32_t block = g_memory->SystemHeapAlloc(kPackedBlock);
  if (!block) return 0;
  g_packed.push_back({block, Arena(base, block, kPackedBlock)});
  return g_packed.back().arena.Alloc(size);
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

bool AddSong(uint32_t key, const std::string& id) {
  std::lock_guard lock(g_mutex);
  const uint32_t at = g_late_count.load(std::memory_order_relaxed);
  if (!g_table.load() || !g_defaults || at >= kLateSongs) return false;
  g_late_ids[key] = id;
  g_late[at] = key;
  g_late_count.store(at + 1, std::memory_order_release);
  Read();  // its record, if it was in the library before
  return true;
}

bool NeedsTag(const uint8_t* base, uint32_t key) {
  const uint32_t table = g_table.load(std::memory_order_acquire);
  std::lock_guard lock(g_mutex);
  return table && g_late_ids.count(key) && !HasTag(base, table, key);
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
  if (table && Ours(r4.u32)) r3.u32 = table;  // g_ids is read-only once g_table is set
}

// [[midasm_hook]] 0x822A9944 (hooks/clonehero.toml; sub_822A9938 sets a global tag, after its prologue): r3 = the
// table, r4 = the key, r5 = the params. A Clone Hero song's tags go to our table: at the start with its record laid over
// the defaults; a song's results are added to its record and the file written.
bool GHWoRCloneHeroTagHook(PPCRegister& r3, PPCRegister& r4, PPCRegister& r5, PPCRegister& r1) {
  t_own_set_frame = 0;
  const uint32_t table = g_table.load(std::memory_order_acquire);
  if (!table) return false;
  std::lock_guard lock(g_mutex);
  if (!Ours(r4.u32)) return false;
  uint8_t* base = GuestBase();
  if (!base) return true;
  if (t_in_setup) KeepDefaults(base, r5.u32);
  // A song added while the game runs gets its first tag from our script, as SetupSongtags gives the others theirs.
  const bool first = t_in_setup || !HasTag(base, table, r4.u32);
  if (first) {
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
  t_own_set_frame = r1.u32;
  r3.u32 = table;
  if (first) return false;
  Record& record = g_records[r4.u32];
  Capture(base, r5.u32, record);
  if (!Write()) return false;
  const auto id = g_ids.find(r4.u32);
  REXLOG_INFO("[clone hero] {}: its scores kept ({} fields)", id != g_ids.end() ? id->second : g_late_ids[r4.u32],
              record.size());
  return false;
}

// At the packed tag's allocation call in sub_822B1F48. Follow the guest frames back to this song's SetGlobalTag.
// A new tag calls through sub_822B0EC0. The existing-tag path can allocate through sub_822B1000 and sub_822B0F50.
bool GHWoRCloneHeroPackedAlloc(PPCRegister& pool_or_address, PPCRegister& r1) {
  if (!t_own_set_frame) return false;
  auto* base = GuestBase();
  if (!base) return false;
  const uint32_t caller = L32(base, r1.u32);
  if (!caller) return false;
  const uint32_t return_address = L32(base, caller - 8);
  uint32_t set_frame = L32(base, caller);
  uint32_t set_return = 0x822A99AC;
  if (return_address == 0x822B0F84) {
    if (!set_frame) return false;
    set_frame = L32(base, set_frame);
    set_return = 0x822A998C;
  } else if (return_address != 0x822B0F40) {
    return false;
  }
  if (set_frame != t_own_set_frame || L32(base, set_frame - 8) != set_return) return false;

  const std::lock_guard lock(g_mutex);
  const uint32_t size = PackedSlotSize(base, pool_or_address.u32);
  const uint32_t address = AllocatePacked(base, size);
  if (!address) {
    REXLOG_WARN("[clone hero] could not allocate {} bytes for a packed song tag", size);
    return false;
  }
  pool_or_address.u32 = address;
  return true;
}

// The native destructor would put this pointer back into its fixed pool. Return our slots to the matching size
// class in our own arena instead. Other PackedStruct values still use the native destructor.
bool GHWoRCloneHeroPackedFree(PPCRegister& schema, PPCRegister& address) {
  const std::lock_guard lock(g_mutex);
  for (const PackedBlock& block : g_packed) {
    if (address.u32 >= block.start && address.u32 - block.start < kPackedBlock) {
      const auto* base = GuestBase();
      const uint32_t size = PackedSlotSize(base, L32(base, schema.u32 + 20));
      g_packed_free[size].push_back(address.u32);
      return true;
    }
  }
  return false;
}
