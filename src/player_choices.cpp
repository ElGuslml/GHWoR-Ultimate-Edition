// ghwor - each player's own hit window and highway picture (ghwor.player_slots; docs/technical/player-slots.md).
//
// Rows of the players' panel (rex::ui::PlayerBarConfig::rows), on the main menu:
// - Who plays, for the guests (users 1-3): a guest, the first, or one of the launcher's profiles but the one user 0
//   plays with. A profile gives its name (on the card and in the game, kernel.guest_names) and its choices: nothing of
//   its saves, its scores or its achievements, which stay user 0's profile's.
// - The hit window's preset (src/hit_engine.cpp) and the highway's picture (src/highway_images.cpp), each "as in the
//   launcher" until the player chooses.
// A profile's choices are kept in its folder, <profile>\41560883\player_choices.toml (beside the instruments of the
// imported characters); a guest's last until it leaves its place. The panel runs on the UI thread, the game reads on
// its own: one lock, and a count of the changes for whoever keeps a copy.

#include "player_choices.h"

#include "guest_qb.h"
#include "highway_images.h"
#include "keyboard.h"
#include "settings.h"
#include "startup.h"
#if GHWOR_WITH_PROFILES
#include "profile_store.h"
#endif

#include <native_x_renderer/native_x_renderer.h>
#include <rex/hid/input_system.h>
#include <rex/logging/log_category.h>
#include <rex/settings_registry.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <string_view>
#include <utility>

namespace ghwor::player_choices {

namespace {

using Row = rex::ui::GameMenuRow;

constexpr uint8_t kDrumKit = 0x08;  // XINPUT_DEVSUBTYPE_DRUM_KIT: the hit window is the guitars'
constexpr std::array<const char*, 4> kPresets = {"wor", "casual", "precise", "custom"};

struct Texts {
  const char* player;
  const char* guest;
  const char* hit_window;
  std::array<const char*, 4> presets;
  const char* picture;
  const char* original;
  const char* random;
  const char* as_launcher;  // before the launcher's value in parentheses
};

// The game's languages (XLanguage), the presets' names as the launcher's (launcher/game.cpp).
const Texts& TextsFor(uint32_t language) {
  static const Texts kEnglish = {"Player", "Guest", "Hit window", {"Default (WoR)", "Casual", "Precise", "Custom"},
                                 "Highway picture", "Original", "Random", "As in the launcher"};
  static const Texts kGerman = {"Spieler", "Gast", "Trefferfenster", {"Standard (WoR)", "Locker", "Präzise", "Eigene"},
                                "Highway-Bild", "Original", "Zufällig", "Wie im Launcher"};
  static const Texts kFrench = {"Joueur", "Invité", "Fenêtre de frappe",
                                {"Par défaut (WoR)", "Décontracté", "Précis", "Personnalisé"},
                                "Image du highway", "Originale", "Aléatoire", "Comme dans le launcher"};
  static const Texts kSpanish = {"Jugador", "Invitado", "Ventana de golpeo",
                                 {"Predeterminado (WoR)", "Casual", "Preciso", "Personalizado"},
                                 "Fondo del highway", "Original", "Aleatorio", "Como en el launcher"};
  static const Texts kItalian = {"Giocatore", "Ospite", "Finestra di colpo",
                                 {"Predefinito (WoR)", "Casual", "Preciso", "Personalizzato"},
                                 "Sfondo dell'highway", "Originale", "Casuale", "Come nel launcher"};
  switch (language) {
    case 3:
      return kGerman;
    case 4:
      return kFrench;
    case 5:
      return kSpanish;
    case 6:
      return kItalian;
    default:
      return kEnglish;
  }
}

// A profile of the launcher's store.
struct Person {
  std::string id;
  std::string name;
  std::filesystem::path folder;
};

struct Choices {
  std::string profile;  // whose they are: a profile's id, empty for a guest
  std::string name;
  std::filesystem::path file;  // where they are kept, empty: nowhere
  std::string hit_preset;
  std::string picture;
  bool changed = false;  // since they were read or written
};

std::atomic<bool> g_on{false};
std::atomic<uint32_t> g_generation{1};
std::mutex g_mutex;
std::array<Choices, kUsers> g_choices;
std::vector<Person> g_people;  // the profiles the guests choose from

std::filesystem::path FileIn(const std::filesystem::path& profile) {
  return profile / "41560883" / "player_choices.toml";
}

// --- The file: two keys, one a line, as the launcher's options are written.

std::string Quoted(std::string_view value) {
  std::string out = "\"";
  for (const char c : value) {
    if (c == '\\' || c == '"') out += '\\';
    out += c;
  }
  return out + "\"";
}

std::string Unquoted(std::string_view line) {
  const size_t first = line.find('"');
  std::string out;
  for (size_t i = first == std::string_view::npos ? line.size() : first + 1; i < line.size() && line[i] != '"'; ++i) {
    if (line[i] == '\\' && i + 1 < line.size()) ++i;
    out += line[i];
  }
  return out;
}

void Read(Choices& choices) {
  choices.hit_preset.clear();
  choices.picture.clear();
  choices.changed = false;
  std::ifstream in(choices.file, std::ios::binary);
  for (std::string line; std::getline(in, line);) {
    if (line.rfind("hit_preset", 0) == 0) {
      const std::string value = Unquoted(line);
      if (std::find(kPresets.begin(), kPresets.end(), value) != kPresets.end()) choices.hit_preset = value;
    } else if (line.rfind("highway_image", 0) == 0) {
      choices.picture = Unquoted(line);
    }
  }
}

void Write(const Choices& choices) {
  std::error_code error;
  std::filesystem::create_directories(choices.file.parent_path(), error);
  std::filesystem::path temporary = choices.file;
  temporary += ".tmp";
  {
    std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
    out << "# What this profile's player chose in the players' panel of GHWoR's main menu. Empty: as in the launcher.\n"
        << "hit_preset = " << Quoted(choices.hit_preset) << "\n"
        << "highway_image = " << Quoted(choices.picture) << "\n";
    if (!out.flush()) {
      REXLOG_WARN("[players] {} not written: the choices last until the game closes", temporary.string());
      return;
    }
  }
  std::filesystem::rename(temporary, choices.file, error);
  if (error) {
    REXLOG_WARN("[players] {} not replaced ({}): the choices last until the game closes", choices.file.string(),
                error.message());
    std::filesystem::remove(temporary, error);
  }
}

// ---

void Changed() { g_generation.fetch_add(1, std::memory_order_release); }

// The names the game reads for its guests (the SDK's XAM), once a user's changed.
void TellNames() {
  std::string names;
  {
    std::lock_guard lock(g_mutex);
    for (uint32_t user = 1; user < kUsers; ++user) {
      std::string name = g_choices[user].name;
      std::erase(name, '|');
      names += (user > 1 ? "|" : "") + name;
    }
  }
  if (rex::Result<void> set = REX_SETTINGS().SetText(rex::SettingLayer::kTitle, "kernel.guest_names", names); !set) {
    REXLOG_WARN("[players] the guests' names not set: {}", set.error().GetDescription());
  }
}

// A guest plays as a profile (its id), or as nobody (empty): the launcher's choices, or the profile's own.
void PlayAs(uint32_t user, const std::string& profile) {
  {
    std::lock_guard lock(g_mutex);
    if (g_choices[user].profile == profile) return;
    for (const Choices& other : g_choices) {
      if (!profile.empty() && other.profile == profile) return;  // someone else plays as it
    }
    if (!g_choices[user].file.empty() && g_choices[user].changed) Write(g_choices[user]);
    Choices next;
    for (const Person& person : g_people) {
      if (!profile.empty() && person.id == profile) {
        next.profile = person.id;
        next.name = person.name;
        next.file = FileIn(person.folder);
        Read(next);
      }
    }
    REXLOG_INFO("[players] player {} plays as {}", user + 1, next.profile.empty() ? "a guest" : next.name);
    g_choices[user] = std::move(next);
  }
  Changed();
  TellNames();
  highway::RefreshPlayers();
}

std::string LauncherPreset(const Texts& t) {
  const std::string preset = GetSettings().hit_preset.Get();
  const auto found = std::find(kPresets.begin(), kPresets.end(), preset);
  return t.presets[found == kPresets.end() ? 0 : size_t(found - kPresets.begin())];
}

std::string AsLauncher(const Texts& t, const std::string& value) {
  return std::string(t.as_launcher) + " (" + value + ")";
}

std::string WithoutExtension(const std::string& file) {
  const size_t dot = file.rfind('.');
  return dot == std::string::npos ? file : file.substr(0, dot);
}

Row PlayerRow(uint32_t user, const Texts& t) {
  Row row;
  row.kind = Row::Kind::kChoice;
  row.label = t.player;
  row.values.push_back(t.guest);
  std::vector<std::string> ids = {std::string()};
  {
    std::lock_guard lock(g_mutex);
    for (const Person& person : g_people) {
      const bool taken = std::any_of(g_choices.begin(), g_choices.end(), [&](const Choices& other) {
        return &other != &g_choices[user] && other.profile == person.id;
      });
      if (taken) continue;
      ids.push_back(person.id);
      row.values.push_back(person.name);
    }
  }
  row.default_index = 0;
  row.get = [user, ids] {
    std::lock_guard lock(g_mutex);
    const auto found = std::find(ids.begin(), ids.end(), g_choices[user].profile);
    return found == ids.end() ? 0 : int32_t(found - ids.begin());
  };
  row.set = [user, ids](int32_t index) {
    if (index >= 0 && size_t(index) < ids.size()) PlayAs(user, ids[size_t(index)]);
  };
  return row;
}

Row HitWindowRow(uint32_t user, const Texts& t) {
  Row row;
  row.kind = Row::Kind::kChoice;
  row.label = t.hit_window;
  row.values = {AsLauncher(t, LauncherPreset(t))};
  row.values.insert(row.values.end(), t.presets.begin(), t.presets.end());
  row.default_index = 0;
  row.get = [user] {
    const std::string preset = HitPreset(user);
    const auto found = std::find(kPresets.begin(), kPresets.end(), preset);
    return preset.empty() || found == kPresets.end() ? 0 : int32_t(found - kPresets.begin()) + 1;
  };
  row.set = [user](int32_t index) {
    {
      std::lock_guard lock(g_mutex);
      g_choices[user].hit_preset = index <= 0 ? "" : kPresets[size_t(std::min(index, 4)) - 1];
      g_choices[user].changed = true;
    }
    Changed();
  };
  row.shown = [user] {
    rex::hid::IInputSystem* input = InputSystem();
    return !input || input->GetPlayerPlaces().users[user].subtype != kDrumKit;
  };
  return row;
}

}  // namespace

Row PictureRow(uint32_t user, uint32_t language) {
  const Texts& t = TextsFor(language);
  const std::string launcher = GetSettings().highway_image.Get();
  // The launcher's, the game's own, a random one, then the folder's.
  std::vector<std::string> values = {std::string(), kOriginal, kRandom};
  Row row;
  row.kind = Row::Kind::kChoice;
  row.label = t.picture;
  row.values = {AsLauncher(t, launcher.empty()     ? std::string(t.original)
                              : launcher == kRandom ? std::string(t.random)
                                                    : WithoutExtension(launcher)),
                t.original, t.random};
  for (const std::string& file : highway::FolderPictures()) {
    values.push_back(file);
    row.values.push_back(WithoutExtension(file));
  }
  row.default_index = 0;
  row.get = [user, values] {
    const auto found = std::find(values.begin(), values.end(), Picture(user));
    return found == values.end() ? 0 : int32_t(found - values.begin());
  };
  row.set = [user, values](int32_t index) {
    if (index >= 0 && size_t(index) < values.size()) SetPicture(user, values[size_t(index)]);
  };
  row.value_picture = [values, launcher](int32_t index) {
    const std::string file = index <= 0 ? launcher : size_t(index) < values.size() ? values[size_t(index)] : "";
    return highway::PicturePath(file);
  };
  row.picture = [user, launcher] {
    const std::string own = Picture(user);
    return highway::PicturePath(own.empty() ? launcher : own);
  };
  return row;
}

void Register() {
#if GHWOR_WITH_PROFILES
  const launcher::profiles::Store store = launcher::profiles::Load();
  std::lock_guard lock(g_mutex);
  // User 0's are its profile's, the one the game plays with (src/startup.cpp).
  const std::filesystem::path own = SettingValue<std::filesystem::path>("kernel.profile_root", {});
  if (!own.empty()) {
    g_choices[0].file = FileIn(own);
    Read(g_choices[0]);
  }
  for (const launcher::profiles::Profile& profile : store.profiles) {
    std::error_code error;
    if (!own.empty() && std::filesystem::equivalent(profile.folder, own, error)) {
      g_choices[0].profile = profile.id;
      continue;
    }
    g_people.push_back({profile.id, profile.name, profile.folder});
  }
  std::sort(g_people.begin(), g_people.end(), [](const Person& a, const Person& b) { return a.name < b.name; });
  REXLOG_INFO("[players] {} profiles to play as; player 1's hit window: {}, highway picture: {}", g_people.size(),
              g_choices[0].hit_preset.empty() ? "the launcher's" : g_choices[0].hit_preset,
              g_choices[0].picture.empty() ? "the launcher's" : g_choices[0].picture);
#endif
  g_on.store(true, std::memory_order_release);
  Changed();
}

bool On() { return g_on.load(std::memory_order_acquire); }

std::vector<Row> Rows(uint32_t user, uint32_t language) {
  std::vector<Row> rows;
  if (user >= kUsers) return rows;
  const Texts& t = TextsFor(language);
  bool people = false;
  {
    std::lock_guard lock(g_mutex);
    people = !g_people.empty();
  }
  if (user != 0 && people) rows.push_back(PlayerRow(user, t));
  rows.push_back(HitWindowRow(user, t));
  // NativeXRenderer draws the pictures (nothing on the Xenos path).
  if (native_x_renderer::Renders() && !highway::FolderPictures().empty()) rows.push_back(PictureRow(user, language));
  return rows;
}

void Save(uint32_t user) {
  if (user >= kUsers) return;
  std::lock_guard lock(g_mutex);
  Choices& choices = g_choices[user];
  if (!choices.changed) return;
  choices.changed = false;
  REXLOG_INFO("[players] player {}{}: hit window {}, highway picture {}", user + 1,
              choices.name.empty() ? "" : " (" + choices.name + ")",
              choices.hit_preset.empty() ? "the launcher's" : choices.hit_preset,
              choices.picture.empty() ? "the launcher's" : choices.picture);
  if (!choices.file.empty()) Write(choices);
}

uint32_t UserOfPlayer(uint32_t player) {
  constexpr uint32_t kPlayerTable = 0x828BC514;  // the player infos, a pointer each
  constexpr uint32_t kController = 8;            // "controller" (sub_821F3B40 registers the fields by name)
  constexpr uint32_t kBotPlay = 216, kBotOriginalController = 232;
  const uint8_t* base = guest_qb::GuestBase();
  const uint32_t table = base && player >= 1 && player <= 8 ? guest_qb::L32(base, kPlayerTable) : 0;
  const uint32_t info = table ? guest_qb::L32(base, table + 4 * (player - 1)) : 0;
  if (!info) return kUsers;
  // The debug menu's bot plays on a controller of its own: whose place it has, as the game's get_actual_controller.
  const bool bot = guest_qb::L32(base, info + kBotPlay) != 0;
  return std::min(guest_qb::L32(base, info + (bot ? kBotOriginalController : kController)), kUsers);
}

std::string NameOf(uint32_t user) {
  std::lock_guard lock(g_mutex);
  return user < kUsers ? g_choices[user].name : std::string();
}

void Left(uint32_t user) {
  if (user == 0 || user >= kUsers) return;
  Save(user);
  bool named = false;
  {
    std::lock_guard lock(g_mutex);
    named = !g_choices[user].name.empty();
    g_choices[user] = {};
  }
  Changed();
  if (named) TellNames();
}

std::string HitPreset(uint32_t user) {
  if (!On() || user >= kUsers) return {};
  std::lock_guard lock(g_mutex);
  return g_choices[user].hit_preset;
}

std::string Picture(uint32_t user) {
  if (!On() || user >= kUsers) return {};
  std::lock_guard lock(g_mutex);
  return g_choices[user].picture;
}

void SetPicture(uint32_t user, const std::string& picture) {
  if (user >= kUsers) return;
  {
    std::lock_guard lock(g_mutex);
    g_choices[user].picture = picture;
    g_choices[user].changed = true;
  }
  Changed();
  highway::RefreshPlayers();
}

uint32_t Generation() { return g_generation.load(std::memory_order_acquire); }

}  // namespace ghwor::player_choices
