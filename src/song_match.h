// ghwor - whether two songs of the song list are the same recording's song: its title and artist as a key.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace song_match {

// Lower case, accents, punctuation and a leading "the" aside. A part in brackets counts only when it names another
// version of the song (live, a remix, a number, an overchart); a co-op chart is the same song's.
inline std::string Fold(std::string_view text, bool title) {
  if (text.starts_with("\\L")) text.remove_prefix(2);  // the texts' "do not translate" mark
  std::string s;
  for (size_t i = 0; i < text.size(); ++i) {
    const uint8_t c = uint8_t(text[i]);
    if (c == 0xC3 && i + 1 < text.size()) {  // U+00C0 to U+00FF
      static constexpr std::string_view kPlain =
          "aaaaaaaceeeeiiiidnooooo ouuuuytsaaaaaaaceeeeiiiidnooooo ouuuuyty";
      static_assert(kPlain.size() == 64);
      s += kPlain[uint8_t(text[++i]) & 0x3F];
    } else if (c == 0xE2 && i + 2 < text.size() && uint8_t(text[i + 1]) == 0x80) {  // quotes and dashes
      const uint8_t d = uint8_t(text[i + 2]);
      if (d >= 0x90 && d <= 0x95) s += ' ';
      i += 2;
    } else {
      s += c >= 'A' && c <= 'Z' ? char(c + 32) : char(c);
    }
  }
  std::string kept;
  for (size_t i = 0; i < s.size(); ++i) {
    if (s[i] != '(' && s[i] != '[') {
      kept += s[i];
      continue;
    }
    const size_t end = s.find_first_of(")]", i);
    if (end == std::string::npos) {
      kept += s[i];
      continue;
    }
    const std::string part = s.substr(i + 1, end - i - 1);
    bool version = part.find_first_of("0123456789") != std::string::npos;
    for (const char* word : {"live", "acoustic", "mix", "version", "part", "pt", "record", "demo", "edit", "overchart"}) {
      version = version || part.find(word) != std::string::npos;
    }
    kept += title && version ? " " + part + " " : " ";
    i = end;
  }
  std::string out, word;
  bool first = true;
  const auto finish = [&] {
    if (!word.empty() && !(first && word == "the")) out += (out.empty() ? "" : " ") + word;
    if (!word.empty()) first = false;
    word.clear();
  };
  for (const char c : kept) {
    if (c == ' ' || c == '-' || c == '/' || c == '_') {
      finish();
    } else if (c == '&') {
      finish();
      word = "and";
      finish();
    } else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || uint8_t(c) >= 0x80) {
      word += c;
    }
  }
  finish();
  return out;
}

struct Entry {
  uint32_t key = 0;
  int source = 0;    // its place among the sources, the best first
  bool own = false;  // the player's own (converted), always there
  bool coop = false;
  std::string title, artist;
};

// Each song with its better versions, the best first. Two songs of one of the game's sources are left alone (its own
// placeholders, a career's two versions).
inline std::unordered_map<uint32_t, std::vector<uint32_t>> Better(const std::vector<Entry>& songs) {
  std::unordered_map<std::string, std::vector<const Entry*>> same;
  for (const Entry& e : songs) {
    const std::string title = Fold(e.title, true), artist = Fold(e.artist, false);
    if (!title.empty() && !artist.empty()) same[title + "\n" + artist].push_back(&e);
  }
  std::unordered_map<uint32_t, std::vector<uint32_t>> out;
  for (auto& [text, group] : same) {
    for (size_t a = 0; a < group.size(); ++a) {
      std::vector<uint32_t> better;
      for (size_t b = 0; b < group.size(); ++b) {
        const Entry &x = *group[a], &y = *group[b];
        if (x.key == y.key) continue;
        const bool wins = y.source != x.source ? y.source < x.source
                                               : x.own && y.own && (y.coop != x.coop ? x.coop : b < a);
        if (wins) better.push_back(y.key);
      }
      if (!better.empty()) out[group[a]->key] = std::move(better);
    }
  }
  return out;
}

}  // namespace song_match
