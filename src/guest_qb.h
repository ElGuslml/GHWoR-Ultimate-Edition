// The game's script data in guest memory, read and made from the host: the interpreter's globals, structs, arrays,
// texts, and the game's data files through the overlays. Shared by the imported characters
// (src/imported_characters.cpp) and the imported venues (src/imported_venues.cpp).
#pragma once

#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace rex::filesystem {
class IFileSystem;
}

namespace guest_qb {

constexpr uint32_t kGlobalTable = 0x82986970;  // src/script_globals.cpp: the interpreter's globals

// The interpreter's node types.
constexpr uint8_t kTypeInteger = 1;
constexpr uint8_t kTypeFloat = 2;
constexpr uint8_t kTypeString = 3;
constexpr uint8_t kTypeWideString = 4;
constexpr uint8_t kTypeVector = 6;
constexpr uint8_t kTypeScript = 7;
constexpr uint8_t kTypeStruct = 10;
constexpr uint8_t kTypeArray = 12;
constexpr uint8_t kTypeName = 13;
constexpr uint8_t kTypeLocalized = 28;  // a localized string's key (qs'XXXXXXXX'): the text in the player's language

// Guest memory's base (null before the kernel has memory).
uint8_t* GuestBase();

// Whether the guest's C string at `address` is `text`, ignoring case.
bool GuestStringIs(const uint8_t* base, uint32_t address, const char* text);

// A name's QBKey, as the game makes them: lower case, '/' as '\', CRC-32 without the final inversion. Without that
// inversion a key is the CRC's running state, so QbKeyAppend(QbKey(a), b) == QbKey(a + b).
uint32_t QbKeyAppend(uint32_t crc, std::string_view more);
uint32_t QbKey(std::string_view name);

std::string Trim(std::string s);

// A file of the game's data (with the overlays), whole; empty when missing or larger than `max`.
std::string ReadGameFile(rex::filesystem::IFileSystem* fs, const char* path, size_t max);

// Guest memory, big-endian.
uint32_t L32(const uint8_t* base, uint32_t a);
void S32(uint8_t* base, uint32_t a, uint32_t v);

// A global's node (src/script_globals.cpp's FindNode: 32768 buckets by the key's low 15 bits, +4 key, +16 next).
uint32_t GlobalNode(const uint8_t* base, uint32_t key);
// An array global's header (+2 the elements' type, +4 their count, +8 the one element or a pointer to them).
uint32_t GlobalArray(const uint8_t* base, std::string_view name);
std::vector<uint32_t> ArrayStructs(const uint8_t* base, uint32_t array);
// A struct global's struct (0 when there is none of that name).
uint32_t GlobalStruct(const uint8_t* base, std::string_view name);
// A struct's component named `key` (a struct: +4 its first component; a component: +2 type, +4 name, +8 value,
// +12 next).
uint32_t Component(const uint8_t* base, uint32_t s, uint32_t key);

// Guest memory for the new structs: one block, used from its start.
class Arena {
 public:
  Arena(uint8_t* base, uint32_t start, uint32_t size) : base_(base), next_(start), end_(start + size) {}
  uint32_t Alloc(uint32_t size) {
    size = (size + 3) & ~3u;
    if (failed_ || end_ - next_ < size) {
      failed_ = true;
      return 0;
    }
    const uint32_t a = next_;
    next_ += size;
    std::memset(base_ + a, 0, size);
    return a;
  }
  bool failed() const { return failed_; }

 private:
  uint8_t* base_;
  uint32_t next_, end_;
  bool failed_ = false;
};

// A copy of a struct whose components are new nodes holding the same values (a substructure stays shared), less the
// components in `drop`; `set` gives a component's new value (and type) by its name (appended when the original
// lacks it).
struct Override {
  uint32_t key;
  uint8_t type;
  uint32_t value;
};
uint32_t CloneStruct(uint8_t* base, Arena& arena, uint32_t s, const std::vector<uint32_t>& drop,
                     const std::vector<Override>& set);

// A component appended to a struct already in memory (its last component's next set once the node is whole).
bool AppendComponent(uint8_t* base, Arena& arena, uint32_t s, uint32_t key, uint8_t type, uint32_t value);

// A new global, a node of the interpreter's table as the game's loaded ones are (+0 00 20 TT 00, +4 its key, +8 its
// file's key, 0 for ours, +12 its value, +16 the next node of the bucket), put first in its bucket once whole.
uint32_t AddGlobal(uint8_t* base, Arena& arena, uint32_t key, uint8_t type, uint32_t value);
// A global's value set (a new global when there is none of that name); false when a global of another type has it.
bool SetGlobal(uint8_t* base, Arena& arena, uint32_t key, uint8_t type, uint32_t value);

// The text in guest memory: a C string, or UTF-16 big-endian from UTF-8 (the menus' names).
uint32_t GuestString(uint8_t* base, Arena& arena, const std::string& s);
uint32_t GuestWideString(uint8_t* base, Arena& arena, const std::string& utf8);

// An array global made longer: a new list of the old elements and the new ones (the header written in place).
bool AppendToArray(uint8_t* base, Arena& arena, uint32_t array, const std::vector<uint32_t>& add);
// An array: the header (+0 00 01 TT 00, +4 the count, +8 the one element or the list) of elements of one type; an
// empty one is a single word, `empty_word` (the game's own empty arrays').
uint32_t MakeArray(uint8_t* base, Arena& arena, uint8_t type, const std::vector<uint32_t>& elements,
                   uint32_t empty_word);
uint32_t MakeStructArray(uint8_t* base, Arena& arena, const std::vector<uint32_t>& structs, uint32_t empty_word);
// An array's elements (its words: values, or the structs' / strings' addresses); empty for another node.
std::vector<uint32_t> ArrayWords(const uint8_t* base, uint32_t array);
// An array of words of `type` made longer (a new list of the old words and the new ones, the header in place); false
// when it holds another type.
bool AppendWordsToArray(uint8_t* base, Arena& arena, uint32_t array, uint8_t type, const std::vector<uint32_t>& add);

// A struct of components appended one by one: {name = value, ...} in the arena.
class StructBuilder {
 public:
  StructBuilder(uint8_t* base, Arena& arena) : base_(base), arena_(arena), s_(arena.Alloc(8)) {
    if (s_) S32(base_, s_, 0x00000100);
    link_ = s_ + 4;
  }
  void Add(uint32_t name, uint8_t type, uint32_t value) {
    const uint32_t c = s_ ? arena_.Alloc(16) : 0;
    if (!c) return;
    S32(base_, c, 0x00010000 | (uint32_t(type) << 8));
    S32(base_, c + 4, name);
    S32(base_, c + 8, value);
    S32(base_, link_, c);
    link_ = c + 12;
  }
  // A vector component: its value points to [00010000, x, y, z], as the game's loaded structs hold them.
  void AddVector(uint32_t name, const float (&v)[3]) {
    const uint32_t d = arena_.Alloc(16);
    if (!d) return;
    S32(base_, d, 0x00010000);
    for (int i = 0; i < 3; ++i) {
      uint32_t bits;
      std::memcpy(&bits, &v[i], 4);
      S32(base_, d + 4 + 4 * i, bits);
    }
    Add(name, kTypeVector, d);
  }
  uint32_t address() const { return s_; }

 private:
  uint8_t* base_;
  Arena& arena_;
  uint32_t s_, link_;
};

// The definitions' value text (the launcher's, GHWoRRecomp's local_docs/126 "C") in guest memory:
//   {#KKKKKKKK=value,value,...}  a struct (a component without "#name=" unnamed)
//   [value,...]                  an array of one type ([] empty)
//   123  -45  f:XXXXXXXX  "text"  #KKKKKKKK  qs:KKKKKKKK   an int, a float's bits, a string, a name, a localized key
// TextValue gives the value's node type and word; TextStructInto appends a struct's components to `into`. False when
// the text does not follow the form or the arena is full.
bool TextValue(uint8_t* base, Arena& arena, std::string_view text, uint8_t& type, uint32_t& word);
bool TextStructInto(uint8_t* base, Arena& arena, std::string_view text, StructBuilder& into);

}  // namespace guest_qb
