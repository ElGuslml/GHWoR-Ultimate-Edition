// ghwor - the achievement unlocks where RecompLauncher finds them (see achievements_mirror.h).

#include "achievements_mirror.h"

#include <rex/kernel/title_runtime.h>
#include <rex/logging/log_category.h>
#include <rex/utility.h>
#include <rex/xam/achievement_manager.h>

#include <toml++/toml.hpp>

#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string>

#include "settings.h"

namespace ghwor::achievements_mirror {
namespace {

namespace fs = std::filesystem;

// The SDK's file name (src/xam/achievement_manager.cpp, ResolveUnlockSavePath): the title ID, 8 hex digits.
constexpr const char kUnlockFile[] = "41560883.toml";

std::mutex g_mutex;  // one copy at a time (two guest threads may unlock at once)
fs::path g_from;
fs::path g_to;
rex::ScopeGuard g_listener;

std::string ReadWhole(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return {};
  std::ostringstream text;
  text << in.rdbuf();
  return text.str();
}

// The copy written whole and replaced at once: RecompLauncher never reads half a file.
bool WriteWhole(const fs::path& path, const std::string& text) {
  std::error_code ec;
  fs::create_directories(path.parent_path(), ec);
  const fs::path part = path.string() + ".part";
  {
    std::ofstream out(part, std::ios::binary | std::ios::trunc);
    out << text;
    if (!out) return false;
  }
  fs::rename(part, path, ec);
  if (ec) {
    fs::remove(part, ec);
    return false;
  }
  return true;
}

// Brings the copy in line with the profile's file. Called with g_mutex held.
void Sync() {
  std::error_code ec;
  if (!fs::is_regular_file(g_from, ec)) {
    // No unlocks in this profile (yet): no copy, so another profile's are not taken for its.
    if (fs::exists(g_to, ec)) {
      fs::remove(g_to, ec);
      REXLOG_INFO("[achievements] the profile has no unlocks: RecompLauncher's copy removed");
    }
    return;
  }
  const std::string text = ReadWhole(g_from);
  try {
    static_cast<void>(toml::parse(text));
  } catch (const toml::parse_error& error) {
    REXLOG_WARN("[achievements] {} not copied for RecompLauncher: {}", g_from.string(), error.what());
    return;
  }
  if (fs::is_regular_file(g_to, ec) && ReadWhole(g_to) == text) return;
  if (!WriteWhole(g_to, text)) {
    REXLOG_WARN("[achievements] RecompLauncher's copy not written: {}", g_to.string());
  }
}

}  // namespace

void Watch(rex::kernel::TitleRuntime& title) {
  Stop();
  if (!GetSettings().recomplauncher_achievements.Get()) {
    REXLOG_INFO("[achievements] no copy for RecompLauncher (ghwor_recomplauncher_achievements off)");
    return;
  }
  const fs::path user_root = SettingValue<fs::path>("app.user_root", {});
  if (user_root.empty()) return;
  // Where the SDK keeps the unlocks (TitleState::LoadAchievements): the profile's folder, else the user data folder.
  fs::path root = SettingValue<fs::path>("kernel.profile_root", {});
  if (root.empty()) root = user_root;
  std::error_code ec;
  {
    std::lock_guard lock(g_mutex);
    g_from = fs::absolute(root, ec) / "achievements" / kUnlockFile;
    g_to = fs::absolute(user_root, ec) / "recomplauncher" / "achievements" / kUnlockFile;
    Sync();
  }
  REXLOG_INFO("[achievements] RecompLauncher's copy: {} -> {}; the SDK's card at each unlock {}", g_from.string(),
              g_to.string(), SettingValue<bool>("ui.achievement_toasts", true) ? "on" : "off (RecompLauncher shows its own)");
  // The SDK calls it on the unlocking thread, once the unlock is saved: a file of a few hundred bytes copied.
  g_listener = title.GetAchievementManager().RegisterUnlockCallback([](const rex::xam::AchievementEvent& event) {
    std::lock_guard lock(g_mutex);
    Sync();
    REXLOG_INFO("[achievements] unlocked {}: RecompLauncher's copy updated", event.achievement.id);
  });
}

void Stop() { g_listener.Reset(); }

}  // namespace ghwor::achievements_mirror
