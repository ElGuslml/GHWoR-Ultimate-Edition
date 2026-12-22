#include "phone_page.h"

#include "guest_qb.h"
#include "phone_server.h"
#include "settings.h"
#include "song_search.h"

#include <rex/logging/log_category.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <random>
#include <system_error>
#include <vector>

namespace ghwor::phone_page {
namespace {

bool g_on = false;  // set before the guest starts
std::string g_address, g_pin;

// The PIN of the last run, so that a phone stays signed in, or a new one. Deleting the file changes the PIN.
std::string LoadPin() {
  const std::filesystem::path path = ghwor::SettingValue<std::filesystem::path>("app.user_root", {}) / "phone-pin.txt";
  std::string pin;
  if (std::ifstream in(path); in && in >> pin && pin.size() == 6 && pin.find_first_not_of("0123456789") == std::string::npos) {
    return pin;
  }
  std::random_device random;
  char text[8];
  std::snprintf(text, sizeof(text), "%06u", std::uniform_int_distribution<unsigned>(0, 999999)(random));
  std::error_code ec;
  std::filesystem::create_directories(path.parent_path(), ec);
  std::ofstream(path, std::ios::trunc) << text << '\n';
  return text;
}

void LogTrouble() {
  if (const std::string trouble = phone::Server::TakeTrouble(); !trouble.empty()) REXLOG_WARN("[phone page] {}", trouble);
}

}  // namespace

void Start() {
  if (!ghwor::GetSettings().phone_page.Get()) return;
  const int port = ghwor::GetSettings().phone_page_port.Get();
  if (port < 1024 || port > 65535) {
    REXLOG_WARN("[phone page] ghwor.phone_page_port {} is not between 1024 and 65535: no page", port);
    return;
  }
  g_pin = LoadPin();
  std::string error;
  if (!phone::Server::Start(uint16_t(port), g_pin, error)) {
    REXLOG_WARN("[phone page] port {} cannot be opened ({}): no page", port, error);
    return;
  }
  const std::string ip = phone::LocalAddress();
  g_address = (ip.empty() ? std::string("port ") : ip + ":") + std::to_string(port);
  g_on = true;
  REXLOG_INFO("[phone page] open at {} (the PIN is on the TV, in the song list)", g_address);
}

std::string Address() { return g_on ? g_address : ""; }
std::string Pin() { return g_on ? g_pin : ""; }

void Playing(const std::string& title, const std::string& artist) {
  if (!g_on) return;
  phone::Server::SetPlaying(title, artist);
  LogTrouble();
}

bool OnResolve(uint8_t* base, uint32_t component) {
  using namespace guest_qb;
  static const uint32_t key = QbKey("ghwor_phone_song"), none = QbKey("none");
  const uint8_t type = base[component + 2];  // as song_search::OnResolve
  if ((type != kTypeName && type != 26) || L32(base, component + 8) != key) return false;
  uint32_t song = 0;
  if (g_on) {
    // The game's own thread: its song list can be read here.
    std::vector<phone::Song> songs;
    if (song_search::SongsIfChanged(base, songs)) {
      REXLOG_INFO("[phone page] {} songs", songs.size());
      phone::Server::SetSongs(std::move(songs));
    }
    song = phone::Server::PollList();
    LogTrouble();
    if (song) REXLOG_INFO("[phone page] song {:08X} asked for", song);
  }
  base[component + 2] = kTypeName;
  S32(base, component + 8, song ? song : none);
  return true;
}

}  // namespace ghwor::phone_page
