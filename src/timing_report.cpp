#include "timing_report.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <ctime>
#include <fstream>
#include <mutex>
#include <sstream>
#include <vector>

namespace ghwor::timing_report {
namespace {

constexpr int kPlayers = 8, kBins = 24, kBinMs = 10;  // -120 to +120 ms
constexpr size_t kKeep = 200, kFewest = 20;           // songs kept; strums a song needs to be written
constexpr double kPerfect = 35, kGreat = 50, kGood = 65;

struct Report {
  int64_t at = 0;
  uint32_t song = 0;
  int player = 0, strums = 0, others = 0, misses = 0;
  int middle = 0, spread = 0;  // the median, and half the width that holds the middle 68 % of the hits, ms
  std::array<int, 4> grades{};
  int score = 0, audio = kNoLag, video = kNoLag;
  std::array<int, kBins> bins{};
};

struct Open {
  std::vector<float> late;
  int others = 0, misses = 0, first_head = -1, last_head = -1;
};

std::mutex g_mutex;
std::filesystem::path g_file;
void (*g_log)(const std::string&) = nullptr;
std::vector<Report> g_reports;
std::array<Open, kPlayers> g_open;
uint32_t g_song = 0;
int g_audio = kNoLag, g_video = kNoLag;

void Write(std::ostream& out, const Report& r) {
  out << "1 " << r.at << ' ' << r.song << ' ' << r.player << ' ' << r.strums << ' ' << r.others << ' ' << r.misses << ' '
      << r.middle << ' ' << r.spread;
  for (int g : r.grades) out << ' ' << g;
  out << ' ' << r.score << ' ' << r.audio << ' ' << r.video;
  for (int b : r.bins) out << ' ' << b;
  out << '\n';
}

bool Read(const std::string& line, Report& r) {
  std::istringstream in(line);
  int version = 0;
  in >> version >> r.at >> r.song >> r.player >> r.strums >> r.others >> r.misses >> r.middle >> r.spread;
  for (int& g : r.grades) in >> g;
  in >> r.score >> r.audio >> r.video;
  for (int& b : r.bins) in >> b;
  return in && version == 1;
}

void Seen(Open& o, int head) {
  if (o.first_head < 0) o.first_head = head;
  o.last_head = std::max(o.last_head, head);
}

Report Made(int player, Open& o) {
  Report r;
  r.at = int64_t(std::time(nullptr));
  r.song = g_song;
  r.player = player;
  r.others = o.others;
  r.misses = o.misses;
  r.audio = g_audio;
  r.video = g_video;
  std::sort(o.late.begin(), o.late.end());
  const size_t n = o.late.size();
  r.strums = int(n);
  const auto at = [&](double part) { return double(o.late[size_t(std::lround(part * double(n - 1)))]); };
  r.middle = int(std::lround(at(0.5)));
  r.spread = int(std::lround((at(0.84) - at(0.16)) / 2));
  for (float ms : o.late) {
    const double off = std::abs(double(ms));
    ++r.grades[off <= kPerfect ? 0 : off <= kGreat ? 1 : off <= kGood ? 2 : 3];
    ++r.bins[size_t(std::clamp(int(std::floor(ms / kBinMs)) + kBins / 2, 0, kBins - 1))];
  }
  const double points = r.grades[0] + r.grades[1] * 0.75 + r.grades[2] * 0.5 + r.grades[3] * 0.25;
  r.score = int(std::lround(1e6 * points / double(r.strums + r.misses)));
  return r;
}

void Close() {
  bool added = false;
  for (int i = 0; i < kPlayers; ++i) {
    Open& o = g_open[size_t(i)];
    if (g_song && o.late.size() >= kFewest) {
      const Report r = Made(i + 1, o);
      g_reports.push_back(r);
      added = true;
      if (!g_file.empty()) {
        std::ofstream out(g_file, std::ios::app);
        Write(out, r);
        if (!out && g_log) g_log("[timing] " + g_file.string() + " cannot be written");
      }
      if (g_log) {
        std::ostringstream s;
        s << "[timing] player " << r.player << ": " << r.strums << " strummed notes, middle " << r.middle << " ms, spread "
          << r.spread << " ms, " << r.others << " hammer-ons and taps, " << r.misses << " missed (by the notes' numbers "
          << o.last_head - o.first_head + 1 - r.strums - r.others << "), score " << r.score << ", lag audio " << r.audio
          << " video " << r.video;
        g_log(s.str());
      }
    } else if (g_song && g_log && (!o.late.empty() || o.others || o.misses)) {
      g_log("[timing] player " + std::to_string(i + 1) + ": not kept, only " + std::to_string(o.late.size()) +
            " strummed notes (" + std::to_string(o.others) + " others, " + std::to_string(o.misses) + " missed)");
    }
    o = {};
  }
  if (added && g_reports.size() > kKeep) g_reports.erase(g_reports.begin(), g_reports.end() - ptrdiff_t(kKeep));
}

// Both lags moved by the same amount: the audio lag moves the judging and the drawing (gem_scroller: input_offset and
// gem_offset less the audio lag), the video lag moves the drawing back. So the song looks and sounds as before, and the
// hits are judged that much earlier, whether the player follows the notes or the music.
std::string Advice() {
  if (g_reports.empty()) return "{\"state\":\"few\",\"songs\":0,\"notes\":0}";
  const Report& last = g_reports.back();
  int songs = 0, notes = 0, low = 1000, high = -1000;
  double sum = 0;
  for (auto r = g_reports.rbegin(); r != g_reports.rend() && songs < 5; ++r) {
    if (r->player != last.player) continue;
    if (r->audio != last.audio || r->video != last.video) break;  // set since then
    ++songs;
    notes += r->strums;
    sum += double(r->middle) * r->strums;
    low = std::min(low, r->middle);
    high = std::max(high, r->middle);
  }
  const int shift = int(std::lround(sum / notes));
  const char* state = songs < 2 || notes < 150 ? "few" : high - low > 25 ? "mixed" : std::abs(shift) <= 5 ? "good" : "change";
  std::ostringstream s;
  s << "{\"state\":\"" << state << "\",\"songs\":" << songs << ",\"notes\":" << notes << ",\"shift\":" << shift;
  if (last.audio != kNoLag && last.video != kNoLag) {
    s << ",\"audio\":" << last.audio << ",\"video\":" << last.video
      << ",\"to_audio\":" << std::clamp(last.audio + shift, -1000, 1000)
      << ",\"to_video\":" << std::clamp(last.video + shift, -1000, 1000);
  }
  s << '}';
  return s.str();
}

}  // namespace

void Start(const std::filesystem::path& file, void (*log)(const std::string&)) {
  std::lock_guard lock(g_mutex);
  g_file = file;
  g_log = log;
  g_reports.clear();
  size_t lines = 0;
  {
    std::ifstream in(file);
    for (std::string line; std::getline(in, line); ++lines) {
      if (Report r; Read(line, r)) g_reports.push_back(r);
    }
  }
  if (g_reports.size() > kKeep) g_reports.erase(g_reports.begin(), g_reports.end() - ptrdiff_t(kKeep));
  if (lines <= 2 * kKeep) return;
  // Written new beside it, then put in its place.
  std::filesystem::path part = file;
  part += ".part";
  bool ok = false;
  {
    std::ofstream out(part, std::ios::trunc);
    for (const Report& r : g_reports) Write(out, r);
    ok = bool(out.flush());
  }
  std::error_code ec;
  if (ok) std::filesystem::rename(part, file, ec);
}

void Begin(uint32_t song) {
  std::lock_guard lock(g_mutex);
  Close();
  g_song = song;
  g_audio = g_video = kNoLag;
}

void Lags(int audio, int video) {
  std::lock_guard lock(g_mutex);
  const bool known = std::abs(audio) <= 1000 && std::abs(video) <= 1000;
  g_audio = known ? audio : kNoLag;
  g_video = known ? video : kNoLag;
}

void Hit(int player, bool strummed, double late_ms, int head) {
  if (player < 1 || player > kPlayers || !(std::abs(late_ms) < 500)) return;
  std::lock_guard lock(g_mutex);
  if (!g_song) return;
  Open& o = g_open[size_t(player - 1)];
  Seen(o, head);
  if (strummed) o.late.push_back(float(late_ms));
  else ++o.others;
}

void Miss(int player, int head) {
  if (player < 1 || player > kPlayers) return;
  std::lock_guard lock(g_mutex);
  if (!g_song) return;
  Open& o = g_open[size_t(player - 1)];
  Seen(o, head);
  ++o.misses;
}

void End() {
  std::lock_guard lock(g_mutex);
  Close();
}

Totals Notes() {
  std::lock_guard lock(g_mutex);
  Totals t;
  for (const Report& r : g_reports) {
    ++t.songs;
    t.hit += r.strums + r.others;
    t.missed += r.misses;
  }
  return t;
}

std::string Json() {
  std::lock_guard lock(g_mutex);
  std::ostringstream s;
  s << "{\"songs\":[";
  int count = 0;
  for (auto r = g_reports.rbegin(); r != g_reports.rend() && count < 60; ++r, ++count) {
    s << (count ? "," : "") << "{\"at\":" << r->at << ",\"song\":" << r->song << ",\"player\":" << r->player
      << ",\"strums\":" << r->strums << ",\"others\":" << r->others << ",\"misses\":" << r->misses << ",\"middle\":" << r->middle
      << ",\"spread\":" << r->spread << ",\"score\":" << r->score << ",\"grades\":[";
    for (size_t i = 0; i < r->grades.size(); ++i) s << (i ? "," : "") << r->grades[i];
    s << "],\"bins\":[";
    for (size_t i = 0; i < r->bins.size(); ++i) s << (i ? "," : "") << r->bins[i];
    s << "]}";
  }
  s << "],\"advice\":" << Advice() << '}';
  return s.str();
}

}  // namespace ghwor::timing_report
