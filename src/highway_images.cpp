// ghwor - the note highway's picture from the player's folder of images: one chosen, or a random one at each song,
// each darkened toward black as the player asks (the launcher's Mods > Highway gallery; docs/technical/mods.md,
// local_docs/52). NativeXRenderer draws the image instead of the highway's texture, Highway_Guitar_01
// (38E266C86DB5FC0C, its D176 hash), through its D177 ReplaceTexture: decoded on a worker thread, so the next random
// one is preloaded while a song plays and shown at the next song's start. A song's start is GeneratePosTable
// (sub_82182EA8), which generate_pos_table calls once per player as setup_highway makes the highways (and once at the
// boot): the first call after 3 s without one is a new song. Nothing without NativeXRenderer (the Xenos path draws the
// game's own); the folder of images named by hash (D176) stays for any texture, and this choice wins over it.
//
// A picture for each player (ghwor.player_slots, src/player_choices.cpp). The game makes each highway a material of its
// own (create_highway_material: Material_Highway_p1 .. p4), all with the same texture, and NativeXRenderer knows a
// texture by its content. So as a player's material takes the texture (0x8250E660, sub_8250E4B0: r30 the material, its
// name at +0; r5 the texture, its D3D header at +28) it is given a copy instead: the texture object, the header and the
// base level, one byte of its last block changed for each player. The mips stay the game's. A copy without a picture
// therefore looks as the game's own, and each has a hash of its own to replace. The four base levels are made once
// (2 MB), the first time, and only if the texture's bytes hash to the one we know; else every player has the launcher's
// picture. The renderer is told that they are copies, so the `textures` folder's image of the original is drawn on them
// too. The objects are copied again at each highway: the texture is in the in-game zone's dictionary.

#include "highway_images.h"

#include <native_x_renderer/native_x_renderer.h>
#include "guest_qb.h"
#include "player_choices.h"
#include "settings.h"
#include <rex/kernel/heap.h>
#include <rex/kernel/thread_state.h>
#include <rex/logging/log_category.h>
#include <rex/ppc/context.h>

#define XXH_INLINE_ALL
#include <xxhash.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstring>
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
  std::vector<std::string> all;   // the folder's pictures but those switched off in the launcher
  std::vector<std::string> pool;  // the file names a random picture comes from
  std::vector<std::pair<std::string, std::string>> dims;
  std::string global_dim;
  bool random = false;
  std::string current, next;
  std::mt19937 rng{uint32_t(std::chrono::steady_clock::now().time_since_epoch().count())};
  std::chrono::steady_clock::time_point last_song{};
  bool active = false;
  // Each player's highway (1-4): its copy of the texture and the picture on it.
  struct Player {
    uint64_t hash = 0;
    uint32_t texture = 0;   // the copy's object, 0 none yet; its D3D header after it
    uint32_t data = 0;      // its base level
    std::string shown;      // the picture's file, empty the game's own
    std::string random;     // the random one of this song
    std::chrono::steady_clock::time_point random_at{};
    std::chrono::steady_clock::time_point made_at{};  // its material, at each song's start
  };
  std::array<Player, 4> players;
  bool copies_failed = false;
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

// The folder's pictures and the random one's among them, the darkening: with the state's lock held. False without them.
bool ReadFolderLocked(State& state) {
  const std::string folder = ghwor::GetSettings().highway_folder.Get();
  if (folder.empty()) return false;
  state.folder = std::filesystem::u8path(folder);
  state.global_dim = Lower(ghwor::GetSettings().highway_dim.Get());
  for (const std::string& item : Split(ghwor::GetSettings().highway_image_dims.Get(), '|')) {
    const size_t colon = item.rfind(':');
    if (colon != std::string::npos) state.dims.emplace_back(item.substr(0, colon), Lower(item.substr(colon + 1)));
  }
  std::error_code error;
  if (!std::filesystem::is_directory(state.folder, error)) {
    REXLOG_WARN("[mods] the highway's pictures: no folder {}", folder);
    return false;
  }
  // The pictures switched off in the launcher (DLC > Import, a game's highways): never chosen at random, and the
  // game's own highway when one is the picture chosen.
  const std::vector<std::string> hidden = Split(ghwor::GetSettings().highway_hidden.Get(), '|');
  for (const auto& entry : std::filesystem::directory_iterator(state.folder, error)) {
    const std::string ext = Lower(entry.path().extension().string());
    if (!entry.is_regular_file(error) ||
        !(ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp" || ext == ".tga")) {
      continue;
    }
    const std::u8string name = entry.path().filename().u8string();
    std::string utf8(reinterpret_cast<const char*>(name.data()), name.size());
    if (std::none_of(hidden.begin(), hidden.end(), [&](const std::string& h) { return Lower(h) == Lower(utf8); })) {
      state.all.push_back(std::move(utf8));
    }
  }
  std::sort(state.all.begin(), state.all.end(),
            [](const std::string& x, const std::string& y) { return Lower(x) < Lower(y); });
  // A random one: the folder's pictures, or the favorites there.
  if (Lower(ghwor::GetSettings().highway_random_from.Get()) == "favorites") {
    for (const std::string& favorite : Split(ghwor::GetSettings().highway_favorites.Get(), '|')) {
      auto it = std::find_if(state.all.begin(), state.all.end(),
                             [&](const std::string& n) { return Lower(n) == Lower(favorite); });
      if (it != state.all.end()) state.pool.push_back(*it);
    }
    if (state.pool.empty()) REXLOG_INFO("[mods] the highway's pictures: no favorite in the folder, any picture");
  }
  if (state.pool.empty()) state.pool = state.all;
  return true;
}

void Configure() {
  State& state = TheState();
  std::lock_guard lock(state.mutex);
  const std::string image = ghwor::GetSettings().highway_image.Get();
  // Read for the players' own pictures too (the launcher's none).
  if (!ReadFolderLocked(state) || image.empty()) return;
  if (image != kRandom) {
    const bool there = std::any_of(state.all.begin(), state.all.end(),
                                   [&](const std::string& n) { return Lower(n) == Lower(image); });
    std::error_code error;
    if (!there) {
      const bool file = std::filesystem::is_regular_file(state.folder / std::filesystem::u8path(image), error);
      if (file) {
        REXLOG_INFO("[mods] the highway's picture {} is switched off in the launcher: the game's own", image);
      } else {
        REXLOG_WARN("[mods] the highway's picture {} is not in {}", image, state.folder.string());
      }
      return;
    }
    state.active = true;
    ShowLocked(state, image);
    return;
  }
  if (state.pool.empty()) {
    REXLOG_WARN("[mods] the highway's pictures: none in {}", state.folder.string());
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
    state.all.clear();
    state.pool.clear();
    state.dims.clear();
    state.global_dim.clear();
    state.random = false;
    state.current.clear();
    state.next.clear();
    state.active = false;
  }
  Configure();
  RefreshPlayers();
}

std::vector<std::string> FolderPictures() {
  State& state = TheState();
  std::lock_guard lock(state.mutex);
  return state.all;
}

std::string PicturePath(const std::string& file) {
  if (file.empty() || file.front() == '<') return {};
  State& state = TheState();
  std::lock_guard lock(state.mutex);
  if (state.folder.empty()) return {};
  const std::u8string path = (state.folder / std::filesystem::u8path(file)).generic_u8string();
  return std::string(reinterpret_cast<const char*>(path.data()), path.size());
}

namespace {

// A player's highway shows its user's picture: its own, or the launcher's.
void ShowPlayerLocked(State& state, uint32_t player) {
  State::Player& highway = state.players[player - 1];
  if (!highway.hash) return;
  const std::string choice = player_choices::Picture(player_choices::UserOfPlayer(player));
  std::string file;
  if (choice == player_choices::kRandom) {
    // A new one at each song, as the launcher's: a highway made again within one keeps it.
    const auto now = std::chrono::steady_clock::now();
    if (highway.random.empty() || (!g_hold_song && now - highway.random_at > std::chrono::seconds(3))) {
      highway.random = PickLocked(state, highway.random);
    }
    highway.random_at = now;
    file = highway.random;
  } else if (choice != player_choices::kOriginal) {
    const bool there = !choice.empty() && std::any_of(state.all.begin(), state.all.end(), [&](const std::string& n) {
      return Lower(n) == Lower(choice);
    });
    file = there ? choice : state.current;
  }
  if (highway.shown != file) {
    REXLOG_INFO("[mods] player {}'s highway: {}", player, file.empty() ? "the game's picture" : file);
  }
  highway.shown = file;
  if (file.empty()) {
    native_x_renderer::ReplaceTexture(highway.hash, {}, 1.0f);
  } else {
    native_x_renderer::ReplaceTexture(highway.hash, state.folder / std::filesystem::u8path(file),
                                      BrightnessOf(state, file));
  }
}

constexpr uint32_t kObject = 0x80, kHeader = 0x34;  // copied of the object (its fields end before), a D3D texture's
constexpr uint32_t kD3DTexture = 28;                // the object's pointer to it
constexpr uint32_t kFetch = 28;                     // the header's fetch constant, six words
constexpr uint32_t kDxt45 = 20, kBaseSize = 512 * 1024;  // 512x1024 texels at a byte each

// The four copies of the highway's base level (see the top), from the game's texture; once.
bool MakeCopiesLocked(State& state, uint32_t texture) {
  // The hook's thread is the guest's: its address space, with the physical view (src/fence_stamps.cpp).
  rex::kernel::ThreadState* thread = rex::kernel::ThreadState::Get();
  rex::kernel::GuestAddressSpace* memory = thread ? thread->GetAddressSpace() : nullptr;
  const uint8_t* base = guest_qb::GuestBase();
  const uint32_t header = base ? guest_qb::L32(base, texture + kD3DTexture) : 0;
  if (!memory || !header) return false;
  const uint32_t address = guest_qb::L32(base, header + kFetch + 4);
  const uint32_t size = guest_qb::L32(base, header + kFetch + 8);
  if ((address & 0x3F) != kDxt45 || (size & 0x1FFF) != 511 || ((size >> 13) & 0x1FFF) != 1023) {
    REXLOG_WARN("[mods] the highway's texture is not the one we know (format {}, {}x{}): one picture for every player",
                address & 0x3F, (size & 0x1FFF) + 1, ((size >> 13) & 0x1FFF) + 1);
    return false;
  }
  // The header holds the address the game's code uses (SetTexture makes it the GPU's).
  const uint32_t source = memory->GetPhysicalAddress(address & 0xFFFFF000);
  if (source == UINT32_MAX) {
    REXLOG_WARN("[mods] the highway's texture is not in physical memory ({:08X}): one picture for every player", address);
    return false;
  }
  const uint8_t* pixels = memory->TranslatePhysical<const uint8_t*>(source);
  if (const uint64_t hash = XXH3_64bits(pixels, kBaseSize); hash != kHighwayTexture) {
    REXLOG_WARN("[mods] the highway's texture is not the one we know ({:016X}): one picture for every player", hash);
    return false;
  }
  const uint32_t count = uint32_t(state.players.size());
  const uint32_t data = memory->SystemHeapAlloc(count * kBaseSize, 0x1000, rex::kernel::kSystemHeapPhysical);
  const uint32_t objects = data ? memory->SystemHeapAlloc(count * (kObject + 0x40), 0x20) : 0;
  if (!objects) {
    REXLOG_WARN("[mods] no memory for the players' highway textures: one picture for every player");
    return false;
  }
  for (uint32_t i = 0; i < count; ++i) {
    State::Player& player = state.players[i];
    player.data = data + i * kBaseSize;
    uint8_t* copy = memory->TranslatePhysical<uint8_t*>(memory->GetPhysicalAddress(player.data));
    std::memcpy(copy, pixels, kBaseSize);
    copy[kBaseSize - 1] ^= uint8_t(i + 1);  // the last block's last texels' color, by one step
    player.hash = XXH3_64bits(copy, kBaseSize);
    native_x_renderer::SetTextureCopy(player.hash, kHighwayTexture);  // the `textures` folder's image, by the known hash
    player.texture = objects + i * (kObject + 0x40);
  }
  REXLOG_INFO("[mods] a highway texture for each player ({:016X}, {:016X}, {:016X}, {:016X})", state.players[0].hash,
              state.players[1].hash, state.players[2].hash, state.players[3].hash);
  return true;
}

// A player's texture object and header as the game's are now (they load with the in-game zone, not always at one place),
// with the player's own base level; the mips stay the game's.
void UpdateObjectLocked(const State::Player& player, uint32_t texture) {
  uint8_t* base = guest_qb::GuestBase();
  const uint32_t header = guest_qb::L32(base, texture + kD3DTexture), own_header = player.texture + kObject;
  std::memcpy(base + player.texture, base + texture, kObject);
  std::memcpy(base + own_header, base + header, kHeader);
  guest_qb::S32(base, player.texture + kD3DTexture, own_header);
  guest_qb::S32(base, own_header + kFetch + 4,
                (guest_qb::L32(base, header + kFetch + 4) & 0xFFF) | (player.data & 0xFFFFF000));
}

}  // namespace

std::string PictureOf(uint32_t user) {
  State& state = TheState();
  std::lock_guard lock(state.mutex);
  for (uint32_t player = 1; player <= state.players.size(); ++player) {
    if (state.players[player - 1].hash && player_choices::UserOfPlayer(player) == user) return state.players[player - 1].shown;
  }
  return state.current;
}

void RefreshPlayers() {
  if (!player_choices::On()) return;
  State& state = TheState();
  std::lock_guard lock(state.mutex);
  for (uint32_t player = 1; player <= state.players.size(); ++player) ShowPlayerLocked(state, player);
}

// A player's copy of the highway's texture for its material, its picture on it; 0: the game's own texture.
uint32_t TextureForPlayer(uint32_t player, uint32_t texture) {
  State& state = TheState();
  std::lock_guard lock(state.mutex);
  if (!state.players[0].texture && !state.copies_failed) state.copies_failed = !MakeCopiesLocked(state, texture);
  if (state.copies_failed) return 0;
  UpdateObjectLocked(state.players[player - 1], texture);
  state.players[player - 1].made_at = std::chrono::steady_clock::now();
  ShowPlayerLocked(state, player);
  return state.players[player - 1].texture;
}

bool AtTheRight(uint32_t user) {
  State& state = TheState();
  std::lock_guard lock(state.mutex);
  // The song's highways are made within a moment of each other.
  std::chrono::steady_clock::time_point last{};
  for (const State::Player& highway : state.players) last = std::max(last, highway.made_at);
  int count = 0, place = -1;
  for (uint32_t player = 1; player <= state.players.size(); ++player) {
    if (state.players[player - 1].made_at + std::chrono::seconds(3) < last || last.time_since_epoch().count() == 0) continue;
    if (player_choices::UserOfPlayer(player) == user) place = count;
    ++count;
  }
  return place >= 0 && 2 * place + 1 > count;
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

// [[midasm_hook]] 0x8250E660 (sub_8250E4B0, a material's texture property: r5 = the texture found, [r1 + 84] its name's
// key, r30 = the material; next sub_824C8168 puts it in the material): each player's highway its own copy.
void GHWoRMaterialTextureHook(PPCRegister& r1, PPCRegister& r5, PPCRegister& r30) {
  static const uint32_t kTexture = guest_qb::QbKey("tex\\models\\Highway\\Highway_Guitar_01.dds");
  static const std::array<uint32_t, 4> kMaterials = {
      guest_qb::QbKey("Material_Highway_p1"), guest_qb::QbKey("Material_Highway_p2"),
      guest_qb::QbKey("Material_Highway_p3"), guest_qb::QbKey("Material_Highway_p4")};
  const uint8_t* base = guest_qb::GuestBase();
  if (!base || !r5.u32 || !r30.u32 || guest_qb::L32(base, r1.u32 + 84) != kTexture) return;
  if (!ghwor::player_choices::On() || !native_x_renderer::Renders()) return;
  const auto found = std::find(kMaterials.begin(), kMaterials.end(), guest_qb::L32(base, r30.u32));
  if (found == kMaterials.end()) return;
  if (const uint32_t own = ghwor::highway::TextureForPlayer(uint32_t(found - kMaterials.begin()) + 1, r5.u32)) {
    r5.u64 = own;
  }
}
