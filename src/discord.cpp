// ghwor - Discord Rich Presence (discord.h; docs/technical/discord.md).
//
// Discord's program on this PC listens on a pipe, \\.\pipe\discord-ipc-0 to 9. Each message is two little-endian words, an
// operation and the length, and a JSON text: 0 the handshake (the application's id; no account, no token), 1 a command
// or its answer, 2 the end, 3 a ping and 4 its answer. SET_ACTIVITY sets what the profile shows, and Discord takes it
// away when the pipe closes. No library: this is all that is used of it. Nothing goes anywhere but to that program.
//
// Off (ghwor.discord) nothing is opened and no thread runs. On, the default, a thread of its own does everything: it
// looks for Discord every 15 s, and each second of a song it reads the notes' clock (a double in seconds at 0x82993A58),
// so a pause, a rewind, a practice section or a song at another speed (current_speedfactor) moves what is shown. Discord
// takes five activities each 20 s: one each 4 s at most, always the latest. The game's main thread only leaves the
// song's texts here (the streamer mode's, src/song_texts.cpp).

#include "discord.h"

#include "guest_qb.h"
#include "settings.h"
#include "song_texts.h"

#include <rex/logging/log_category.h>

#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstring>
#include <format>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#else
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include <cerrno>
#include <cstdlib>
#endif

namespace {

using namespace guest_qb;
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

// "GHWoR - Ultimate Edition" in Discord's developer portal, and its picture there. An id is public: every client of an
// application sends it.
constexpr std::string_view kApplication = "1586646640251379724";
constexpr std::string_view kPicture = "logo";
constexpr std::string_view kPictureText = "GHWoR - Ultimate Edition";

constexpr uint32_t kSongClock = 0x82993A58;
constexpr auto kLookAgain = 15s;       // Discord not running
constexpr auto kRefusedAgain = 5min;   // it ended the connection itself
constexpr auto kBetweenActivities = 4s;
constexpr uint32_t kPipeWaitMs = 2000;
constexpr double kDriftSeconds = 2.0;  // what the shown time may be off before it is sent again

enum Operation : uint32_t { kHandshake = 0, kFrame = 1, kClose = 2, kPing = 3, kPong = 4 };

struct Song {
  std::string title, artist;
  double duration = 0.0;  // seconds, 0 unknown
  double speed = 1.0;
};

// What the profile shows. The times are Unix seconds; 0 none.
struct Activity {
  std::string details, state;
  double start = 0.0, end = 0.0;
};

struct Shared {
  std::mutex mutex;
  std::condition_variable wake;
  std::optional<Song> song;
  const uint8_t* base = nullptr;  // guest memory, null once the game ends
  bool stop = false;
  bool running = false;
};

// Never destroyed: the thread may outlive the statics.
Shared& TheShared() {
  static Shared* shared = new Shared;
  return *shared;
}

struct Words {
  const char* menus;
  const char* paused;  // after the artist
};

// The profile's texts in the game's language.
Words TheWords() {
  switch (ghwor::SettingValue<uint32_t>("kernel.user_language", 1)) {
    case 3: return {"In den Men\xC3\xBCs", "Pause"};
    case 4: return {"Dans les menus", "En pause"};
    case 5: return {"En los men\xC3\xBAs", "En pausa"};
    case 6: return {"Nei menu", "In pausa"};
    default: return {"In the menus", "Paused"};
  }
}

// A text as Discord takes it: 2 to 128 characters (counted in bytes here, never more).
std::string Fitted(std::string text) {
  constexpr size_t kMost = 128;
  if (text.size() > kMost) {
    size_t end = kMost - 3;
    while (end > 0 && (uint8_t(text[end]) & 0xC0) == 0x80) --end;  // not inside a character
    text.resize(end);
    text += "\xE2\x80\xA6";
  }
  if (text.size() == 1) text += "\xE2\x80\x8B";  // a zero width space
  return text;
}

// A JSON string. A byte that is no UTF-8 becomes '?': Discord ends the connection at a text it cannot read.
std::string Json(std::string_view text) {
  std::string out = "\"";
  for (size_t i = 0; i < text.size();) {
    const uint8_t c = uint8_t(text[i]);
    if (c < 0x80) {
      if (c == '"' || c == '\\') {
        out += '\\';
        out += char(c);
      } else if (c < 0x20) {
        out += ' ';
      } else {
        out += char(c);
      }
      ++i;
      continue;
    }
    const size_t length = c >= 0xC2 && c < 0xE0 ? 2 : c >= 0xE0 && c < 0xF0 ? 3 : c >= 0xF0 && c < 0xF5 ? 4 : 0;
    bool whole = length != 0 && i + length <= text.size();
    for (size_t k = 1; whole && k < length; ++k) whole = (uint8_t(text[i + k]) & 0xC0) == 0x80;
    if (whole) {
      out.append(text, i, length);
      i += length;
    } else {
      out += '?';
      ++i;
    }
  }
  return out + '"';
}

int64_t ProcessId() {
#if defined(_WIN32)
  return GetCurrentProcessId();
#else
  return getpid();
#endif
}

std::string Command(const std::optional<Activity>& activity, uint32_t nonce) {
  std::string what = "null";
  if (activity) {
    what = "{\"type\":0";
    if (!activity->details.empty()) what += ",\"details\":" + Json(Fitted(activity->details));
    if (!activity->state.empty()) what += ",\"state\":" + Json(Fitted(activity->state));
    if (activity->start > 0) {
      what += std::format(",\"timestamps\":{{\"start\":{}", int64_t(activity->start));
      if (activity->end > activity->start) what += std::format(",\"end\":{}", int64_t(activity->end));
      what += "}";
    }
    what += std::format(",\"assets\":{{\"large_image\":{},\"large_text\":{}}}}}", Json(kPicture), Json(kPictureText));
  }
  return std::format("{{\"cmd\":\"SET_ACTIVITY\",\"args\":{{\"pid\":{},\"activity\":{}}},\"nonce\":\"{}\"}}",
                     ProcessId(), what, nonce);
}

#if defined(_WIN32)
// The pipe, each operation with a limit of time: a Discord that hangs holds nothing here.
class Pipe {
 public:
  Pipe() = default;
  Pipe(const Pipe&) = delete;
  Pipe& operator=(const Pipe&) = delete;
  ~Pipe() {
    Close();
    if (event_) CloseHandle(event_);
  }

  bool Open() {
    if (!event_) event_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    for (int n = 0; event_ && n < 10; ++n) {
      const std::wstring name = L"\\\\.\\pipe\\discord-ipc-" + std::to_wstring(n);
      // Whoever made the pipe may see which user this is, not act as them (Windows' default for a pipe).
      constexpr DWORD kFlags = FILE_FLAG_OVERLAPPED | SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION;
      pipe_ = CreateFileW(name.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, kFlags, nullptr);
      if (pipe_ != INVALID_HANDLE_VALUE) return true;
    }
    return false;
  }

  void Close() {
    if (pipe_ != INVALID_HANDLE_VALUE) CloseHandle(pipe_);
    pipe_ = INVALID_HANDLE_VALUE;
    read_.clear();
  }

  bool IsOpen() const { return pipe_ != INVALID_HANDLE_VALUE; }

  bool Send(uint32_t operation, std::string_view text) {
    std::vector<char> message(8 + text.size());
    const uint32_t head[2] = {operation, uint32_t(text.size())};
    std::memcpy(message.data(), head, 8);
    std::memcpy(message.data() + 8, text.data(), text.size());
    OVERLAPPED wait = Wait();
    DWORD done = 0;
    const BOOL now = WriteFile(pipe_, message.data(), DWORD(message.size()), nullptr, &wait);
    return Finish(now, wait, done) && done == message.size();
  }

  // The next whole message, when one has come. False when the pipe is gone.
  bool Receive(std::optional<std::pair<uint32_t, std::string>>& message) {
    message.reset();
    DWORD waiting = 0;
    if (!PeekNamedPipe(pipe_, nullptr, 0, nullptr, &waiting, nullptr)) return false;
    if (waiting) {
      const size_t at = read_.size();
      read_.resize(at + waiting);
      OVERLAPPED wait = Wait();
      DWORD done = 0;
      const BOOL now = ReadFile(pipe_, read_.data() + at, waiting, nullptr, &wait);
      if (!Finish(now, wait, done)) return false;
      read_.resize(at + done);
    }
    if (read_.size() < 8) return true;
    uint32_t head[2];
    std::memcpy(head, read_.data(), 8);
    if (head[1] > 1024 * 1024) return false;  // not Discord's
    if (read_.size() < 8 + size_t(head[1])) return true;
    message.emplace(head[0], std::string(read_.data() + 8, head[1]));
    read_.erase(read_.begin(), read_.begin() + 8 + head[1]);
    return true;
  }

 private:
  OVERLAPPED Wait() const {
    ResetEvent(event_);
    OVERLAPPED wait{};
    wait.hEvent = event_;
    return wait;
  }

  // The operation's end. One that takes too long is cancelled, and waited for: it uses the caller's memory.
  bool Finish(BOOL now, OVERLAPPED& wait, DWORD& done) {
    if (!now) {
      if (GetLastError() != ERROR_IO_PENDING) return false;
      if (WaitForSingleObject(event_, kPipeWaitMs) != WAIT_OBJECT_0) CancelIoEx(pipe_, &wait);
    }
    return GetOverlappedResult(pipe_, &wait, &done, TRUE) != FALSE;
  }

  HANDLE pipe_ = INVALID_HANDLE_VALUE;
  HANDLE event_ = nullptr;
  std::vector<char> read_;
};
#else
// Outside Windows a socket of the user's own, discord-ipc-0 to 9 in the folder of the session's sockets; Discord from
// Flatpak or Snap has it in a folder under that one. Each operation with a limit of time too.
class Pipe {
 public:
  Pipe() = default;
  Pipe(const Pipe&) = delete;
  Pipe& operator=(const Pipe&) = delete;
  ~Pipe() { Close(); }

  bool Open() {
    std::string folder = "/tmp";
    for (const char* name : {"XDG_RUNTIME_DIR", "TMPDIR", "TMP", "TEMP"}) {
      const char* value = std::getenv(name);
      if (value && *value) {
        folder = value;
        break;
      }
    }
    for (const char* under : {"/", "/app/com.discordapp.Discord/", "/snap.discord/"}) {
      for (int n = 0; n < 10; ++n) {
        if (Connect(folder + under + "discord-ipc-" + std::to_string(n))) return true;
      }
    }
    return false;
  }

  void Close() {
    if (socket_ >= 0) close(socket_);
    socket_ = -1;
    read_.clear();
  }

  bool IsOpen() const { return socket_ >= 0; }

  bool Send(uint32_t operation, std::string_view text) {
    std::vector<char> message(8 + text.size());
    const uint32_t head[2] = {operation, uint32_t(text.size())};
    std::memcpy(message.data(), head, 8);
    std::memcpy(message.data() + 8, text.data(), text.size());
    const auto end = Clock::now() + std::chrono::milliseconds(kPipeWaitMs);
    for (size_t sent = 0; sent < message.size();) {
      const ssize_t n = send(socket_, message.data() + sent, message.size() - sent, MSG_NOSIGNAL | MSG_DONTWAIT);
      if (n > 0) {
        sent += size_t(n);
        continue;
      }
      if (n < 0 && errno == EINTR) continue;
      if (n == 0 || (errno != EAGAIN && errno != EWOULDBLOCK)) return false;
      const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(end - Clock::now()).count();
      pollfd ready{socket_, POLLOUT, 0};
      if (left <= 0 || (poll(&ready, 1, int(left)) < 0 && errno != EINTR)) return false;
    }
    return true;
  }

  // The next whole message, when one has come. False when the socket is gone.
  bool Receive(std::optional<std::pair<uint32_t, std::string>>& message) {
    message.reset();
    char part[4096];
    bool gone = false;  // the other end closed it: what came before is still read
    while (!gone) {
      const ssize_t n = recv(socket_, part, sizeof(part), MSG_DONTWAIT);
      if (n > 0) {
        read_.insert(read_.end(), part, part + n);
        if (read_.size() > 2 * 1024 * 1024) return false;  // not Discord's
        continue;
      }
      if (n < 0 && errno == EINTR) continue;
      if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) break;
      gone = true;
    }
    if (read_.size() < 8) return !gone;
    uint32_t head[2];
    std::memcpy(head, read_.data(), 8);
    if (head[1] > 1024 * 1024) return false;  // not Discord's
    if (read_.size() < 8 + size_t(head[1])) return !gone;
    message.emplace(head[0], std::string(read_.data() + 8, head[1]));
    read_.erase(read_.begin(), read_.begin() + 8 + head[1]);
    return true;
  }

 private:
  bool Connect(const std::string& path) {
    sockaddr_un address{};
    address.sun_family = AF_UNIX;
    if (path.size() >= sizeof(address.sun_path)) return false;
    std::memcpy(address.sun_path, path.c_str(), path.size() + 1);
    socket_ = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (socket_ < 0) return false;
    if (connect(socket_, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) == 0) return true;
    Close();
    return false;
  }

  int socket_ = -1;
  std::vector<char> read_;
};
#endif

double UnixNow() {
  return std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();
}

double SongTime(const uint8_t* base) {
  uint64_t bits;
  std::memcpy(&bits, base + kSongClock, 8);
  return std::bit_cast<double>(__builtin_bswap64(bits));
}

// The song's speed as the game has it (practice's, or Custom Settings').
double SongSpeed(const uint8_t* base) {
  const uint32_t node = GlobalNode(base, QbKey("current_speedfactor"));
  if (!node || base[node + 2] != kTypeFloat) return 1.0;
  const double speed = std::bit_cast<float>(L32(base, node + 12));
  return speed > 0.05 && speed < 20.0 ? speed : 1.0;
}

bool Same(const std::optional<Activity>& a, const std::optional<Activity>& b) {
  if (a.has_value() != b.has_value()) return false;
  if (!a) return true;
  return a->details == b->details && a->state == b->state && (a->start > 0) == (b->start > 0) &&
         std::abs(a->start - b->start) <= kDriftSeconds && std::abs(a->end - b->end) <= kDriftSeconds;
}

// What to show now, from the song and its clock. Kept by the thread, one for the session.
class Presence {
 public:
  Activity Now(Shared& shared) {
    std::lock_guard lock(shared.mutex);
    if (!shared.song || !shared.base) {
      paused_ = false;
      still_ = 0;
      return {.details = words_.menus};
    }
    const Song& song = *shared.song;
    const double time = SongTime(shared.base);
    // Two passes, a second each, without moving: paused. (The thread also wakes between them.)
    const auto now = Clock::now();
    if (now - last_look_ >= 900ms) {
      still_ = std::abs(time - last_time_) < 0.01 ? still_ + 1 : 0;
      last_look_ = now;
      last_time_ = time;
    }
    paused_ = still_ >= 2;
    Activity activity{.details = song.title, .state = song.artist};
    if (paused_) {
      if (!activity.state.empty()) activity.state += " \xC2\xB7 ";
      activity.state += words_.paused;
      return activity;
    }
    activity.start = UnixNow() - std::max(time, 0.0) / song.speed;
    if (song.duration > 0) activity.end = activity.start + song.duration / song.speed;
    return activity;
  }

 private:
  const Words words_ = TheWords();
  Clock::time_point last_look_{};
  double last_time_ = -1e9;
  int still_ = 0;
  bool paused_ = false;
};

void Run() {
  Shared& shared = TheShared();
  Presence presence;
  Pipe pipe;
  bool ready = false, told_missing = false;
  uint32_t nonce = 0;
  Clock::time_point look_at{}, last_sent{}, opened{};
  std::optional<Activity> sent;
  const auto lost = [&](Clock::duration again) {
    pipe.Close();
    ready = false;
    sent.reset();
    look_at = Clock::now() + again;
  };
  for (;;) {
    {
      std::unique_lock lock(shared.mutex);
      shared.wake.wait_for(lock, 1s);
      if (shared.stop) {  // the pipe closes: Discord takes the activity away
        shared.running = false;
        return;
      }
    }
    const auto now = Clock::now();
    if (!pipe.IsOpen()) {
      if (now < look_at) continue;
      if (!pipe.Open()) {
        if (!told_missing) REXLOG_INFO("[discord] Discord is not running: looked for again every 15 s");
        told_missing = true;
        look_at = now + kLookAgain;
        continue;
      }
      opened = now;
      if (!pipe.Send(kHandshake, std::format("{{\"v\":1,\"client_id\":{}}}", Json(kApplication)))) {
        lost(kLookAgain);
        continue;
      }
    }
    std::optional<std::pair<uint32_t, std::string>> message;
    bool open = true;
    while ((open = pipe.Receive(message)) && message) {
      const auto& [operation, text] = *message;
      if (operation == kPing) {
        open = pipe.Send(kPong, text);
        if (!open) break;
      } else if (operation == kClose) {
        REXLOG_WARN("[discord] Discord ended the connection: {}", text.substr(0, 200));
        lost(kRefusedAgain);
        break;
      } else if (text.find("\"evt\":\"READY\"") != std::string::npos) {
        ready = true;
        told_missing = false;
        REXLOG_INFO("[discord] connected: the song playing is shown on the profile (ghwor_discord)");
      } else if (text.find("\"evt\":\"ERROR\"") != std::string::npos) {
        REXLOG_WARN("[discord] not taken: {}", text.substr(0, 300));
      }
    }
    if (!pipe.IsOpen()) continue;
    if (!open || (!ready && now - opened > 10s)) {
      REXLOG_INFO("[discord] the connection is gone: looked for again every 15 s");
      told_missing = true;
      lost(kLookAgain);
      continue;
    }
    if (!ready) continue;
    std::optional<Activity> next = presence.Now(shared);
    if (Same(next, sent) || (sent && now - last_sent < kBetweenActivities)) continue;
    if (!pipe.Send(kFrame, Command(next, ++nonce))) {
      lost(kLookAgain);
      continue;
    }
    last_sent = now;
    sent = std::move(next);
  }
}

bool On() {
  static const bool on = ghwor::GetSettings().discord.Get();
  return on;
}

}  // namespace

namespace ghwor::discord {

void Start() {
  if (!On()) return;
  Shared& shared = TheShared();
  std::lock_guard lock(shared.mutex);
  shared.stop = false;
  if (std::exchange(shared.running, true)) return;
  std::thread(Run).detach();
}

void SongStarted() {
  if (!On()) return;
  const uint8_t* base = GuestBase();
  const uint32_t playing = base ? SongPlaying(base) : 0;
  if (!playing) return;
  const std::optional<SongTexts> texts = TextsOfSong(base, playing);
  if (!texts || texts->title.empty()) return;
  Shared& shared = TheShared();
  std::lock_guard lock(shared.mutex);
  if (shared.stop) return;
  shared.base = base;
  shared.song = Song{.title = texts->title,
                     .artist = texts->artist,
                     .duration = double(texts->duration),
                     .speed = SongSpeed(base)};
  shared.wake.notify_one();
}

void SongEnded() {
  if (!On()) return;
  Shared& shared = TheShared();
  std::lock_guard lock(shared.mutex);
  if (!shared.song) return;
  shared.song.reset();
  shared.wake.notify_one();
}

void Stop() {
  if (!On()) return;
  Shared& shared = TheShared();
  std::lock_guard lock(shared.mutex);
  shared.song.reset();
  shared.base = nullptr;
  shared.stop = true;
  shared.wake.notify_one();
}

}  // namespace ghwor::discord
