// The game's script data in guest memory (guest_qb.h).

#include "guest_qb.h"

#include <rex/filesystem.h>
#include <rex/filesystem/vfs.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xmemory.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <span>

namespace guest_qb {

uint8_t* GuestBase() {
  rex::system::KernelState* kernel = rex::system::kernel_state();
  return kernel && kernel->memory() ? kernel->memory()->virtual_membase() : nullptr;
}

// Whether the guest's C string at `address` is `text`, ignoring case.
bool GuestStringIs(const uint8_t* base, uint32_t address, const char* text) {
  if (!address) {
    return false;
  }
  const size_t n = std::strlen(text);
  for (size_t i = 0; i <= n; ++i) {
    const char c = static_cast<char>(base[address + i]);
    if (std::tolower(static_cast<unsigned char>(c)) != std::tolower(static_cast<unsigned char>(text[i]))) {
      return false;
    }
  }
  return true;
}

// A name's QBKey, as the game makes them: lower case, '/' as '\', CRC-32 without the final inversion. Without that
// inversion a key is the CRC's running state, so QbKeyAppend(QbKey(a), b) == QbKey(a + b).
uint32_t QbKeyAppend(uint32_t crc, std::string_view more) {
  for (char c : more) {
    c = c == '/' ? '\\' : c;
    crc ^= uint8_t(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
    for (int bit = 0; bit < 8; ++bit) {
      crc = (crc & 1) ? (crc >> 1) ^ 0xEDB88320 : crc >> 1;
    }
  }
  return crc;
}

uint32_t QbKey(std::string_view name) { return QbKeyAppend(0xFFFFFFFF, name); }

std::string Trim(std::string s) {
  while (!s.empty() && (s.back() == '\r' || s.back() == ' ' || s.back() == '\t')) s.pop_back();
  size_t i = 0;
  while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
  return s.substr(i);
}

// A file of the game's data (with the overlays), whole; empty when missing or larger than `max`.
std::string ReadGameFile(rex::filesystem::VirtualFileSystem* fs, const char* path, size_t max) {
  rex::filesystem::Entry* entry = fs->ResolvePath(path);
  if (!entry || entry->size() == 0 || entry->size() > max) {
    return {};
  }
  rex::filesystem::File* file = nullptr;
  if (entry->Open(rex::filesystem::FileAccess::kFileReadData, &file) != rex::X_STATUS(0) || !file) {
    return {};
  }
  std::string text(entry->size(), '\0');
  size_t read = 0;
  file->ReadSync(std::span<uint8_t>(reinterpret_cast<uint8_t*>(text.data()), text.size()), 0, &read);
  file->Destroy();
  text.resize(read);
  return text;
}

// Guest memory, big-endian.
uint32_t L32(const uint8_t* base, uint32_t a) {
  uint32_t v;
  std::memcpy(&v, base + a, 4);
  return __builtin_bswap32(v);
}
void S32(uint8_t* base, uint32_t a, uint32_t v) {
  v = __builtin_bswap32(v);
  std::memcpy(base + a, &v, 4);
}

// A global's node (src/script_globals.cpp's FindNode: 32768 buckets by the key's low 15 bits, +4 key, +16 next).
uint32_t GlobalNode(const uint8_t* base, uint32_t key) {
  const uint32_t table = L32(base, kGlobalTable);
  if (!table) return 0;
  uint32_t node = L32(base, table + (key & 0x7FFF) * 4);
  for (int guard = 0; node && L32(base, node + 4) != key && guard < 100000; ++guard) {
    node = L32(base, node + 16);
  }
  return node;
}

// An array global's header (+2 the elements' type, +4 their count, +8 the one element or a pointer to them).
uint32_t GlobalArray(const uint8_t* base, std::string_view name) {
  const uint32_t node = GlobalNode(base, QbKey(name));
  return node && base[node + 2] == kTypeArray ? L32(base, node + 12) : 0;
}

std::vector<uint32_t> ArrayStructs(const uint8_t* base, uint32_t array) {
  std::vector<uint32_t> out;
  const uint32_t count = L32(base, array + 4);
  if (!count || base[array + 2] != kTypeStruct) return out;
  if (count == 1) return {L32(base, array + 8)};
  const uint32_t list = L32(base, array + 8);
  for (uint32_t i = 0; i < count; ++i) out.push_back(L32(base, list + 4 * i));
  return out;
}

// A struct's component named `key` (a struct: +4 its first component; a component: +2 type, +4 name, +8 value,
// +12 next).
uint32_t Component(const uint8_t* base, uint32_t s, uint32_t key) {
  for (uint32_t c = L32(base, s + 4), guard = 0; c && guard < 1000; c = L32(base, c + 12), ++guard) {
    if (L32(base, c + 4) == key) return c;
  }
  return 0;
}

// A copy of a struct whose components are new nodes holding the same values (a substructure stays shared), less the
// components in `drop`; `set` gives a component's new value (and type) by its name, `add` components appended.
uint32_t CloneStruct(uint8_t* base, Arena& arena, uint32_t s, const std::vector<uint32_t>& drop,
                     const std::vector<Override>& set) {
  const uint32_t header = arena.Alloc(8);
  if (!header) return 0;
  S32(base, header, L32(base, s));
  uint32_t link = header + 4;
  std::vector<bool> used(set.size(), false);
  for (uint32_t c = L32(base, s + 4), guard = 0; c && guard < 1000; c = L32(base, c + 12), ++guard) {
    const uint32_t key = L32(base, c + 4);
    if (key && std::find(drop.begin(), drop.end(), key) != drop.end()) continue;
    const uint32_t n = arena.Alloc(16);
    if (!n) return 0;
    S32(base, n, L32(base, c));
    S32(base, n + 4, key);
    S32(base, n + 8, L32(base, c + 8));
    for (size_t i = 0; i < set.size(); ++i) {
      if (key && set[i].key == key) {
        base[n + 2] = set[i].type;
        S32(base, n + 8, set[i].value);
        used[i] = true;
      }
    }
    S32(base, link, n);
    link = n + 12;
  }
  for (size_t i = 0; i < set.size(); ++i) {   // a field the original lacks
    if (used[i]) continue;
    const uint32_t n = arena.Alloc(16);
    if (!n) return 0;
    S32(base, n, 0x00010000 | (uint32_t(set[i].type) << 8));
    S32(base, n + 4, set[i].key);
    S32(base, n + 8, set[i].value);
    S32(base, link, n);
    link = n + 12;
  }
  return header;
}

// A new global, a node of the interpreter's table as the game's loaded ones are (+0 00 20 TT 00, +4 its key, +8 its
// file's key, 0 for ours, +12 its value, +16 the next node of the bucket), put first in its bucket once whole.
uint32_t AddGlobal(uint8_t* base, Arena& arena, uint32_t key, uint8_t type, uint32_t value) {
  const uint32_t table = L32(base, kGlobalTable);
  const uint32_t node = table ? arena.Alloc(20) : 0;
  if (!node) return 0;
  S32(base, node, 0x00200000 | (uint32_t(type) << 8));
  S32(base, node + 4, key);
  S32(base, node + 12, value);
  const uint32_t bucket = table + (key & 0x7FFF) * 4;
  S32(base, node + 16, L32(base, bucket));
  std::atomic_thread_fence(std::memory_order_release);
  S32(base, bucket, node);
  return node;
}

// A global's value set (a new global when there is none of that name); false when a global of another type has it.
bool SetGlobal(uint8_t* base, Arena& arena, uint32_t key, uint8_t type, uint32_t value) {
  const uint32_t node = GlobalNode(base, key);
  if (!node) return AddGlobal(base, arena, key, type, value) != 0;
  if (base[node + 2] != type) return false;
  std::atomic_thread_fence(std::memory_order_release);
  S32(base, node + 12, value);
  return true;
}

// The text in guest memory: a C string, or UTF-16 big-endian from UTF-8 (the menus' names).
uint32_t GuestString(uint8_t* base, Arena& arena, const std::string& s) {
  const uint32_t a = arena.Alloc(uint32_t(s.size()) + 1);
  if (a) std::memcpy(base + a, s.c_str(), s.size() + 1);
  return a;
}
uint32_t GuestWideString(uint8_t* base, Arena& arena, const std::string& utf8) {
  std::u16string w;
  for (size_t i = 0; i < utf8.size();) {
    uint32_t c = uint8_t(utf8[i]);
    int n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
    if (n > 1) c &= (0xFF >> (n + 1));
    for (int k = 1; k < n && i + k < utf8.size(); ++k) c = (c << 6) | (uint8_t(utf8[i + k]) & 0x3F);
    i += n;
    // The game's fonts have no middle dot, U+00B7 (the launcher's look names, "Traje 1 <dot> Estilo 2", drew a
    // stray glyph; local_docs/112): a comma, "Traje 1, Estilo 2".
    if (c == 0xB7) {
      if (!w.empty() && w.back() == u' ') w.pop_back();
      c = ',';
    }
    w.push_back(c < 0x10000 ? char16_t(c) : u'?');
  }
  const uint32_t a = arena.Alloc(uint32_t(w.size() + 1) * 2);
  if (!a) return 0;
  for (size_t i = 0; i <= w.size(); ++i) {
    const char16_t ch = i < w.size() ? w[i] : 0;
    base[a + 2 * i] = uint8_t(ch >> 8);
    base[a + 2 * i + 1] = uint8_t(ch);
  }
  return a;
}

// An array global made longer: a new list of the old elements and the new ones (the header written in place).
bool AppendToArray(uint8_t* base, Arena& arena, uint32_t array, const std::vector<uint32_t>& add) {
  std::vector<uint32_t> all = ArrayStructs(base, array);
  if (L32(base, array + 4) && all.empty()) return false;   // an array of something else
  all.insert(all.end(), add.begin(), add.end());
  if (all.size() < 2) {
    base[array + 2] = kTypeStruct;
    S32(base, array + 4, uint32_t(all.size()));
    S32(base, array + 8, all.empty() ? 0 : all[0]);
    return true;
  }
  const uint32_t list = arena.Alloc(4 * uint32_t(all.size()));
  if (!list) return false;
  for (size_t i = 0; i < all.size(); ++i) S32(base, list + 4 * uint32_t(i), all[i]);
  base[array + 2] = kTypeStruct;
  S32(base, array + 8, list);
  S32(base, array + 4, uint32_t(all.size()));
  return true;
}

// An array: the header (+0 00 01 TT 00, +4 the count, +8 the one element or the list) of elements of one type.
uint32_t MakeArray(uint8_t* base, Arena& arena, uint8_t type, const std::vector<uint32_t>& elements,
                   uint32_t empty_word) {
  const uint32_t header = arena.Alloc(12);
  if (!header) return 0;
  if (elements.empty()) {
    S32(base, header, empty_word);
    return header;
  }
  S32(base, header, 0x00010000 | (uint32_t(type) << 8));
  S32(base, header + 4, uint32_t(elements.size()));
  if (elements.size() == 1) {
    S32(base, header + 8, elements[0]);
    return header;
  }
  const uint32_t list = arena.Alloc(4 * uint32_t(elements.size()));
  if (!list) return 0;
  for (size_t i = 0; i < elements.size(); ++i) S32(base, list + 4 * uint32_t(i), elements[i]);
  S32(base, header + 8, list);
  return header;
}
uint32_t MakeStructArray(uint8_t* base, Arena& arena, const std::vector<uint32_t>& structs, uint32_t empty_word) {
  return MakeArray(base, arena, kTypeStruct, structs, empty_word);
}

}  // namespace guest_qb
