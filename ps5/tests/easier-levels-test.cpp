// easier-levels-test <notes.chart>...: makes the easier levels of each chart's guitar from its hardest one with
// easier_levels.h, checks what must hold for each, and prints them beside the author's own.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <string>

#include "easier_levels.h"

struct Note {
  int64_t tick = 0;
  uint32_t frets = 0;
  int64_t length = 0;
  bool hopo = false, tap = false;
};
struct Track {
  std::vector<Note> notes;
  std::vector<std::pair<int64_t, int64_t>> star;
};
struct Signature {
  int64_t tick;
  int beats, unit;
};
struct Tempos {
  int res = 192;
  std::map<int64_t, double> at;  // microbeats a minute / 1000
  double Ms(int64_t tick) const {
    double ms = 0, bpm = 120;
    int64_t from = 0;
    for (const auto& [t, b] : at) {
      if (t >= tick) break;
      ms += double(t - from) * 60000 / bpm / res, from = t, bpm = b;
    }
    return ms + double(tick - from) * 60000 / bpm / res;
  }
};

int failed = 0;
void Check(bool ok, const char* what, const char* file, int level) {
  if (!ok) ++failed, std::printf("FAILED: %s (level %d, %s)\n", what, level, file);
}

void Print(const char* name, const Track& t, const Tempos& map) {
  int chords = 0, used = 0, most = 0;
  size_t first = 0;
  for (size_t i = 0; i < t.notes.size(); ++i) {
    chords += std::popcount(t.notes[i].frets & 0x1F) > 1;
    used |= int(t.notes[i].frets);
    while (map.Ms(t.notes[i].tick) - map.Ms(t.notes[first].tick) >= 4000) ++first;
    most = std::max(most, int(i - first + 1));
  }
  const double span = (map.Ms(t.notes.back().tick) - map.Ms(t.notes.front().tick)) / 1000;
  std::printf("  %-14s %5zu notes, %4.1f a second, %4.1f in the busiest 4 s, %4d chords, frets %02X, star %zu\n", name,
              t.notes.size(), double(t.notes.size()) / std::max(span, 1.0), most / 4.0, chords, used, t.star.size());
}

int main(int argc, char** argv) {
  const char* names[] = {"Easy", "Medium", "Hard", "Expert"};
  for (int a = 1; a < argc; ++a) {
    std::ifstream in(argv[a]);
    std::string line, section;
    Tempos map;
    std::vector<Signature> signatures;
    std::map<std::string, std::map<int64_t, Note>> by;
    std::map<std::string, std::vector<std::pair<int64_t, int64_t>>> star;
    while (std::getline(in, line)) {
      if (const auto o = line.find('['); o != std::string::npos && line.find('=') == std::string::npos) {
        section = line.substr(o + 1, line.find(']') - o - 1);
        continue;
      }
      long long tick, x, y;
      if (section == "Song" && std::sscanf(line.c_str(), " Resolution = %lld", &x) == 1) map.res = int(x);
      if (std::sscanf(line.c_str(), " %lld = B %lld", &tick, &x) == 2) map.at[tick] = double(x) / 1000;
      if (const int n = std::sscanf(line.c_str(), " %lld = TS %lld %lld", &tick, &x, &y); n >= 2)
        signatures.push_back({tick, int(x), n == 3 ? 1 << y : 4});
      if (section.size() < 6 || section.substr(section.size() - 6) != "Single") continue;
      if (std::sscanf(line.c_str(), " %lld = S 2 %lld", &tick, &x) == 2) star[section].push_back({tick, x});
      if (std::sscanf(line.c_str(), " %lld = N %lld %lld", &tick, &x, &y) != 3 || (x > 4 && x != 7)) continue;
      Note& n = by[section][tick];
      n.tick = tick, n.frets |= 1u << x, n.length = std::max<int64_t>(n.length, y);
    }
    std::printf("%s\n", argv[a]);
    std::array<Track, 4> own, made;
    for (int d = 3; d >= 0; --d) {
      const std::string key = std::string(names[d]) + "Single";
      for (const auto& [t, n] : by[key]) own[size_t(d)].notes.push_back(n);
      own[size_t(d)].star = star[key];
      if (!own[size_t(d)].notes.empty()) Print((std::string("own ") + names[d]).c_str(), own[size_t(d)], map);
    }
    made[3] = own[3];
    for (int d = 2; d >= 0; --d) {
      const Track& from = made[size_t(d) + 1];
      Track& t = made[size_t(d)];
      t = easier_levels::Make(from, d, false, map, signatures, map.res);
      Print((std::string("made ") + names[d]).c_str(), t, map);
      Check(!t.notes.empty() && t.notes.size() <= from.notes.size(), "fewer notes", argv[a], d);
      std::map<int64_t, Note> harder;
      for (const Note& n : from.notes) harder[n.tick] = n;
      bool gap = true, frets = true, chords = true, held = true, there = true, hopo = true;
      for (size_t i = 0; i < t.notes.size(); ++i) {
        const Note& n = t.notes[i];
        const int count = std::popcount(n.frets & 0x9F);
        there &= harder.count(n.tick) > 0;
        frets &= n.frets && (d == 2 || !(n.frets & (d == 1 ? ~0x0Fu : ~0x07u)));
        chords &= count >= 1 && count <= (d ? 2 : 1);
        hopo &= d == 2 || (!n.hopo && !n.tap);
        if (i + 1 < t.notes.size()) {
          gap &= map.Ms(t.notes[i + 1].tick) - map.Ms(n.tick) >= easier_levels::kGuitarGapMs[size_t(d)] - 0.01;
          held &= n.tick + n.length < t.notes[i + 1].tick;
        }
      }
      Check(there, "each note is one of the harder level's", argv[a], d);
      Check(gap, "the notes are far enough apart", argv[a], d);
      Check(frets, "only the level's frets", argv[a], d);
      Check(chords, "no bigger chords than the level's", argv[a], d);
      Check(held, "a held note ends before the next", argv[a], d);
      Check(hopo, "no hammer-ons below hard", argv[a], d);
      for (const auto& s : t.star) {
        Check(std::any_of(t.notes.begin(), t.notes.end(),
                          [&](const Note& n) { return n.tick >= s.first && n.tick < s.first + s.second; }),
              "star power has notes", argv[a], d);
      }
    }
  }
  // The drums: the second kick alone is dropped, the hands are thinned.
  Track drums;
  for (int i = 0; i < 64; ++i) drums.notes.push_back({i * 48, i % 4 == 1 ? 0x40u : i % 8 == 0 ? 0x33u : 0x04u, 0});
  Tempos map;
  for (int d = 2; d >= 0; --d) {
    const Track t = easier_levels::Make(drums, d, true, map, std::vector<Signature>{}, 192);
    bool ok = !t.notes.empty();
    for (const Note& n : t.notes) ok &= n.frets && !(n.frets & 0x40) && std::popcount(n.frets) <= (d == 2 ? 3 : d == 1 ? 2 : 1);
    Check(ok, "the drums' hits", "drums", d);
  }
  std::printf(failed ? "%d failed\n" : "all checks passed\n", failed);
  return failed != 0;
}
