#include "phone_server.h"

#ifndef _WIN32

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <mutex>
#include <string_view>
#include <thread>
#include <utility>

namespace ghwor::phone {
namespace {

constexpr size_t kMaxConnections = 16;
constexpr size_t kMaxRequest = 8192;
constexpr size_t kMaxBody = 65536;
constexpr uint64_t kMaxUpload = uint64_t(400) << 20;
constexpr int64_t kConnectionMs = 15000;  // a connection's whole life: a phone opens some that it never uses
constexpr int64_t kAskedMs = 5000;
constexpr int64_t kListMs = 1500;  // the song list counts as open this long after its last frame
constexpr int kWrongPins = 5;      // then no PIN is looked at for kLockMs
constexpr int64_t kLockMs = 60000;

int64_t Now() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

std::string g_pin;
Server::Manager g_manager;    // set before Start
std::filesystem::path g_uploads;
std::function<void(const std::filesystem::path&, const std::string&)> g_received;
uint32_t g_upload_number = 0;

struct File {
  std::string_view path;
  const char *name, *type;
  std::string bytes;
};
File g_files[] = {{"/", "index.html", "text/html; charset=utf-8", {}},
                  {"/art.jpg", "art.jpg", "image/jpeg", {}},
                  {"/display.ttf", "display.ttf", "font/ttf", {}},
                  {"/body.ttf", "body.ttf", "font/ttf", {}},
                  {"/bold.ttf", "bold.ttf", "font/ttf", {}}};

std::mutex g_mutex;  // all below
std::vector<Song> g_songs;
uint32_t g_revision = 0;
std::string g_title, g_artist;
std::vector<uint32_t> g_asked;  // asked for on the phone, not taken by the game yet
std::vector<uint32_t> g_taken;  // the rest of the playlist that the game takes now
uint32_t g_limit = 1;
bool g_running = false;  // a playlist plays: g_next can be changed
bool g_changed = false;  // changed on the phone, not taken by the game yet
std::vector<uint32_t> g_next;
uint32_t g_current = 0;  // the song playing, while g_running
uint32_t g_edit = 0;  // each change of g_next: a phone with an old one is told so
int64_t g_asked_at = 0;
int64_t g_list_at = -kListMs * 2;

std::string g_trouble;

std::mutex g_queue_mutex;  // the two below, from the first thread to the second
std::vector<int> g_queue;
size_t g_open = 0;
std::condition_variable g_queue_changed;

// The second thread only.
int g_wrong = 0;
int64_t g_locked_until = 0;

void AppendJson(std::string& out, std::string_view s) {
  out += '"';
  for (const char c : s) {
    if (c == '"' || c == '\\') {
      out += '\\';
      out += c;
    } else if (uint8_t(c) < 0x20) {
      char hex[8];
      std::snprintf(hex, sizeof(hex), "\\u%04x", unsigned(uint8_t(c)));
      out += hex;
    } else {
      out += c;
    }
  }
  out += '"';
}

std::string Reply(const char* status, const char* type, std::string_view body, bool keep = false) {
  std::string out = "HTTP/1.1 ";
  out += status;
  out += "\r\nContent-Type: ";
  out += type;
  out += "\r\nContent-Length: " + std::to_string(body.size());
  out += keep ? "\r\nCache-Control: max-age=604800" : "\r\nCache-Control: no-store";
  out += "\r\nConnection: close\r\nX-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\n"
         "Referrer-Policy: no-referrer\r\nContent-Security-Policy: default-src 'none'; style-src 'unsafe-inline'; "
         "script-src 'unsafe-inline'; connect-src 'self' https://api.enchor.us; img-src 'self' https://files.enchor.us; font-src 'self'; base-uri 'none'; form-action 'none'\r\n\r\n";
  out += body;
  return out;
}

std::string Error(const char* status, std::string_view code) {
  return Reply(status, "application/json", "{\"error\":\"" + std::string(code) + "\"}");
}

// A header's value, its name in lower case. The names in a request may have any case.
std::string_view Header(std::string_view head, std::string_view name) {
  size_t at = head.find("\r\n");
  while (at != std::string_view::npos) {
    const size_t begin = at + 2, end = head.find("\r\n", begin);
    const std::string_view line = head.substr(begin, end == std::string_view::npos ? end : end - begin);
    if (line.size() > name.size() && line[name.size()] == ':' &&
        std::equal(name.begin(), name.end(), line.begin(), [](char a, char b) { return a == (b >= 'A' && b <= 'Z' ? b + 32 : b); })) {
      std::string_view value = line.substr(name.size() + 1);
      while (!value.empty() && value.front() == ' ') value.remove_prefix(1);
      while (!value.empty() && value.back() == ' ') value.remove_suffix(1);
      return value;
    }
    at = end;
  }
  return {};
}

// The PIN right: empty. Else the answer. A page of another site cannot send this header, so it cannot use the PIN of a
// phone that has it.
std::string CheckPin(std::string_view head) {
  const int64_t now = Now();
  if (now < g_locked_until) return Error("429 Too Many Requests", "locked");
  const std::string_view given = Header(head, "x-pin");
  if (given.empty()) return Error("401 Unauthorized", "pin");
  if (given == g_pin) {
    g_wrong = 0;
    return {};
  }
  if (++g_wrong >= kWrongPins) {
    g_wrong = 0;
    g_locked_until = now + kLockMs;
  }
  return Error("401 Unauthorized", "wrong");
}

// With g_mutex held.
uint32_t TakeNext() {
  if (g_taken.empty()) return 0;
  const uint32_t id = g_taken.back();
  g_taken.pop_back();
  return id;
}

std::string StateJson() {
  std::lock_guard lock(g_mutex);
  const int64_t now = Now();
  std::string out = "{\"list\":";
  out += now - g_list_at < kListMs ? "true" : "false";
  out += ",\"asked\":";
  out += !g_asked.empty() && now - g_asked_at < kAskedMs ? "true" : "false";
  out += ",\"running\":";
  out += g_running ? "true" : "false";
  out += ",\"edit\":" + std::to_string(g_edit) + ",\"next\":[";
  for (size_t i = 0; i < g_next.size(); ++i) out += (i ? "," : "") + std::to_string(g_next[i]);
  out += "]";
  out += ",\"limit\":" + std::to_string(g_limit) + ",\"revision\":" + std::to_string(g_revision) + ",\"title\":";
  // While a next song loads, no music plays yet: its name comes from the list.
  const auto now_on = std::find_if(g_songs.begin(), g_songs.end(), [](const Song& x) { return x.id == g_current; });
  const bool named = g_title.empty() && g_running && now_on != g_songs.end();
  AppendJson(out, named ? now_on->title : g_title);
  out += ",\"artist\":";
  AppendJson(out, named ? now_on->artist : g_artist);
  out += ",\"song\":" + std::to_string(g_running ? g_current : 0);
  return out + "}";
}

std::string SongsJson() {
  std::lock_guard lock(g_mutex);
  std::string out = "{\"revision\":" + std::to_string(g_revision) + ",\"songs\":[";
  out.reserve(g_songs.size() * 140 + 64);
  for (size_t i = 0; i < g_songs.size(); ++i) {
    const Song& s = g_songs[i];
    if (i) out += ',';
    out += '[' + std::to_string(s.id) + ',';
    AppendJson(out, s.title);
    out += ',';
    AppendJson(out, s.artist);
    out += ',';
    AppendJson(out, s.album);
    out += ',';
    AppendJson(out, s.genre);
    out += ',';
    AppendJson(out, s.source);
    for (const int32_t n : s.numbers) out += ',' + std::to_string(n);
    out += ']';
  }
  return out + "]}";
}

// Checksums in decimal, a comma between two. False: not that.
bool ReadIds(std::string_view text, std::vector<uint32_t>& ids) {
  uint64_t value = 0;
  size_t digits = 0;
  for (size_t i = 0; i <= text.size(); ++i) {
    if (i < text.size() && text[i] >= '0' && text[i] <= '9' && digits < 10) {
      value = value * 10 + uint64_t(text[i] - '0');
      ++digits;
      continue;
    }
    if ((i < text.size() && text[i] != ',') || !digits || !value || value > 0xFFFFFFFFull) return false;
    ids.push_back(uint32_t(value));
    value = digits = 0;
  }
  return true;
}

// With g_mutex held.
bool AllKnown(const std::vector<uint32_t>& ids) {
  return std::all_of(ids.begin(), ids.end(), [](uint32_t id) {
    return std::any_of(g_songs.begin(), g_songs.end(), [&](const Song& s) { return s.id == id; });
  });
}

// A song, or a playlist, started from the song list.
std::string Play(std::string_view text) {
  std::vector<uint32_t> ids;
  if (!ReadIds(text, ids)) return Error("400 Bad Request", "song");
  std::lock_guard lock(g_mutex);
  if (!AllKnown(ids)) return Error("404 Not Found", "song");
  const int64_t now = Now();
  if (now - g_list_at >= kListMs) return Error("409 Conflict", "closed");
  if (ids.size() > g_limit) return Error("413 Content Too Large", "limit");
  g_asked = std::move(ids);
  g_asked_at = now;
  return Reply("200 OK", "application/json", "{\"ok\":true}");
}

// "<edit>/<songs>": the whole live queue again, none for an empty one. `edit` is the one that the phone saw.
std::string Queue(std::string_view text) {
  const size_t slash = text.find('/');
  std::vector<uint32_t> ids;
  if (slash == std::string_view::npos || (slash + 1 < text.size() && !ReadIds(text.substr(slash + 1), ids))) {
    return Error("400 Bad Request", "song");
  }
  std::lock_guard lock(g_mutex);
  if (!g_running) return Error("409 Conflict", "ended");
  if (text.substr(0, slash) != std::to_string(g_edit)) return Error("409 Conflict", "changed");
  if (!AllKnown(ids)) return Error("404 Not Found", "song");
  if (ids.size() + 1 > g_limit) return Error("413 Content Too Large", "limit");
  g_next = std::move(ids);
  g_changed = true;
  return Reply("200 OK", "application/json", "{\"edit\":" + std::to_string(++g_edit) + "}");
}

std::string Answer(std::string_view head, const std::string& body) {
  const std::string_view line = head.substr(0, head.find("\r\n"));
  const size_t a = line.find(' ');
  const size_t b = a == std::string_view::npos ? a : line.find(' ', a + 1);
  if (b == std::string_view::npos) return Error("400 Bad Request", "request");
  const std::string_view method = line.substr(0, a), path = line.substr(a + 1, b - a - 1);
  const bool get = method == "GET";
  for (const File& f : g_files) {
    if (get && path == f.path && !f.bytes.empty()) return Reply("200 OK", f.type, f.bytes, path != "/");
  }
  if (path.substr(0, 5) != "/api/") return Error("404 Not Found", "page");
  if (std::string wrong = CheckPin(head); !wrong.empty()) return wrong;
  constexpr std::string_view kPlay = "/api/play/", kNext = "/api/next/";
  if (get && path == "/api/state") return Reply("200 OK", "application/json", StateJson());
  if (get && path == "/api/songs") return Reply("200 OK", "application/json", SongsJson());
  if (method == "POST" && path.substr(0, kPlay.size()) == kPlay) return Play(path.substr(kPlay.size()));
  if (method == "POST" && path.substr(0, kNext.size()) == kNext) return Queue(path.substr(kNext.size()));
  if (g_manager) {
    const auto [status, json] = g_manager(method, path.substr(4), body);
    return Reply(status == 200   ? "200 OK"
                 : status == 400 ? "400 Bad Request"
                 : status == 409 ? "409 Conflict"
                 : status == 413 ? "413 Content Too Large"
                 : status == 500 ? "500 Internal Server Error"
                                 : "404 Not Found",
                 "application/json", json);
  }
  return Error("404 Not Found", "page");
}

// "%20" and the like of an address.
std::string Decoded(std::string_view s) {
  std::string out;
  for (size_t i = 0; i < s.size(); ++i) {
    unsigned value = 0;
    if (s[i] == '%' && i + 2 < s.size() && std::sscanf(std::string(s.substr(i + 1, 2)).c_str(), "%2x", &value) == 1) {
      out += char(value);
      i += 2;
    } else {
      out += s[i];
    }
  }
  return out;
}

struct Connection {
  int fd = -1;
  int64_t until = 0;
  std::string in, out;
  size_t sent = 0;
  std::string head;    // whole: `in` is then the body
  uint64_t body = 0;   // its size
  std::FILE* file = nullptr;  // an upload's
  std::filesystem::path file_path;
  std::string file_name;
  uint64_t written = 0;
};

bool WouldWait() { return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR; }

void Trouble(const char* what) {
  const std::string text = std::string(what) + ": " + std::strerror(errno);
  std::lock_guard lock(g_mutex);
  if (g_trouble.empty()) g_trouble = text;
}

// A PS5 title may not make a socket non-blocking (fcntl: "Permission denied"), so each call says that it does not wait.
#ifdef MSG_NOSIGNAL
constexpr int kNoWait = MSG_DONTWAIT | MSG_NOSIGNAL;
#else
constexpr int kNoWait = MSG_DONTWAIT;
#endif

// The head is whole: an answer, or the body is waited for.
void Begin(Connection& c, size_t end) {
  c.head = c.in.substr(0, end);
  c.in.erase(0, end + 4);
  const std::string_view length = Header(c.head, "content-length");
  if (length.empty()) return;
  if (length.size() > 12 || length.find_first_not_of("0123456789") != std::string_view::npos) {
    c.out = Error("400 Bad Request", "length");
    return;
  }
  c.body = std::strtoull(std::string(length).c_str(), nullptr, 10);
  constexpr std::string_view kUpload = "POST /api/upload/";
  if (c.head.compare(0, kUpload.size(), kUpload) != 0 || !g_received) {
    if (c.body > kMaxBody) c.out = Error("413 Content Too Large", "limit");
    return;
  }
  if (std::string wrong = CheckPin(c.head); !wrong.empty()) {
    c.out = std::move(wrong);
  } else if (c.body > kMaxUpload || !c.body) {
    c.out = Error("413 Content Too Large", "limit");
  } else {
    c.file_name = Decoded(std::string_view(c.head).substr(kUpload.size(), c.head.find(' ', kUpload.size()) - kUpload.size()));
    c.file_path = g_uploads / ("upload-" + std::to_string(++g_upload_number) + ".part");
    c.file = std::fopen(c.file_path.string().c_str(), "wb");
    if (!c.file) c.out = Error("500 Internal Server Error", "file");
  }
}

// More of the body, or all of it.
void Body(Connection& c) {
  if (!c.file) {
    if (c.in.size() >= c.body) c.out = Answer(c.head, c.in.substr(0, size_t(c.body)));
    return;
  }
  const size_t n = size_t(std::min<uint64_t>(c.in.size(), c.body - c.written));
  bool ok = std::fwrite(c.in.data(), 1, n, c.file) == n;
  c.in.clear();
  c.written += n;
  if (ok && c.written < c.body) return;
  ok = std::fclose(c.file) == 0 && ok;
  c.file = nullptr;
  if (!ok) {
    std::error_code ec;
    std::filesystem::remove(c.file_path, ec);
    c.out = Error("500 Internal Server Error", "file");
    return;
  }
  g_received(c.file_path, c.file_name);
  c.out = Reply("200 OK", "application/json", "{\"ok\":true}");
}

// One step of a connection. False: it is over. `moved`: something was received or sent.
bool Step(Connection& c, bool& moved) {
  if (c.out.empty()) {
    static char buffer[65536];  // one thread
    const ssize_t n = recv(c.fd, buffer, sizeof(buffer), MSG_DONTWAIT);
    if (n < 0) {
      if (WouldWait()) return true;
      if (errno != ECONNRESET) Trouble("recv");
      return false;
    }
    if (n == 0) return false;
    moved = true;
    c.in.append(buffer, size_t(n));
    if (c.file) c.until = Now() + kConnectionMs;  // an upload lives as long as it goes on
    if (c.head.empty()) {
      const size_t end = c.in.find("\r\n\r\n");
      if (end == std::string::npos || end > kMaxRequest) {
        if (c.in.size() <= kMaxRequest) return true;
        c.out = Error("431 Request Header Fields Too Large", "request");
      } else {
        Begin(c, end);
      }
    }
    if (c.out.empty()) Body(c);
    if (c.out.empty()) return true;
    c.until = Now() + kConnectionMs;
  }
  const ssize_t n = send(c.fd, c.out.data() + c.sent, c.out.size() - c.sent, kNoWait);
  if (n < 0) {
    if (WouldWait()) return true;
    if (errno != EPIPE && errno != ECONNRESET) Trouble("send");
    return false;
  }
  moved = true;
  c.sent += size_t(n);
  return c.sent < c.out.size();
}

int Listen(uint16_t port, std::string& error) {
  const int fd = socket(AF_INET, SOCK_STREAM, 0);
  const auto fail = [&](const char* what) {
    error = std::string(what) + ": " + std::strerror(errno);
    if (fd >= 0) close(fd);
    return -1;
  };
  if (fd < 0) return fail("socket");
  const int on = 1;
  setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on));
  sockaddr_in address{};
  address.sin_family = AF_INET;
  address.sin_port = htons(port);
  address.sin_addr.s_addr = htonl(INADDR_ANY);
  if (bind(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) return fail("bind");
  if (listen(fd, 8) != 0) return fail("listen");
  return fd;
}

// The first thread: waits in accept, and gives each connection to the second.
void Accept(int listener, uint16_t port) {
  for (int failures = 0;;) {
    // The console's rest mode takes the sockets away: a new one, once a second, until it works.
    if (listener < 0) {
      std::this_thread::sleep_for(std::chrono::seconds(1));
      std::string ignored;
      listener = Listen(port, ignored);
      failures = 0;
      continue;
    }
    const int fd = accept(listener, nullptr, nullptr);
    if (fd < 0) {
      if (WouldWait() || errno == ECONNABORTED) continue;
      Trouble("accept");
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
      if (++failures < 20) continue;
      close(listener);
      listener = -1;
      continue;
    }
    failures = 0;
#ifdef SO_NOSIGPIPE
    const int on = 1;
    setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof(on));
#endif
    std::unique_lock lock(g_queue_mutex);
    if (g_open >= kMaxConnections) {
      lock.unlock();
      close(fd);
      continue;
    }
    ++g_open;
    g_queue.push_back(fd);
    lock.unlock();
    g_queue_changed.notify_one();
  }
}

// The second thread: every connection in turn. It sleeps while there is none.
void Serve() {
  std::vector<Connection> connections;
  for (;;) {
    {
      std::unique_lock lock(g_queue_mutex);
      g_open = connections.size() + g_queue.size();
      if (connections.empty()) g_queue_changed.wait(lock, [] { return !g_queue.empty(); });
      for (const int fd : g_queue) {
        Connection c;
        c.fd = fd;
        c.until = Now() + kConnectionMs;
        connections.push_back(std::move(c));
      }
      g_queue.clear();
    }
    bool moved = false;
    const int64_t now = Now();
    for (size_t i = connections.size(); i-- > 0;) {
      Connection& c = connections[i];
      if (Step(c, moved) && now < c.until) continue;
      close(c.fd);
      if (c.file) {  // an upload that stopped
        std::fclose(c.file);
        std::error_code ec;
        std::filesystem::remove(c.file_path, ec);
      }
      connections.erase(connections.begin() + std::ptrdiff_t(i));
    }
    if (!moved && !connections.empty()) std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
}

}  // namespace

bool Server::LoadFiles(const std::filesystem::path& folder) {
  for (File& f : g_files) {
    std::ifstream in(folder / f.name, std::ios::binary);
    f.bytes.assign(std::istreambuf_iterator<char>(in), {});
  }
  return !g_files[0].bytes.empty();
}

bool Server::Start(uint16_t port, std::string pin, std::string& error) {
  g_pin = std::move(pin);
  if (g_pin.empty()) {
    error = "no PIN";
    return false;
  }
  const int listener = Listen(port, error);
  if (listener < 0) return false;
  std::thread(Accept, listener, port).detach();
  std::thread(Serve).detach();
  return true;
}

void Server::SetManager(Manager manager) { g_manager = std::move(manager); }

void Server::SetUploads(std::filesystem::path folder,
                        std::function<void(const std::filesystem::path&, const std::string&)> received) {
  g_uploads = std::move(folder);
  g_received = std::move(received);
}

void Server::SetSongs(std::vector<Song> songs) {
  std::lock_guard lock(g_mutex);
  if (songs == g_songs) return;
  g_songs = std::move(songs);
  ++g_revision;
}

void Server::SetPlaying(std::string title, std::string artist) {
  std::lock_guard lock(g_mutex);
  g_title = std::move(title);
  g_artist = std::move(artist);
}

uint32_t Server::PollList(uint32_t limit) {
  std::lock_guard lock(g_mutex);
  const int64_t now = Now();
  g_list_at = now;
  g_limit = std::max(limit, 1u);
  if (g_running) {
    g_running = g_changed = false;
    g_next.clear();
    ++g_edit;
  }
  g_taken.clear();
  if (now - g_asked_at < kAskedMs) g_taken.swap(g_asked);
  g_asked.clear();
  std::reverse(g_taken.begin(), g_taken.end());  // the next one last
  return TakeNext();
}

uint32_t Server::NextAsked() {
  std::lock_guard lock(g_mutex);
  return TakeNext();
}

void Server::SongStarted(uint32_t song, std::vector<uint32_t> next) {
  std::lock_guard lock(g_mutex);
  if (!g_running || !g_changed) {
    g_next = std::move(next);
    g_changed = false;
  } else if (!g_next.empty() && g_next.front() == song) {
    g_next.erase(g_next.begin());  // changed while this song loaded
  }
  g_running = true;
  g_current = song;
  ++g_edit;
}

bool Server::TakeQueue() {
  std::lock_guard lock(g_mutex);
  if (!g_running || !g_changed) return false;
  g_changed = false;
  g_taken.assign(g_next.rbegin(), g_next.rend());
  return true;
}

std::string Server::TakeTrouble() {
  std::lock_guard lock(g_mutex);
  return std::exchange(g_trouble, {});
}

std::string LocalAddress() {
  // A datagram socket "connected" to an address (one kept for documents): the system picks the route and so this
  // device's own address. Nothing is sent.
  const int fd = socket(AF_INET, SOCK_DGRAM, 0);
  if (fd < 0) return {};
  sockaddr_in to{}, own{};
  to.sin_family = AF_INET;
  to.sin_port = htons(9);
  to.sin_addr.s_addr = htonl(0xC0000201u);  // 192.0.2.1
  socklen_t size = sizeof(own);
  char text[INET_ADDRSTRLEN] = {};
  const bool found = connect(fd, reinterpret_cast<sockaddr*>(&to), sizeof(to)) == 0 &&
                     getsockname(fd, reinterpret_cast<sockaddr*>(&own), &size) == 0 && own.sin_addr.s_addr != 0 &&
                     inet_ntop(AF_INET, &own.sin_addr, text, sizeof(text));
  close(fd);
  return found ? text : "";
}

}  // namespace ghwor::phone

#else

namespace ghwor::phone {
bool Server::LoadFiles(const std::filesystem::path&) { return false; }
bool Server::Start(uint16_t, std::string, std::string& error) {
  error = "not made for Windows";
  return false;
}
void Server::SetSongs(std::vector<Song>) {}
void Server::SetManager(Manager) {}
void Server::SetUploads(std::filesystem::path, std::function<void(const std::filesystem::path&, const std::string&)>) {}
void Server::SetPlaying(std::string, std::string) {}
uint32_t Server::PollList(uint32_t) { return 0; }
uint32_t Server::NextAsked() { return 0; }
void Server::SongStarted(uint32_t, std::vector<uint32_t>) {}
bool Server::TakeQueue() { return false; }
std::string Server::TakeTrouble() { return {}; }
std::string LocalAddress() { return {}; }
}  // namespace ghwor::phone

#endif
