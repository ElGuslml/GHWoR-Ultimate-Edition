// ghwor - the note highway's picture from the player's folder of images: one chosen, or a random one at each song,
// each darkened toward black as the player asks (the launcher's Mods > Highway gallery; docs/technical/mods.md,
// local_docs/52). NativeXRenderer draws the image instead of the highway's texture, Highway_Guitar_01
// (38E266C86DB5FC0C, its D176 hash), through its D177 ReplaceTexture: decoded on a worker thread, so the next random
// one is preloaded while a song plays and shown at the next song's start. A song's start is GeneratePosTable
// (sub_82182EA8), which generate_pos_table calls once per player as setup_highway makes the highways (and once at the
// boot): the first call after 3 s without one is a new song. Nothing without NativeXRenderer (the Xenos path draws the
// game's own); the folder of images named by hash (D176) stays for any texture, and this choice wins over it.

#include "highway_images.h"

#include <native_x_renderer/native_x_renderer.h>
#include "settings.h"
#include <rex/logging/log_category.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <filesystem>
#include <format>
#include <mutex>
#include <random>
#include <string>
#include <vector>


namespace {

constexpr uint64_t kHighwayTexture = 0x38E266C86DB5FC0C;  // Highway_Guitar_01, NativeXRenderer's D176 hash
constexpr const char* kRandom = "<random>";

std::vector<std::string> Split(const std::string& s, char separator) {
  std::vector<std::string> out;
  size_t start = 0;
  while (start <= s.size()) {
    size_t end = s.find(separator, start);
    if (end == std::string::npos) end = s.size();
    if (end > start) out.push_back(s.substr(start, end - start));
    start = end + 1;
  }
  return out;
}

std::string Lower(std::string s) {
  std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return char(std::tolower(c)); });
  return s;
}

// "off" 1, "auto" NativeXRenderer's automatic, a percent its fraction.
float Brightness(const std::string& value) {
  if (value == "auto") return native_x_renderer::kAutoBrightness;
  if (value.empty() || value == "off") return 1.0f;
  return std::clamp(float(std::atoi(value.c_str())) / 100.0f, 0.1f, 1.0f);
}

struct State {
  std::mutex mutex;
  std::filesystem::path folder;
  std::vector<std::string> pool;  // the file names a random picture comes from
  std::vector<std::pair<std::string, std::string>> dims;
  std::string global_dim;
  bool random = false;
  std::string current, next;
  std::mt19937 rng{uint32_t(std::chrono::steady_clock::now().time_since_epoch().count())};
  std::chrono::steady_clock::time_point last_song{};
  bool active = false;
};

// The in-game menu makes the highways again in a song: that is no new song (HoldSong).
std::atomic<bool> g_hold_song{false};

State& TheState() {
  static State state;
  return state;
}

float BrightnessOf(const State& state, const std::string& name) {
  for (const auto& [file, value] : state.dims) {
    if (Lower(file) == Lower(name)) return Brightness(value);
  }
  return Brightness(state.global_dim);
}

std::string PickLocked(State& state, const std::string& not_this) {
  if (state.pool.empty()) return {};
  if (state.pool.size() == 1) return state.pool.front();
  std::uniform_int_distribution<size_t> pick(0, state.pool.size() - 1);
  for (int tries = 0; tries < 8; ++tries) {
    const std::string& name = state.pool[pick(state.rng)];
    if (name != not_this) return name;
  }
  return state.pool.front() != not_this ? state.pool.front() : state.pool.back();
}

void ShowLocked(State& state, const std::string& name) {
  state.current = name;
  const float brightness = BrightnessOf(state, name);
  native_x_renderer::ReplaceTexture(kHighwayTexture, state.folder / std::filesystem::u8path(name), brightness);
  REXLOG_INFO("[mods] the highway's picture: {} ({})", name,
              brightness < 0 ? std::string("darkened automatically")
              : brightness < 1.0f ? std::format("darkened to {:.0f} %", brightness * 100.0f)
                                  : std::string("as it is"));
}

}  // namespace

namespace ghwor::highway {

void Configure() {
  State& state = TheState();
  std::lock_guard lock(state.mutex);
  const std::string image = ghwor::GetSettings().highway_image.Get();
  const std::string folder = ghwor::GetSettings().highway_folder.Get();
  if (image.empty() || folder.empty()) return;
  state.folder = std::filesystem::u8path(folder);
  state.global_dim = Lower(ghwor::GetSettings().highway_dim.Get());
  for (const std::string& item : Split(ghwor::GetSettings().highway_image_dims.Get(), '|')) {
    const size_t colon = item.rfind(':');
    if (colon != std::string::npos) state.dims.emplace_back(item.substr(0, colon), Lower(item.substr(colon + 1)));
  }
  std::error_code error;
  if (!std::filesystem::is_directory(state.folder, error)) {
    REXLOG_WARN("[mods] the highway's pictures: no folder {}", folder);
    return;
  }
  // The pictures switched off in the launcher (DLC > Import, a game's highways): never chosen at random, and the
  // game's own highway when one is the picture chosen.
  const std::vector<std::string> hidden = Split(ghwor::GetSettings().highway_hidden.Get(), '|');
  auto is_hidden = [&](const std::string& name) {
    return std::any_of(hidden.begin(), hidden.end(), [&](const std::string& h) { return Lower(h) == Lower(name); });
  };
  if (image != kRandom) {
    if (is_hidden(image)) {
      REXLOG_INFO("[mods] the highway's picture {} is switched off in the launcher: the game's own", image);
      return;
    }
    if (!std::filesystem::is_regular_file(state.folder / std::filesystem::u8path(image), error)) {
      REXLOG_WARN("[mods] the highway's picture {} is not in {}", image, folder);
      return;
    }
    state.active = true;
    ShowLocked(state, image);
    return;
  }
  // A random one: the folder's pictures, or the favorites there.
  std::vector<std::string> all;
  for (const auto& entry : std::filesystem::directory_iterator(state.folder, error)) {
    const std::string ext = Lower(entry.path().extension().string());
    if (entry.is_regular_file(error) &&
        (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp" || ext == ".tga")) {
      const std::u8string name = entry.path().filename().u8string();
      std::string utf8(reinterpret_cast<const char*>(name.data()), name.size());
      if (!is_hidden(utf8)) all.push_back(std::move(utf8));
    }
  }
  std::sort(all.begin(), all.end());
  if (Lower(ghwor::GetSettings().highway_random_from.Get()) == "favorites") {
    for (const std::string& favorite : Split(ghwor::GetSettings().highway_favorites.Get(), '|')) {
      auto it = std::find_if(all.begin(), all.end(), [&](const std::string& n) { return Lower(n) == Lower(favorite); });
      if (it != all.end()) state.pool.push_back(*it);
    }
    if (state.pool.empty()) REXLOG_INFO("[mods] the highway's pictures: no favorite in the folder, any picture");
  }
  if (state.pool.empty()) state.pool = all;
  if (state.pool.empty()) {
    REXLOG_WARN("[mods] the highway's pictures: none in {}", folder);
    return;
  }
  state.random = true;
  state.active = true;
  REXLOG_INFO("[mods] the highway's picture: a random one of {} at each song", state.pool.size());
  ShowLocked(state, PickLocked(state, {}));
  state.next = PickLocked(state, state.current);
  native_x_renderer::PreloadTextureImage(state.folder / std::filesystem::u8path(state.next),
                                         BrightnessOf(state, state.next));
}

void Reconfigure() {
  {
    State& state = TheState();
    std::lock_guard lock(state.mutex);
    if (state.active) native_x_renderer::ReplaceTexture(kHighwayTexture, {}, 1.0f);
    state.folder.clear();
    state.pool.clear();
    state.dims.clear();
    state.global_dim.clear();
    state.random = false;
    state.current.clear();
    state.next.clear();
    state.active = false;
  }
  Configure();
}

void HoldSong(bool hold) { g_hold_song = hold; }

}  // namespace ghwor::highway

// [[midasm_hook]] 0x82182EA8 (the entry of sub_82182EA8, GeneratePosTable: a highway made, at a song's start and once
// at the boot): a random picture changes at each song, the next one preloaded.
void GHWoRHighwaySongHook() {
  State& state = TheState();
  if (!state.random || g_hold_song) return;
  std::lock_guard lock(state.mutex);
  const auto now = std::chrono::steady_clock::now();
  const bool new_song = now - state.last_song > std::chrono::seconds(3);
  state.last_song = now;
  if (!new_song || state.next.empty()) return;
  ShowLocked(state, state.next);
  state.next = PickLocked(state, state.current);
  native_x_renderer::PreloadTextureImage(state.folder / std::filesystem::u8path(state.next),
                                         BrightnessOf(state, state.next));
}
