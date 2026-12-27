// save_backups: what is copied and kept, a restore, and a power cut at every single step of a backup and of a restore.
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <unistd.h>

#include "save_backups.h"

namespace fs = std::filesystem;
namespace sb = ghwor::save_backups;
using Did = sb::Outcome::Did;

static int checks = 0, failed = 0;
#define CHECK(x) (++checks, (x) ? void() : (++failed, void(std::printf("line %d: %s\n", __LINE__, #x))))

struct PowerCut {};
static const std::string kSave = "B13EBABEBABEBABE/41560883/";
using Saves = std::map<std::string, std::string>;

static void Write(const fs::path& p, const std::string& s) {
  fs::create_directories(p.parent_path());
  std::ofstream(p, std::ios::binary) << s;
}
static std::string Read(const fs::path& p) {
  std::ifstream in(p, std::ios::binary);
  std::stringstream s;
  s << in.rdbuf();
  return s.str();
}
static void Play(const fs::path& user, int n) {
  Write(user / kSave / "00000001/Progress/s000.d", std::string(200000, char('a' + n % 26)) + std::to_string(n));
  Write(user / kSave / "00000001/Progress/toc.dat", "toc" + std::to_string(n));
  Write(user / kSave / "Headers/00000001/Progress.header", "header");
  Write(user / "clonehero/scores.txt", "[song]\nscore=i:" + std::to_string(n));
}
static Saves Now(const fs::path& user) {
  Saves out;
  for (const char* top : {"B13EBABEBABEBABE", "clonehero"}) {
    if (!fs::exists(user / top)) continue;
    for (const auto& e : fs::recursive_directory_iterator(user / top)) {
      if (e.is_regular_file()) out[fs::relative(e.path(), user).string()] = Read(e.path());
    }
  }
  return out;
}
static std::string Name(int n) {
  char t[32];
  std::snprintf(t, sizeof(t), "2026-12-27_%06d", n);
  return t;
}
static int Post(const fs::path& user, const std::string& path) { return sb::Handle(user, "POST", path).first; }

int main() {
  const fs::path all = fs::temp_directory_path() / ("save-backups-test-" + std::to_string(getpid()));
  int at = 0;
  const auto fresh = [&] {
    const fs::path u = all / std::to_string(++at);
    fs::create_directories(u);
    return u;
  };

  {  // no saves, then the first
    const fs::path u = fresh();
    CHECK(sb::AtStart(u, 10, Name(1)).did == Did::kNothing);
    Play(u, 1);
    Write(u / kSave / "00000002/song.pkg", "a download");
    Write(u / "phone-pin.txt", "x");
    CHECK(sb::AtStart(u, 10, Name(2)).did == Did::kMade);
    CHECK(sb::AtStart(u, 10, Name(3)).did == Did::kUnchanged);
    CHECK(sb::List(u).size() == 1 && sb::List(u)[0].current);
    CHECK(!fs::exists(u / "save-backups" / Name(2) / "files" / kSave / "00000002"));
    CHECK(!fs::exists(u / "save-backups" / Name(2) / "files/phone-pin.txt"));
    CHECK(Read(u / "save-backups" / Name(2) / "files" / kSave / "00000001/Progress/toc.dat") == "toc1");
  }
  {  // the last ten, a restore, its undo
    const fs::path u = fresh();
    for (int i = 1; i <= 14; ++i) Play(u, i), CHECK(sb::AtStart(u, 10, Name(i)).did == Did::kMade);
    std::vector<sb::Backup> l = sb::List(u);
    CHECK(l.size() == 10 && l.front().name == Name(14) && l.back().name == Name(5));
    Play(u, 7);
    const Saves seven = Now(u);
    Play(u, 20);
    const Saves twenty = Now(u);
    CHECK(Post(u, "/saves/restore/" + Name(7)) == 200 && sb::Asked(u) == Name(7));
    CHECK(Now(u) == twenty);  // nothing until the next start
    CHECK(sb::AtStart(u, 10, Name(20)).did == Did::kRestored);
    CHECK(Now(u) == seven && sb::Asked(u).empty());
    l = sb::List(u);
    CHECK(l.size() == 11 && l.front().name == Name(20) && l.front().before && !l.front().current);
    CHECK(sb::AtStart(u, 10, Name(21)).did == Did::kUnchanged);
    CHECK(Post(u, "/saves/restore/" + Name(20)) == 200);
    CHECK(sb::AtStart(u, 10, Name(22)).did == Did::kRestored && Now(u) == twenty);
    CHECK(Post(u, "/saves/restore/" + Name(7)) == 200 && Post(u, "/saves/cancel") == 200);
    CHECK(sb::AtStart(u, 10, Name(23)).did == Did::kUnchanged && Now(u) == twenty);
    CHECK(sb::AtStart(u, 0, Name(24)).did == Did::kNothing && sb::List(u).size() == 11);
  }
  {  // two starts in one second, and a request that is not a backup's name
    const fs::path u = fresh();
    Play(u, 1), sb::AtStart(u, 10, Name(1));
    Play(u, 2), CHECK(sb::AtStart(u, 10, Name(1)).did == Did::kMade);
    CHECK(sb::List(u).size() == 2 && sb::List(u)[0].name == Name(1) + "b");
    for (const std::string bad : {"", "..", "../../x", "2026-12-27_00000", "2026-12-27_000009", "2026-12-27/000001", "making"}) {
      CHECK(Post(u, "/saves/restore/" + bad) == 404);
    }
    CHECK(sb::Asked(u).empty() && sb::Handle(u, "GET", "/saves").first == 200);
    CHECK(sb::Handle(u, "GET", "/saves/cancel").first == 404);
  }
  {  // a damaged backup is not put back
    const fs::path u = fresh();
    Play(u, 1), sb::AtStart(u, 10, Name(1));
    Play(u, 2), sb::AtStart(u, 10, Name(2));
    const Saves two = Now(u);
    Write(u / "save-backups" / Name(1) / "files" / kSave / "00000001/Progress/toc.dat", "tocX");
    Post(u, "/saves/restore/" + Name(1));
    CHECK(sb::AtStart(u, 10, Name(3)).did == Did::kFailed && Now(u) == two);
    CHECK(sb::AtStart(u, 10, Name(4)).did == Did::kUnchanged && Now(u) == two);
  }
  {  // scores that the backup did not have go away, and come back with the other one
    const fs::path u = fresh();
    Play(u, 1), fs::remove(u / "clonehero/scores.txt");
    const Saves one = Now(u);
    sb::AtStart(u, 10, Name(1)), Play(u, 2);
    const Saves two = Now(u);
    Post(u, "/saves/restore/" + Name(1));
    CHECK(sb::AtStart(u, 10, Name(2)).did == Did::kRestored && Now(u) == one);
    Post(u, "/saves/restore/" + Name(2));
    CHECK(sb::AtStart(u, 10, Name(3)).did == Did::kRestored && Now(u) == two);
  }
  // A power cut before each step in turn. After the next start the saves are whole: the old ones or the new ones.
  int cuts = 0;
  for (const bool restore : {false, true}) {
    for (int stop = 1;; ++stop) {
      const fs::path u = fresh();
      for (int i = 1; i <= 3; ++i) Play(u, i), sb::AtStart(u, 3, Name(i));
      Play(u, 1);
      const Saves one = Now(u);
      Play(u, 4);
      const Saves four = Now(u);
      if (restore) Post(u, "/saves/restore/" + Name(1));
      int n = 0;
      bool cut = false;
      sb::step = [&] {
        if (++n == stop) throw PowerCut{};
      };
      try {
        sb::AtStart(u, 3, Name(4));
      } catch (const PowerCut&) {
        cut = true;
      }
      sb::step = nullptr;
      if (!cut) {
        CHECK(Now(u) == (restore ? one : four));
        break;
      }
      ++cuts;
      CHECK(sb::AtStart(u, 3, Name(5)).did != Did::kFailed);
      const Saves after = Now(u);
      CHECK(after == four || (restore && after == one));
      // The saves of before are never lost: in place, or in a backup that can be put back.
      if (after != four) {
        bool back = false;
        for (const sb::Backup& b : sb::List(u)) {
          if (!b.before) continue;
          Post(u, "/saves/restore/" + b.name);
          back = sb::AtStart(u, 3, Name(6)).did == Did::kRestored && Now(u) == four;
        }
        CHECK(back);
      }
      for (const sb::Backup& b : sb::List(u)) CHECK(fs::exists(u / "save-backups" / b.name / "files" / kSave / "00000001/Progress/s000.d"));
      CHECK(!fs::exists(u / "save-backups/restore-ready"));
    }
  }
  fs::remove_all(all);
  std::printf("%d checks, %d power cuts, %d failed\n", checks, cuts, failed);
  return failed ? 1 : 0;
}
