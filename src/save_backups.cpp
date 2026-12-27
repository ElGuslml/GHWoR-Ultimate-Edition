#include "save_backups.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <iterator>
#include <mutex>
#include <optional>
#include <system_error>

#include "safe_file.h"

namespace fs = std::filesystem;

namespace ghwor::save_backups {

std::function<void()> step;

namespace {

constexpr std::string_view kTitle = "41560883";
constexpr uintmax_t kMost = 256u << 20;  // more is not a save: no backup rather than a full drive

std::mutex g_mutex;     // the page's thread and the start's
std::string g_started;  // the contents of the saves that this start began with

void Step() {
  if (step) step();
}

fs::path Folder(const fs::path& user) { return user / "save-backups"; }
fs::path Wish(const fs::path& user) { return Folder(user) / "restore.txt"; }
fs::path Ready(const fs::path& user) { return Folder(user) / "restore-ready"; }  // complete, to be put in place
fs::path Old(const fs::path& user) { return Folder(user) / "restore-old"; }      // what it replaces, until it is done

// YYYY-MM-DD_HHMMSS, with a letter after it for a second one in the same second. Also what keeps a page's request, and
// the removal of old backups, inside the folder.
bool IsName(std::string_view s) {
  if (s.size() != 17 && s.size() != 18) return false;
  for (size_t i = 0; i < s.size(); ++i) {
    const char c = s[i];
    const bool ok = i == 4 || i == 7 ? c == '-' : i == 10 ? c == '_' : i == 17 ? c >= 'b' && c <= 'z' : c >= '0' && c <= '9';
    if (!ok) return false;
  }
  return true;
}

// What is saved, each a folder or a file under the user folder, there or not.
std::vector<std::string> Items(const fs::path& user) {
  std::vector<std::string> out = {"clonehero/scores.txt"};
  std::error_code ec;
  for (const auto& entry : fs::directory_iterator(user, ec)) {
    const std::string name = entry.path().filename().string();
    if (name.size() != 16 || name.find_first_not_of("0123456789ABCDEF") != std::string::npos) continue;
    const std::string title = name + "/" + std::string(kTitle);
    if (!fs::is_directory(user / title, ec)) continue;
    out.push_back(title + "/00000001");
    out.push_back(title + "/Headers/00000001");
  }
  std::sort(out.begin(), out.end());
  return out;
}

std::optional<std::string> ReadAll(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return std::nullopt;
  std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
  if (in.bad()) return std::nullopt;
  return text;
}

std::string Line(const std::string& path, const std::string& bytes) {
  uint64_t hash = 0xCBF29CE484222325u;  // FNV-1a
  for (const char c : bytes) hash = (hash ^ static_cast<unsigned char>(c)) * 0x100000001B3u;
  char text[48];
  std::snprintf(text, sizeof(text), "%016llx %llu ", static_cast<unsigned long long>(hash), static_cast<unsigned long long>(bytes.size()));
  return text + path + "\n";
}

struct Files {
  std::string contents;  // a line for each file, sorted by path
  std::string error;
};

// The files under `root` that belong to the saves; copied to `to` as well when it is given.
Files Measure(const fs::path& root, const fs::path* to) {
  Files out;
  std::vector<std::string> paths;
  uintmax_t total = 0;
  std::error_code ec;
  const auto add = [&](const std::string& path) {
    total += fs::file_size(root / path, ec);
    if (ec) out.error = path + ": " + ec.message();
    paths.push_back(path);
  };
  for (const std::string& item : Items(root)) {
    const fs::file_status status = fs::status(root / item, ec);
    if (fs::is_regular_file(status)) {
      add(item);
    } else if (fs::is_directory(status)) {
      fs::recursive_directory_iterator at(root / item, ec), end;
      for (; !ec && at != end; at.increment(ec)) {
        if (at->is_regular_file()) add(fs::relative(at->path(), root).generic_string());
      }
      if (ec) out.error = item + ": " + ec.message();
    }
  }
  if (total > kMost) out.error = "the saves are too large";
  std::sort(paths.begin(), paths.end());
  for (const std::string& path : paths) {
    if (!out.error.empty()) return out;
    const std::optional<std::string> bytes = ReadAll(root / path);
    if (!bytes) {
      out.error = path + " cannot be read";
      return out;
    }
    out.contents += Line(path, *bytes);
    if (to) {
      Step();
      if (const std::string wrong = safe_file::Replace(*to / path, *bytes, false); !wrong.empty()) out.error = path + ": " + wrong;
    }
  }
  return out;
}

std::optional<Backup> ReadBackup(const fs::path& folder) {
  const std::optional<std::string> text = ReadAll(folder / "backup.txt");
  if (!text || !IsName(folder.filename().string())) return std::nullopt;
  const size_t end = text->find('\n');
  if (end == std::string::npos) return std::nullopt;
  const std::string kind = text->substr(0, end);
  if (kind != "automatic" && kind != "before restore") return std::nullopt;
  return Backup{folder.filename().string(), kind != "automatic", text->substr(end + 1), false};
}

void Prune(const fs::path& user, int keep) {
  int automatic = 0, before = 0;
  std::error_code ec;
  for (const Backup& b : List(user)) {
    if (b.before ? ++before <= 1 : ++automatic <= keep) continue;
    Step();
    // Its list first: a removal that a power cut stops leaves no half backup in the list.
    fs::remove(Folder(user) / b.name / "backup.txt", ec);
    fs::remove_all(Folder(user) / b.name, ec);
  }
}

// A backup of the saves, named after the time. It gets its name only when it is whole and reads back the same.
std::string Make(const fs::path& user, bool before, const std::string& now, std::string& name) {
  std::error_code ec;
  const fs::path making = Folder(user) / "making";
  Step();
  fs::remove_all(making, ec);
  const fs::path files = making / "files";
  const Files made = Measure(user, &files);
  if (!made.error.empty()) return made.error;
  const Files again = Measure(files, nullptr);
  if (!again.error.empty() || again.contents != made.contents) return "the copy does not read back the same";
  Step();
  if (const std::string wrong = safe_file::Replace(making / "backup.txt", (before ? "before restore\n" : "automatic\n") + made.contents, false);
      !wrong.empty()) {
    return wrong;
  }
  name = now;
  for (char letter = 'b'; fs::exists(Folder(user) / name, ec) && letter <= 'z'; ++letter) name = now + letter;
  Step();
  fs::rename(making, Folder(user) / name, ec);
  return ec ? ec.message() : "";
}

// Puts restore-ready in place, item by item. Each step can be the last before a power cut: the next start calls this
// again and it goes on from there.
std::string Finish(const fs::path& user) {
  std::error_code ec;
  const fs::path ready = Ready(user), old = Old(user);
  if (!fs::exists(ready, ec)) return "";
  std::vector<std::string> items = Items(user);
  for (const std::string& item : Items(ready)) {
    if (std::find(items.begin(), items.end(), item) == items.end()) items.push_back(item);
  }
  // The saves that this restore had: an item it did not have goes away, one that is already in place stays.
  const std::optional<std::string> contents = ReadAll(ready / "contents.txt");
  if (!contents) return "the restore's list cannot be read";
  for (const std::string& item : items) {
    const bool has = contents->find(" " + item + "/") != std::string::npos || contents->find(" " + item + "\n") != std::string::npos;
    const bool waits = fs::exists(ready / item, ec);
    if (has && !waits) continue;  // in place
    if (fs::exists(user / item, ec)) {
      Step();
      fs::remove_all(old / item, ec);
      fs::create_directories((old / item).parent_path(), ec);
      Step();
      fs::rename(user / item, old / item, ec);
      if (ec) return item + ": " + ec.message();
    }
    if (!has) continue;
    fs::create_directories((user / item).parent_path(), ec);
    Step();
    fs::rename(ready / item, user / item, ec);
    if (ec) return item + ": " + ec.message();
  }
  if (Measure(user, nullptr).contents != *contents) return "the saves are not those of the backup";
  // The saves before it are in the backup made for them.
  Step();
  fs::remove_all(old, ec);
  Step();
  fs::remove_all(ready, ec);
  return ec ? ec.message() : "";
}

std::string Restore(const fs::path& user, const std::string& name) {
  const std::optional<Backup> backup = ReadBackup(Folder(user) / name);
  if (!backup) return "there is no such backup";
  std::error_code ec;
  const fs::path getting = Folder(user) / "restore-getting";
  Step();
  fs::remove_all(getting, ec);
  const Files copied = Measure(Folder(user) / name / "files", &getting);
  if (!copied.error.empty()) return copied.error;
  if (copied.contents != backup->contents || Measure(getting, nullptr).contents != backup->contents) return "the backup is damaged";
  Step();
  if (const std::string wrong = safe_file::Replace(getting / "contents.txt", backup->contents, false); !wrong.empty()) return wrong;
  Step();
  fs::remove_all(Old(user), ec);
  Step();
  fs::rename(getting, Ready(user), ec);
  return ec ? ec.message() : Finish(user);
}

bool Has(const std::vector<Backup>& backups, const std::string& contents) {
  return std::any_of(backups.begin(), backups.end(), [&](const Backup& b) { return b.contents == contents; });
}

std::string ListJson(const fs::path& user) {
  std::string out = "{\"asked\":\"" + Asked(user) + "\",\"backups\":[";
  bool first = true;
  for (const Backup& b : List(user)) {
    out += first ? "" : ",";
    first = false;
    out += "{\"name\":\"" + b.name + "\",\"before\":" + (b.before ? "true" : "false") + ",\"current\":" + (b.current ? "true" : "false") + "}";
  }
  return out + "]}";
}

}  // namespace

std::string Now() {
  const std::time_t now = std::time(nullptr);
  char text[32] = "";
  if (const std::tm* local = std::localtime(&now)) std::strftime(text, sizeof(text), "%Y-%m-%d_%H%M%S", local);
  return text;
}

std::vector<Backup> List(const fs::path& user) {
  std::vector<Backup> out;
  std::error_code ec;
  for (const auto& entry : fs::directory_iterator(Folder(user), ec)) {
    if (std::optional<Backup> b = ReadBackup(entry.path())) {
      b->current = !b->contents.empty() && b->contents == g_started;
      out.push_back(std::move(*b));
    }
  }
  std::sort(out.begin(), out.end(), [](const Backup& a, const Backup& b) { return a.name > b.name; });
  return out;
}

std::string Asked(const fs::path& user) {
  std::string name = ReadAll(Wish(user)).value_or("");
  return IsName(name) ? name : "";
}

Outcome AtStart(const fs::path& user, int keep, const std::string& now) {
  using Did = Outcome::Did;
  std::lock_guard lock(g_mutex);
  std::error_code ec;
  if (const std::string wrong = Finish(user); !wrong.empty()) return {Did::kFailed, "a restore that was stopped cannot go on: " + wrong};
  const std::string asked = Asked(user);
  // The wish goes first: should the restore end the game, the next start does not try it again.
  if (fs::exists(Wish(user), ec)) {
    Step();
    fs::remove(Wish(user), ec);
    if (ec) return {Did::kFailed, "the request to restore cannot be taken: " + ec.message()};
  }
  Files saves = Measure(user, nullptr);
  if (!saves.error.empty()) return {Did::kFailed, saves.error};
  g_started = saves.contents;
  std::string made;
  if (!asked.empty()) {
    if (!saves.contents.empty() && !Has(List(user), saves.contents)) {
      if (const std::string wrong = Make(user, true, now, made); !wrong.empty()) {
        return {Did::kFailed, "nothing restored, the saves as they are cannot be copied: " + wrong};
      }
    }
    if (const std::string wrong = Restore(user, asked); !wrong.empty()) return {Did::kFailed, asked + " not restored: " + wrong};
    g_started = Measure(user, nullptr).contents;
    Prune(user, std::max(keep, 1));
    return {Did::kRestored, "the saves of " + asked + " are back" + (made.empty() ? "" : ", the ones before it are kept as " + made)};
  }
  if (keep <= 0 || saves.contents.empty()) return {Did::kNothing, "no backup"};
  if (Has(List(user), saves.contents)) return {Did::kUnchanged, "the saves have a backup"};
  if (now.empty() || !IsName(now)) return {Did::kFailed, "no clock"};
  if (const std::string wrong = Make(user, false, now, made); !wrong.empty()) return {Did::kFailed, wrong};
  Prune(user, keep);
  return {Did::kMade, "a backup of the saves: " + made};
}

std::pair<int, std::string> Handle(const fs::path& user, std::string_view method, std::string_view path) {
  std::lock_guard lock(g_mutex);
  if (method == "GET" && path == "/saves") return {200, ListJson(user)};
  if (method != "POST") return {404, "{\"error\":\"page\"}"};
  std::error_code ec;
  if (path == "/saves/cancel") {
    fs::remove(Wish(user), ec);
    return ec ? std::pair<int, std::string>{500, "{\"error\":\"drive\"}"} : std::pair<int, std::string>{200, "{\"ok\":true}"};
  }
  constexpr std::string_view kRestore = "/saves/restore/";
  if (path.substr(0, kRestore.size()) != kRestore) return {404, "{\"error\":\"page\"}"};
  const std::string name(path.substr(kRestore.size()));
  if (!IsName(name) || !ReadBackup(Folder(user) / name)) return {404, "{\"error\":\"backup\"}"};
  if (!safe_file::Replace(Wish(user), name, false).empty()) return {500, "{\"error\":\"drive\"}"};
  return {200, "{\"ok\":true}"};
}

}  // namespace ghwor::save_backups
