#include "song_manager.h"

#ifndef _WIN32

#include <functional>
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <fstream>
#include <iterator>
#include <mutex>
#include <set>
#include <system_error>
#include <thread>
#include <vector>

#include "safe_file.h"
#include "song_import.h"

namespace ghwor::song_manager {
namespace {

namespace fs = std::filesystem;

constexpr const char* kHost = "files.enchor.us";  // the only host that is ever asked
constexpr uint64_t kMaxFile = uint64_t(400) << 20;
constexpr uint64_t kKeepFree = uint64_t(1) << 30;  // left free on the drive
constexpr size_t kMaxJobs = 200;

struct Job {
  std::string md5;   // empty: a file of the phone
  std::string title;
  fs::path file;     // under `songs` once it is there
  enum State { kWaiting, kLoading, kConverting, kDone, kFailed } state = kWaiting;
  int percent = 0;
  bool taken = false;  // in the scan that runs now
  std::string error;
};

fs::path g_songs, g_library;
void (*g_log)(const std::string&) = nullptr;
std::atomic<bool> g_playing{false};

std::mutex g_mutex;  // all below
std::condition_variable g_changed;
std::deque<Job> g_jobs;
song_import::Library g_have;
std::set<std::string> g_at_start;  // the ids that the running game has
std::set<std::string> g_added;     // those of them that it got after its start: not in its own song list
bool (*g_converted)() = nullptr;
bool g_live = false;  // whether the running game takes new songs
std::set<std::string> g_removed;   // marked: taken out at the next start
std::string g_scan_error;

void Log(const std::string& text) {
  if (g_log) g_log(text);
}

std::string Text(const fs::path& p) {
  const std::u8string s = p.generic_u8string();
  return {s.begin(), s.end()};
}

void AppendJson(std::string& out, std::string_view s) {
  out += '"';
  for (const char c : s) {
    if (c == '"' || c == '\\') {
      out += '\\';
      out += c;
    } else if (static_cast<unsigned char>(c) < 0x20) {
      char code[8];
      std::snprintf(code, sizeof(code), "\\u%04x", c);
      out += code;
    } else {
      out += c;
    }
  }
  out += '"';
}

fs::path MarksFile(const fs::path& library) { return library / "phone-remove.txt"; }

std::set<std::string> ReadMarks(const fs::path& library) {
  std::set<std::string> ids;
  std::ifstream in(MarksFile(library));
  for (std::string line; std::getline(in, line);) {
    if (!line.empty()) ids.insert(line);
  }
  return ids;
}

// The playlists made on the page: a line each, "<name>\t<song>,<song>,..." with the songs' checksums.
fs::path PlaylistsFile(const fs::path& library) { return library / "phone-playlists.txt"; }
std::string g_playlists;
uint32_t g_playlists_edit = 1;  // counts the changes: a phone that saw an older list does not write over a newer one

bool GoodPlaylists(std::string_view text) {
  if (text.empty()) return true;
  if (text.back() != '\n') return false;
  while (!text.empty()) {
    const size_t end = text.find('\n'), tab = text.find('\t');
    if (tab == std::string_view::npos || tab == 0 || tab > end || tab > 200) return false;
    if (text.substr(tab + 1, end - tab - 1).find_first_not_of("0123456789,") != std::string_view::npos) return false;
    for (const char c : text.substr(0, tab)) {
      if (static_cast<unsigned char>(c) < 0x20) return false;
    }
    text.remove_prefix(end + 1);
  }
  return true;
}

std::string PlaylistsJson() {
  std::string out = "{\"edit\":" + std::to_string(g_playlists_edit) + ",\"playlists\":[";
  std::string_view text = g_playlists;
  for (bool first = true; !text.empty(); first = false) {
    const size_t end = text.find('\n'), tab = text.find('\t');
    if (!first) out += ',';
    out += "{\"name\":";
    AppendJson(out, text.substr(0, tab));
    out += ",\"ids\":[";
    std::string_view ids = text.substr(tab + 1, end - tab - 1);
    for (bool one = true; !ids.empty();) {
      const size_t comma = std::min(ids.find(','), ids.size());
      if (comma && comma <= 10) {
        if (!one) out += ',';
        one = false;
        out += std::to_string(std::strtoull(std::string(ids.substr(0, comma)).c_str(), nullptr, 10));
      }
      ids.remove_prefix(std::min(comma + 1, ids.size()));
    }
    out += "]}";
    text.remove_prefix(end + 1);
  }
  return out + "]}";
}

bool WriteMarks(const fs::path& library, const std::set<std::string>& ids) {
  std::string text;
  for (const std::string& id : ids) text += id + '\n';
  return safe_file::Replace(MarksFile(library), text, false).empty();
}

// Whether `p` is a file or folder inside `folder`, not the folder itself.
bool Inside(const fs::path& p, const fs::path& folder) {
  const fs::path rest = p.lexically_normal().lexically_relative(folder.lexically_normal());
  return !rest.empty() && rest != "." && *rest.begin() != "..";
}

// A name that is free in `folder`.
fs::path Free(const fs::path& folder, const fs::path& name) {
  std::error_code ec;
  fs::path to = folder / name;
  for (int i = 2; fs::exists(to, ec) && i < 1000; ++i) {
    to = folder / (Text(name.stem()) + " (" + std::to_string(i) + ")" + Text(name.extension()));
  }
  return to;
}

// A name for a file: letters, digits and a few signs, the other bytes as they are when they are UTF-8.
std::string FileName(std::string_view title) {
  std::string out;
  for (const char c : title) {
    if (static_cast<unsigned char>(c) >= 0x80) continue;
    out += std::isalnum(static_cast<unsigned char>(c)) || std::strchr(" -_()", c) ? c : '_';
    if (out.size() >= 80) break;
  }
  while (!out.empty() && (out.back() == ' ' || out.back() == '.')) out.pop_back();
  while (!out.empty() && out.front() == ' ') out.erase(0, 1);
  return out.empty() ? "song" : out;
}

struct Failure {
  std::string text;
};

// The address from a name server, asked directly: for a console whose own resolver is not there for a title.
bool AskNameServer(const char* server, in_addr& out) {
  const int fd = socket(AF_INET, SOCK_DGRAM, 0);
  if (fd < 0) return false;
  timeval wait{2, 0};
  setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &wait, sizeof(wait));
  sockaddr_in to{};
  to.sin_family = AF_INET;
  to.sin_port = htons(53);
  inet_pton(AF_INET, server, &to.sin_addr);
  const uint16_t id = uint16_t(std::chrono::steady_clock::now().time_since_epoch().count() ^ 0x5a17);
  std::string q{char(id >> 8), char(id & 0xff), 1, 0, 0, 1, 0, 0, 0, 0, 0, 0};
  for (std::string_view rest = kHost; !rest.empty();) {
    const size_t dot = rest.find('.');
    const std::string_view label = rest.substr(0, dot);
    q += char(label.size());
    q += label;
    rest = dot == std::string_view::npos ? std::string_view() : rest.substr(dot + 1);
  }
  q += std::string{0, 0, 1, 0, 1};
  bool found = false;
  unsigned char a[1024];
  if (connect(fd, reinterpret_cast<sockaddr*>(&to), sizeof(to)) == 0 && send(fd, q.data(), q.size(), 0) == ssize_t(q.size())) {
    const ssize_t n = recv(fd, a, sizeof(a), 0);
    if (n > ssize_t(q.size()) && a[0] == (id >> 8) && a[1] == (id & 0xff)) {
      size_t at = q.size();
      for (int i = (a[6] << 8) | a[7]; i > 0 && !found; --i) {
        while (at < size_t(n) && a[at] && (a[at] & 0xc0) != 0xc0) at += size_t(a[at]) + 1;
        if (at >= size_t(n)) break;
        at += a[at] ? 2 : 1;
        if (at + 10 > size_t(n)) break;
        const int type = (a[at] << 8) | a[at + 1], size = (a[at + 8] << 8) | a[at + 9];
        at += 10;
        if (at + size_t(size) > size_t(n)) break;
        if (type == 1 && size == 4) {
          std::memcpy(&out, a + at, 4);
          found = true;
        }
        at += size_t(size);
      }
    }
  }
  close(fd);
  return found;
}

in_addr Resolve() {
  addrinfo hints{}, *list = nullptr;
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;
  in_addr out{};
  if (getaddrinfo(kHost, nullptr, &hints, &list) == 0 && list) {
    out = reinterpret_cast<sockaddr_in*>(list->ai_addr)->sin_addr;
    freeaddrinfo(list);
    return out;
  }
  if (AskNameServer("127.0.0.1", out)) return out;  // the console's own (nanoDNS)
  throw Failure{"the address of files.enchor.us was not found"};
}

struct Socket {
  int fd = -1;
  ~Socket() {
    if (fd >= 0) close(fd);
  }
};

// Plain HTTP: the console has no TLS library here. The file is only ever read as a chart, never run.
void Download(const std::string& md5, const fs::path& to, const std::function<void(int)>& percent) {
  Socket s;
  s.fd = socket(AF_INET, SOCK_STREAM, 0);
  if (s.fd < 0) throw Failure{std::string("no socket: ") + std::strerror(errno)};
  timeval wait{20, 0};
  setsockopt(s.fd, SOL_SOCKET, SO_RCVTIMEO, &wait, sizeof(wait));
  setsockopt(s.fd, SOL_SOCKET, SO_SNDTIMEO, &wait, sizeof(wait));
#ifdef SO_NOSIGPIPE
  const int on = 1;
  setsockopt(s.fd, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof(on));
#endif
  sockaddr_in address{};
  address.sin_family = AF_INET;
  address.sin_port = htons(80);
  address.sin_addr = Resolve();
  if (connect(s.fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
    throw Failure{std::string("no connection: ") + std::strerror(errno)};
  }
  const std::string ask = "GET /" + md5 + ".sng HTTP/1.1\r\nHost: " + kHost +
                          "\r\nUser-Agent: song-manager/1.0\r\nAccept: */*\r\nConnection: close\r\n\r\n";
#ifdef MSG_NOSIGNAL
  const int flags = MSG_NOSIGNAL;
#else
  const int flags = 0;
#endif
  if (send(s.fd, ask.data(), ask.size(), flags) != ssize_t(ask.size())) throw Failure{"the request was not sent"};
  std::vector<char> buffer(256 * 1024);
  std::string head;
  size_t end = std::string::npos;
  while ((end = head.find("\r\n\r\n")) == std::string::npos) {
    const ssize_t n = recv(s.fd, buffer.data(), 4096, 0);
    if (n <= 0 || head.size() > 32768) throw Failure{"no answer from the service"};
    head.append(buffer.data(), size_t(n));
  }
  std::string body = head.substr(end + 4);
  head.resize(end);
  if (head.size() < 12 || head.compare(9, 3, "200") != 0) {
    throw Failure{head.size() >= 12 && head.compare(9, 3, "404") == 0 ? "the service does not have this file"
                                                                       : "the service answered " + head.substr(9, 3)};
  }
  std::transform(head.begin(), head.end(), head.begin(), [](unsigned char c) { return char(std::tolower(c)); });
  const size_t length = head.find("\r\ncontent-length:");
  if (length == std::string::npos) throw Failure{"the service did not give the file's size"};
  const uint64_t size = std::strtoull(head.c_str() + length + 17, nullptr, 10);
  if (size < 32) throw Failure{"the file is empty"};
  if (size > kMaxFile) throw Failure{"the file is larger than 400 MB"};
  std::error_code ec;
  const fs::space_info space = fs::space(to.parent_path(), ec);
  if (!ec && space.available != uintmax_t(-1) && space.available < size + kKeepFree) throw Failure{"the drive is almost full"};
  std::ofstream out(to, std::ios::binary | std::ios::trunc);
  uint64_t done = std::min<uint64_t>(body.size(), size);
  out.write(body.data(), std::streamsize(done));
  while (done < size) {
    const ssize_t n = recv(s.fd, buffer.data(), size_t(std::min<uint64_t>(buffer.size(), size - done)), 0);
    if (n <= 0) throw Failure{"the connection ended early"};
    out.write(buffer.data(), n);
    if (!out) throw Failure{"the file cannot be written"};
    done += uint64_t(n);
    percent(int(done * 100 / size));
  }
  out.close();
  if (!out) throw Failure{"the file cannot be written"};
}

bool IsSng(const fs::path& file) {
  char magic[6] = {};
  std::ifstream in(file, std::ios::binary);
  return in.read(magic, 6) && std::memcmp(magic, "SNGPKG", 6) == 0;
}

// The first job in `state`, and its place. With g_mutex held.
Job* First(Job::State state) {
  const auto it = std::find_if(g_jobs.begin(), g_jobs.end(), [&](const Job& j) { return j.state == state; });
  return it == g_jobs.end() ? nullptr : &*it;
}

// The library as it was before the page's first change of it, kept beside it.
void Backup(const fs::path& library) {
  std::error_code ec;
  fs::copy_file(library / "library.txt", library / "library.txt.bak-before-phone", fs::copy_options::skip_existing, ec);
}

// Every job whose file is there: converted, then each one's result.
void Convert() {
  std::vector<fs::path> chosen;
  {
    std::lock_guard lock(g_mutex);
    for (Job& j : g_jobs) {
      if (j.state == Job::kConverting) j.taken = true, chosen.push_back(j.file);
    }
  }
  Log("[songs] converting " + std::to_string(chosen.size()) + " new songs");
  for (const fs::path& p : chosen) {  // what the console answers for each: a song it cannot see is not converted
    std::error_code status, link, size;
    (void)fs::status(p, status);
    (void)fs::symlink_status(p, link);
    const auto bytes = fs::file_size(p, size);
    std::error_code list;
    int seen = 0;
    bool there = false;
    for (fs::directory_iterator it(p.parent_path(), list), end; !list && it != end; it.increment(list)) {
      ++seen;
      there |= it->path().filename() == p.filename();
    }
    Log("[songs] " + Text(p.filename()) + ": " + (size ? "no size" : std::to_string(bytes) + " bytes") + ", stat " +
        std::to_string(status.value()) + ", lstat " + std::to_string(link.value()) + ", folder " +
        std::to_string(list.value()) + " with " + std::to_string(seen) + " files, " + (there ? "listed" : "not listed"));
  }
  Backup(g_library);
  song_import::Result r;
  try {
    r = song_import::Scan(g_songs, g_library, chosen);
  } catch (const std::exception& e) {
    r.error = e.what();
  }
  song_import::Library have = song_import::Read(g_library);
  const bool live = r.ok && g_converted && g_converted();
  std::lock_guard lock(g_mutex);
  g_live = live;
  g_have = std::move(have);
  g_scan_error = r.ok ? "" : r.error.empty() ? "the songs could not be converted" : r.error;
  for (Job& j : g_jobs) {
    if (j.state != Job::kConverting || !j.taken) continue;  // one that came meanwhile: the next time
    const std::string key = Text(j.file.lexically_normal());
    const auto is = [&](const auto& s) { return Text(s.folder.lexically_normal()) == key; };
    if (std::any_of(g_have.songs.begin(), g_have.songs.end(), is)) {
      j.state = Job::kDone;
      continue;
    }
    j.state = Job::kFailed;
    const auto out = std::find_if(g_have.left_out.begin(), g_have.left_out.end(), is);
    j.error = out != g_have.left_out.end() ? out->why : !g_scan_error.empty() ? g_scan_error : "the chart could not be converted";
  }
  Log("[songs] " + std::to_string(g_have.songs.size()) + " songs, " + std::to_string(r.converted) + " converted, " +
      std::to_string(g_have.left_out.size()) + " left out" + (g_scan_error.empty() ? "" : ": " + g_scan_error));
}

void Work() {
  for (;;) {
    Job job;
    {
      std::unique_lock lock(g_mutex);
      g_changed.wait_for(lock, std::chrono::seconds(2),
                         [] { return First(Job::kWaiting) || (First(Job::kConverting) && !g_playing); });
      Job* next = First(Job::kWaiting);
      if (!next) {
        const bool convert = First(Job::kConverting) && !g_playing;
        lock.unlock();
        if (convert) Convert();
        continue;
      }
      next->state = Job::kLoading;
      job = *next;
    }
    std::string error;
    fs::path file;
    const fs::path part = UploadFolder() / (job.md5 + ".part");
    std::error_code ec;
    try {
      Download(job.md5, part, [&](int percent) {
        std::lock_guard lock(g_mutex);
        for (Job& j : g_jobs) {
          if (j.md5 == job.md5) j.percent = percent;
        }
      });
      if (!IsSng(part)) throw Failure{"the file is not a chart"};
      const fs::path folder = g_songs / "Downloads";
      fs::create_directories(folder, ec);
      file = Free(folder, FileName(job.title) + ".sng");
      fs::rename(part, file, ec);
      if (ec) throw Failure{"the file cannot be moved: " + ec.message()};
    } catch (const Failure& f) {
      error = f.text;
    }
    if (!error.empty()) fs::remove(part, ec);  // our own unfinished file
    Log("[songs] download " + job.md5 + (error.empty() ? " done" : ": " + error));
    std::lock_guard lock(g_mutex);
    for (Job& j : g_jobs) {
      if (j.md5 != job.md5 || j.state != Job::kLoading) continue;
      j.state = error.empty() ? Job::kConverting : Job::kFailed;
      j.error = error;
      j.file = file;
    }
  }
}

Reply Bad(int status, const char* code) { return {status, std::string("{\"error\":\"") + code + "\"}"}; }

std::string LibraryJson() {
  static constexpr const char* kStates[] = {"waiting", "loading", "converting", "done", "failed"};
  std::lock_guard lock(g_mutex);
  std::string out = "{\"songs\":[";
  bool restart = !g_removed.empty(), first = true;
  for (const song_import::Song& s : g_have.songs) {
    const bool fresh = !g_at_start.count(s.id);
    restart = restart || (fresh && !g_live);
    if (!first) out += ',';
    first = false;
    out += "{\"id\":";
    AppendJson(out, s.id);
    for (const auto& [key, value] : {std::pair<const char*, const std::string&>{"title", s.title}, {"artist", s.artist},
                                     {"album", s.album}, {"charter", s.charter}, {"genre", s.genre}, {"year", s.year}}) {
      out += std::string(",\"") + key + "\":";
      AppendJson(out, value);
    }
    out += ",\"length\":" + std::to_string(s.duration) + ",\"levels\":[";
    for (int i = 0; i < 4; ++i) out += (i ? "," : "") + std::to_string(s.levels[i]);
    out += "],\"new\":" + std::string(fresh ? "true" : "false") + ",\"late\":" + (g_added.count(s.id) ? "true" : "false") + ",\"removed\":" + (g_removed.count(s.id) ? "true" : "false") + "}";
  }
  out += "],\"left_out\":[";
  for (size_t i = 0; i < g_have.left_out.size(); ++i) {
    const song_import::LeftOut& l = g_have.left_out[i];
    out += i ? ",{\"name\":" : "{\"name\":";
    AppendJson(out, l.title.empty() ? Text(l.folder.filename()) : l.title);
    out += ",\"why\":";
    AppendJson(out, l.why);
    out += "}";
  }
  out += "],\"jobs\":[";
  for (size_t i = 0; i < g_jobs.size(); ++i) {
    const Job& j = g_jobs[i];
    out += i ? ",{\"md5\":" : "{\"md5\":";
    AppendJson(out, j.md5);
    out += ",\"title\":";
    AppendJson(out, j.title);
    out += std::string(",\"state\":\"") + kStates[j.state] + "\",\"percent\":" + std::to_string(j.percent) + ",\"error\":";
    AppendJson(out, j.error);
    out += "}";
  }
  out += "],\"playing\":" + std::string(g_playing ? "true" : "false") + ",\"live\":" + (g_live ? "true" : "false") +
         ",\"restart\":" + (restart ? "true" : "false");
  std::error_code ec;
  const fs::space_info space = fs::space(g_songs, ec);
  out += ",\"free\":" + std::to_string(ec ? 0 : space.available / (1 << 20)) + "}";
  return out;
}

}  // namespace

fs::path UploadFolder() { return g_library / "incoming"; }

int ApplyRemovals(const fs::path& songs, const fs::path& library) {
  const std::set<std::string> marks = ReadMarks(library);
  if (marks.empty()) return 0;
  std::vector<fs::path> moved;
  std::error_code ec;
  const fs::path away = songs.parent_path() / (Text(songs.filename()) + "-removed");
  fs::create_directories(away, ec);
  std::set<std::string> left;
  for (const song_import::Song& s : song_import::Read(library).songs) {
    if (!marks.count(s.id) || !Inside(s.folder, songs)) continue;
    fs::rename(s.folder, Free(away, s.folder.filename()), ec);
    if (ec) left.insert(s.id);
    else moved.push_back(s.folder);
  }
  if (!moved.empty()) {
    Backup(library);
    try {
      song_import::Scan(songs, library, moved);
    } catch (const std::exception&) {
    }
  }
  WriteMarks(library, left);
  return int(moved.size());
}

void Added(const std::vector<std::string>& ids) {
  std::lock_guard lock(g_mutex);
  g_at_start.insert(ids.begin(), ids.end());
  g_added.insert(ids.begin(), ids.end());
}

void Start(const fs::path& songs, const fs::path& library, void (*log)(const std::string&), bool (*converted)()) {
  g_songs = songs;
  g_library = library;
  g_log = log;
  g_converted = converted;
  std::error_code ec;
  fs::create_directories(songs, ec);
  fs::create_directories(UploadFolder(), ec);
  song_import::Library have = song_import::Read(library);
  {
    std::lock_guard lock(g_mutex);
    g_have = std::move(have);
    for (const song_import::Song& s : g_have.songs) g_at_start.insert(s.id);
    g_removed = ReadMarks(library);
    if (std::optional<std::string> text = safe_file::Read(PlaylistsFile(library)); text && GoodPlaylists(*text)) {
      g_playlists = std::move(*text);
    }
    // Downloads that the game was closed on before it converted them.
    const auto known = [](const auto& list, const fs::path& p) {
      return std::any_of(list.begin(), list.end(), [&](const auto& s) { return s.folder.lexically_normal() == p.lexically_normal(); });
    };
    for (const auto& entry : fs::directory_iterator(songs / "Downloads", ec)) {
      if (entry.path().extension() != ".sng" || known(g_have.songs, entry.path()) || known(g_have.left_out, entry.path())) continue;
      Job job;
      job.title = Text(entry.path().stem());
      job.file = entry.path();
      job.state = Job::kConverting;
      job.percent = 100;
      g_jobs.push_back(std::move(job));
    }
  }
  std::thread(Work).detach();
}

void SetPlaying(bool playing) {
  g_playing = playing;
  g_changed.notify_all();
}

Reply Handle(std::string_view method, std::string_view path, const std::string& body) {
  if (method == "GET" && path == "/library") return {200, LibraryJson()};
  if (method == "GET" && path == "/playlists") {
    std::lock_guard lock(g_mutex);
    return {200, PlaylistsJson()};
  }
  if (method != "POST") return Bad(404, "page");
  const auto after = [&](std::string_view start) {
    return path.substr(0, start.size()) == start ? std::string(path.substr(start.size())) : std::string();
  };
  if (const std::string md5 = after("/get/"); !md5.empty()) {
    if (md5.size() != 32 || md5.find_first_not_of("0123456789abcdef") != std::string::npos) return Bad(400, "song");
    std::lock_guard lock(g_mutex);
    for (Job& j : g_jobs) {
      if (j.md5 != md5) continue;
      if (j.state != Job::kFailed) return Bad(409, "there");
      j.state = Job::kWaiting;
      j.percent = 0;
      j.error.clear();
      g_changed.notify_all();
      return {200, "{\"ok\":true}"};
    }
    if (g_jobs.size() >= kMaxJobs) return Bad(413, "limit");
    Job job;
    job.md5 = md5;
    job.title = body.substr(0, 200);
    g_jobs.push_back(std::move(job));
    g_changed.notify_all();
    return {200, "{\"ok\":true}"};
  }
  const std::string remove = after("/remove/"), keep = after("/keep/");
  if (!remove.empty() || !keep.empty()) {
    const std::string& id = remove.empty() ? keep : remove;
    std::lock_guard lock(g_mutex);
    const auto song = std::find_if(g_have.songs.begin(), g_have.songs.end(), [&](const auto& s) { return s.id == id; });
    if (song == g_have.songs.end()) return Bad(404, "song");
    if (!Inside(song->folder, g_songs)) return Bad(409, "elsewhere");
    std::set<std::string> marks = g_removed;
    if (remove.empty()) marks.erase(id);
    else marks.insert(id);
    if (!WriteMarks(g_library, marks)) return Bad(500, "file");
    g_removed = std::move(marks);
    return {200, "{\"ok\":true}"};
  }
  if (const std::string edit = after("/playlists/"); !edit.empty()) {
    if (!GoodPlaylists(body)) return Bad(400, "playlists");
    std::lock_guard lock(g_mutex);
    if (edit != std::to_string(g_playlists_edit)) return Bad(409, "changed");
    if (const std::string error = safe_file::Replace(PlaylistsFile(g_library), body, true); !error.empty()) {
      Log("[songs] the playlists are not saved: " + error);
      return Bad(500, "file");
    }
    g_playlists = body;
    return {200, "{\"edit\":" + std::to_string(++g_playlists_edit) + "}"};
  }
  if (path == "/clear") {
    std::lock_guard lock(g_mutex);
    std::erase_if(g_jobs, [](const Job& j) { return j.state == Job::kDone || j.state == Job::kFailed; });
    return {200, "{\"ok\":true}"};
  }
  return Bad(404, "page");
}

void Received(const fs::path& file, const std::string& name) {
  Job job;
  const fs::path stem = fs::path(name).stem();
  job.title = Text(stem);
  std::error_code ec;
  if (!IsSng(file)) {
    job.state = Job::kFailed;
    job.error = "the file is not a .sng chart";
    fs::remove(file, ec);  // the phone still has it
  } else {
    const fs::path folder = g_songs / "Downloads";
    fs::create_directories(folder, ec);
    job.file = Free(folder, FileName(job.title) + ".sng");
    fs::rename(file, job.file, ec);
    job.state = ec ? Job::kFailed : Job::kConverting;
    if (ec) job.error = "the file cannot be moved: " + ec.message();
    job.percent = 100;
  }
  Log("[songs] a file from the phone: " + (job.error.empty() ? "in the songs folder" : job.error));
  std::lock_guard lock(g_mutex);
  // Room: the oldest that is over. One still at work would be forgotten, so the list grows by this one instead.
  if (g_jobs.size() >= kMaxJobs) {
    const auto over = std::find_if(g_jobs.begin(), g_jobs.end(), [](const Job& j) { return j.state == Job::kDone || j.state == Job::kFailed; });
    if (over != g_jobs.end()) g_jobs.erase(over);
  }
  g_jobs.push_back(std::move(job));
  g_changed.notify_all();
}

}  // namespace ghwor::song_manager

#else

namespace ghwor::song_manager {
int ApplyRemovals(const std::filesystem::path&, const std::filesystem::path&) { return 0; }
void Start(const std::filesystem::path&, const std::filesystem::path&, void (*)(const std::string&), bool (*)()) {}
void Added(const std::vector<std::string>&) {}
void SetPlaying(bool) {}
Reply Handle(std::string_view, std::string_view, const std::string&) { return {404, "{}"}; }
std::filesystem::path UploadFolder() { return {}; }
void Received(const std::filesystem::path&, const std::string&) {}
}  // namespace ghwor::song_manager

#endif
