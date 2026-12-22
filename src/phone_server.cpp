#include "phone_server.h"

#ifndef _WIN32

#include "phone_page_html.h"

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
#include <mutex>
#include <string_view>
#include <thread>
#include <utility>

namespace ghwor::phone {
namespace {

constexpr size_t kMaxConnections = 16;
constexpr size_t kMaxRequest = 8192;
constexpr int64_t kConnectionMs = 15000;  // a connection's whole life: a phone opens some that it never uses
constexpr int64_t kAskedMs = 5000;
constexpr int64_t kListMs = 1500;  // the song list counts as open this long after its last frame
constexpr int kWrongPins = 5;      // then no PIN is looked at for kLockMs
constexpr int64_t kLockMs = 60000;

int64_t Now() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

std::string g_pin;

std::mutex g_mutex;  // all below
std::vector<Song> g_songs;
uint32_t g_revision = 0;
std::string g_title, g_artist;
uint32_t g_asked = 0;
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

std::string Reply(const char* status, const char* type, std::string_view body) {
  std::string out = "HTTP/1.1 ";
  out += status;
  out += "\r\nContent-Type: ";
  out += type;
  out += "\r\nContent-Length: " + std::to_string(body.size());
  out += "\r\nConnection: close\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\n"
         "Referrer-Policy: no-referrer\r\nContent-Security-Policy: default-src 'none'; style-src 'unsafe-inline'; "
         "script-src 'unsafe-inline'; connect-src 'self'; img-src data:; base-uri 'none'; form-action 'none'\r\n\r\n";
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

std::string StateJson() {
  std::lock_guard lock(g_mutex);
  const int64_t now = Now();
  std::string out = "{\"list\":";
  out += now - g_list_at < kListMs ? "true" : "false";
  out += ",\"asked\":";
  out += g_asked && now - g_asked_at < kAskedMs ? "true" : "false";
  out += ",\"revision\":" + std::to_string(g_revision) + ",\"title\":";
  AppendJson(out, g_title);
  out += ",\"artist\":";
  AppendJson(out, g_artist);
  return out + "}";
}

std::string SongsJson() {
  std::lock_guard lock(g_mutex);
  std::string out = "{\"revision\":" + std::to_string(g_revision) + ",\"songs\":[";
  out.reserve(g_songs.size() * 96 + 64);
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
    out += ']';
  }
  return out + "]}";
}

std::string Play(std::string_view id_text) {
  uint32_t id = 0;
  if (id_text.empty() || id_text.size() > 10) return Error("400 Bad Request", "song");
  uint64_t value = 0;
  for (const char c : id_text) {
    if (c < '0' || c > '9') return Error("400 Bad Request", "song");
    value = value * 10 + uint64_t(c - '0');
  }
  if (value > 0xFFFFFFFFull) return Error("400 Bad Request", "song");
  id = uint32_t(value);
  std::lock_guard lock(g_mutex);
  if (!id || std::none_of(g_songs.begin(), g_songs.end(), [&](const Song& s) { return s.id == id; })) {
    return Error("404 Not Found", "song");
  }
  const int64_t now = Now();
  if (now - g_list_at >= kListMs) return Error("409 Conflict", "closed");
  g_asked = id;
  g_asked_at = now;
  return Reply("200 OK", "application/json", "{\"ok\":true}");
}

std::string Answer(std::string_view head) {
  const std::string_view line = head.substr(0, head.find("\r\n"));
  const size_t a = line.find(' ');
  const size_t b = a == std::string_view::npos ? a : line.find(' ', a + 1);
  if (b == std::string_view::npos) return Error("400 Bad Request", "request");
  const std::string_view method = line.substr(0, a), path = line.substr(a + 1, b - a - 1);
  const bool get = method == "GET";
  if (get && path == "/") return Reply("200 OK", "text/html; charset=utf-8", kPhonePage);
  if (path.substr(0, 5) != "/api/") return Error("404 Not Found", "page");
  if (std::string wrong = CheckPin(head); !wrong.empty()) return wrong;
  constexpr std::string_view kPlay = "/api/play/";
  if (get && path == "/api/state") return Reply("200 OK", "application/json", StateJson());
  if (get && path == "/api/songs") return Reply("200 OK", "application/json", SongsJson());
  if (method == "POST" && path.substr(0, kPlay.size()) == kPlay) return Play(path.substr(kPlay.size()));
  return Error("404 Not Found", "page");
}

struct Connection {
  int fd = -1;
  int64_t until = 0;
  std::string in, out;
  size_t sent = 0;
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

// One step of a connection. False: it is over. `moved`: something was received or sent.
bool Step(Connection& c, bool& moved) {
  if (c.out.empty()) {
    char buffer[2048];
    const ssize_t n = recv(c.fd, buffer, sizeof(buffer), MSG_DONTWAIT);
    if (n < 0) {
      if (WouldWait()) return true;
      if (errno != ECONNRESET) Trouble("recv");
      return false;
    }
    if (n == 0) return false;
    moved = true;
    c.in.append(buffer, size_t(n));
    const size_t end = c.in.find("\r\n\r\n");
    if (end == std::string::npos) {
      if (c.in.size() <= kMaxRequest) return true;
      c.out = Error("431 Request Header Fields Too Large", "request");
    } else {
      c.out = Answer(std::string_view(c.in).substr(0, end));
    }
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
      connections.erase(connections.begin() + std::ptrdiff_t(i));
    }
    if (!moved && !connections.empty()) std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
}

}  // namespace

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

void Server::SetSongs(std::vector<Song> songs) {
  std::lock_guard lock(g_mutex);
  g_songs = std::move(songs);
  ++g_revision;
}

void Server::SetPlaying(std::string title, std::string artist) {
  std::lock_guard lock(g_mutex);
  g_title = std::move(title);
  g_artist = std::move(artist);
}

uint32_t Server::PollList() {
  std::lock_guard lock(g_mutex);
  const int64_t now = Now();
  g_list_at = now;
  const uint32_t asked = now - g_asked_at < kAskedMs ? g_asked : 0;
  g_asked = 0;
  return asked;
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
bool Server::Start(uint16_t, std::string, std::string& error) {
  error = "not made for Windows";
  return false;
}
void Server::SetSongs(std::vector<Song>) {}
void Server::SetPlaying(std::string, std::string) {}
uint32_t Server::PollList() { return 0; }
std::string Server::TakeTrouble() { return {}; }
std::string LocalAddress() { return {}; }
}  // namespace ghwor::phone

#endif
