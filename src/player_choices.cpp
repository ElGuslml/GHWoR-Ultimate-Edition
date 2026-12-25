// ghwor - each player's own hit window, notes' colours and highway picture (ghwor.player_slots;
// docs/technical/player-slots.md).
//
// Rows of the players' panel (rex::ui::PlayerBarConfig::rows), on the main menu:
// - Who plays, for the guests (users 1-3): a guest, the first, or one of the launcher's profiles but the one user 0
//   plays with. A profile gives its name (on the card and in the game, kernel.guest_names) and its choices: nothing of
//   its saves, its scores or its achievements, which stay user 0's profile's.
// - The hit window's preset (src/hit_engine.cpp), the notes' colours (src/player_gem_colors.cpp) and the highway's
//   picture (src/highway_images.cpp), each "as in the launcher" until the player chooses.
// - A player alone (SetPlayers) has none of its own: the rows are the launcher's settings, without "as in the launcher",
//   and are written into its options file as the highway menu's (src/ingame_menu.cpp).
// A profile's choices are kept in its folder, <profile>\41560883\player_choices.toml (beside the instruments of the
// imported characters); a guest's last until it leaves its place. The panel runs on the UI thread, the game reads on
// its own: one lock, and a count of the changes for whoever keeps a copy.

#include "player_choices.h"

#include "gem_color_profile.h"  // the launcher's (recomp_launcher/include)
#include "gem_colors.h"
#include "guest_qb.h"
#include "highway_images.h"
#include "ingame_menu.h"
#include "keyboard.h"
#include "player_gem_colors.h"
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
#include <map>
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
  const char* note_colors;
  std::array<const char*, 12> color_sets;  // gem_color_profile.h's kPresets, in their order
};

// The game's languages (XLanguage), the presets' names as the launcher's (launcher/game.cpp).
const Texts& TextsFor(uint32_t language) {
  static const Texts kEnglish = {"Player", "Guest", "Hit window", {"Default (WoR)", "Casual", "Precise", "Custom"},
                                 "Highway picture", "Original", "Random", "As in the launcher", "Note colors",
                                 {"Pink", "Pastel", "Dark", "Outline", "Black", "Stealth", "Solid gold", "Platinum",
                                  "Diabolic", "Toxic waste", "Old glory", "Eggs and bacon"}};
  static const Texts kGerman = {"Spieler", "Gast", "Trefferfenster", {"Standard (WoR)", "Locker", "Präzise", "Eigene"},
                                "Highway-Bild", "Original", "Zufällig", "Wie im Launcher", "Notenfarben",
                                {"Rosa", "Pastell", "Dunkel", "Umriss", "Schwarz", "Stealth", "Massivgold", "Platin",
                                 "Diabolisch", "Giftmüll", "Old Glory", "Eier und Speck"}};
  static const Texts kFrench = {"Joueur", "Invité", "Fenêtre de frappe",
                                {"Par défaut (WoR)", "Décontracté", "Précis", "Personnalisé"},
                                "Image du highway", "Originale", "Aléatoire", "Comme dans le launcher", "Couleurs des notes",
                                {"Rose", "Pastel", "Sombre", "Contour", "Noir", "Furtif", "Or massif", "Platine",
                                 "Diabolique", "Déchets toxiques", "Old Glory", "Œufs au bacon"}};
  static const Texts kSpanish = {"Jugador", "Invitado", "Ventana de golpeo",
                                 {"Predeterminado (WoR)", "Casual", "Preciso", "Personalizado"},
                                 "Fondo del highway", "Original", "Aleatorio", "Como en el launcher", "Colores de las notas",
                                 {"Rosa", "Pastel", "Oscuro", "Contorno", "Negro", "Sigilo", "Oro macizo", "Platino",
                                  "Diabólico", "Desecho tóxico", "Old Glory", "Huevos con tocino"}};
  static const Texts kItalian = {"Giocatore", "Ospite", "Finestra di colpo",
                                 {"Predefinito (WoR)", "Casual", "Preciso", "Personalizzato"},
                                 "Sfondo dell'highway", "Originale", "Casuale", "Come nel launcher", "Colori delle note",
                                 {"Rosa", "Pastello", "Scuro", "Contorno", "Nero", "Furtivo", "Oro massiccio",
                                  "Platino", "Diabolico", "Rifiuti tossici", "Old Glory", "Uova e pancetta"}};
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
  std::string note_colors;
  bool changed = false;  // since they were read or written
};

std::atomic<bool> g_on{false};
std::atomic<uint32_t> g_generation{1};
std::mutex g_mutex;
std::array<Choices, kUsers> g_choices;
std::vector<Person> g_people;  // the profiles the guests choose from
std::atomic<bool> g_alone{true};
std::map<std::string, std::string> g_launchers;  // the launcher's options changed here: name -> value, to be written

std::filesystem::path FileIn(const std::filesystem::path& profile) {
  return profile / "41560883" / "player_choices.toml";
}

// --- The file: three keys, one a line, as the launcher's options are written.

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
  choices.note_colors.clear();
  choices.changed = false;
  std::ifstream in(choices.file, std::ios::binary);
  for (std::string line; std::getline(in, line);) {
    if (line.rfind("hit_preset", 0) == 0) {
      const std::string value = Unquoted(line);
      if (std::find(kPresets.begin(), kPresets.end(), value) != kPresets.end()) choices.hit_preset = value;
    } else if (line.rfind("highway_image", 0) == 0) {
      choices.picture = Unquoted(line);
    } else if (line.rfind("note_colors", 0) == 0) {
      choices.note_colors = Unquoted(line);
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
        << "highway_image = " << Quoted(choices.picture) << "\n"
        << "note_colors = " << Quoted(choices.note_colors) << "\n";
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

// A choice (one of Choices' three): a player's own, or the launcher's setting by a player alone. `value` empty: as in the
// launcher.
void Choose(uint32_t user, std::string Choices::* own, const std::string& value, rex::Setting<std::string>& setting,
            const char* launcher_name) {
  const bool alone = g_alone.load(std::memory_order_acquire);
  if (alone && !value.empty()) {
    const std::string launchers = value == kOriginal ? std::string() : value;
    if (rex::Result<void> set = setting.Set(launchers); !set) {
      REXLOG_WARN("[players] {} not changed: {}", launcher_name, set.error().GetDescription());
      return;
    }
    std::lock_guard lock(g_mutex);
    g_launchers[launcher_name] = Quoted(launchers);
  }
  std::lock_guard lock(g_mutex);
  Choices& choices = g_choices[user];
  const std::string& kept = alone ? std::string() : value;
  if (choices.*own == kept) return;
  choices.*own = kept;
  choices.changed = true;
}

// What a player's row shows: the launcher's value for a player alone, else its own, empty for "as in the launcher".
std::string Shown(const std::string& own, const std::string& launcher) {
  if (!g_alone.load(std::memory_order_acquire)) return own;
  return launcher.empty() ? std::string(kOriginal) : launcher;
}
static_assert(std::string_view(kOriginal) == gem_colors::kGameColors);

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

int32_t IndexOf(const std::vector<std::string>& values, const std::string& value) {
  const auto found = std::find(values.begin(), values.end(), value);
  return found == values.end() ? 0 : int32_t(found - values.begin());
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
  std::vector<std::string> values(kPresets.begin(), kPresets.end());
  row.values.assign(t.presets.begin(), t.presets.end());
  if (!g_alone) {
    values.insert(values.begin(), std::string());
    row.values.insert(row.values.begin(), AsLauncher(t, LauncherPreset(t)));
  }
  row.default_index = 0;
  row.get = [user, values] { return IndexOf(values, Shown(HitPreset(user), GetSettings().hit_preset.Get())); };
  row.set = [user, values](int32_t index) {
    if (index < 0 || size_t(index) >= values.size()) return;
    Choose(user, &Choices::hit_preset, values[size_t(index)], GetSettings().hit_preset, "ghwor_hit_preset");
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
  // The launcher's (not for a player alone), the game's own, a random one, then the folder's.
  std::vector<std::string> values = {kOriginal, kRandom};
  Row row;
  row.kind = Row::Kind::kChoice;
  row.label = t.picture;
  row.values = {t.original, t.random};
  if (!g_alone) {
    values.insert(values.begin(), std::string());
    row.values.insert(row.values.begin(), AsLauncher(t, launcher.empty()     ? std::string(t.original)
                                                        : launcher == kRandom ? std::string(t.random)
                                                                              : WithoutExtension(launcher)));
  }
  for (const std::string& file : highway::FolderPictures()) {
    values.push_back(file);
    row.values.push_back(WithoutExtension(file));
  }
  row.default_index = 0;
  row.get = [user, values] { return IndexOf(values, Shown(Picture(user), GetSettings().highway_image.Get())); };
  row.set = [user, values](int32_t index) {
    if (index >= 0 && size_t(index) < values.size()) SetPicture(user, values[size_t(index)]);
  };
  row.value_picture = [values, launcher](int32_t index) {
    const std::string file = index >= 0 && size_t(index) < values.size() ? values[size_t(index)] : std::string();
    return highway::PicturePath(file.empty() ? launcher : file);
  };
  row.picture = [user] {
    const std::string own = Picture(user);
    return highway::PicturePath(own.empty() ? GetSettings().highway_image.Get() : own);
  };
  return row;
}

Row NoteColorsRow(uint32_t user, uint32_t language) {
  static_assert(std::tuple_size_v<decltype(Texts::color_sets)> == std::size(::gem_colors::kPresets));
  const Texts& t = TextsFor(language);
  const std::string launcher = gem_colors::LauncherChoice();
  // The launcher's (not for a player alone), the game's own, the player's profiles, then the disc's sets.
  std::vector<std::string> values = {gem_colors::kGameColors};
  std::vector<std::string> names = {t.original};
  std::vector<std::string> pictures = {gem_colors::GamePicture()};
  std::string launchers = t.original;
  for (gem_colors::Listed& listed : gem_colors::List()) {
    std::string name = listed.name.empty() ? std::string(t.color_sets[listed.preset]) : std::move(listed.name);
    if (listed.choice == launcher) launchers = name;
    values.push_back(std::move(listed.choice));
    names.push_back(std::move(name));
    pictures.push_back(std::move(listed.picture));
  }
  if (!g_alone) {
    values.insert(values.begin(), std::string());
    names.insert(names.begin(), AsLauncher(t, launchers));
    pictures.insert(pictures.begin(), gem_colors::LauncherPicture());
  }
  Row row;
  row.kind = Row::Kind::kChoice;
  row.label = t.note_colors;
  row.values = std::move(names);
  row.default_index = 0;
  const auto index_of = [user, values] {
    return IndexOf(values, Shown(NoteColors(user), GetSettings().gem_colors.Get()));
  };
  row.get = index_of;
  row.set = [user, values](int32_t index) {
    if (index >= 0 && size_t(index) < values.size()) SetNoteColors(user, values[size_t(index)]);
  };
  row.value_picture = [pictures](int32_t index) {
    return index >= 0 && size_t(index) < pictures.size() ? pictures[size_t(index)] : std::string();
  };
  row.picture = [pictures, index_of] { return pictures[size_t(index_of())]; };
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
  REXLOG_INFO("[players] {} profiles to play as; player 1's hit window: {}, note colors: {}, highway picture: {}",
              g_people.size(), g_choices[0].hit_preset.empty() ? "the launcher's" : g_choices[0].hit_preset,
              g_choices[0].note_colors.empty() ? "the launcher's" : g_choices[0].note_colors,
              g_choices[0].picture.empty() ? "the launcher's" : g_choices[0].picture);
#endif
  g_on.store(true, std::memory_order_release);
  Changed();
}

bool On() { return g_on.load(std::memory_order_acquire); }

void SetPlayers(uint32_t count) {
  if (!On() || !count || g_alone.exchange(count == 1, std::memory_order_acq_rel) == (count == 1)) return;
  REXLOG_INFO("[players] {}", count == 1 ? "one player: the launcher's choices" : "several players: each their own");
  Changed();
  highway::RefreshPlayers();
}

uint32_t PlayersInGame() {
  constexpr uint32_t kPlayerCount = 0x828BC510, kPlayerTable = 0x828BC514;
  constexpr uint32_t kInGame = 156, kLocal = 1284;  // in_game, is_local_client
  const uint8_t* base = guest_qb::GuestBase();
  const uint32_t table = base ? guest_qb::L32(base, kPlayerTable) : 0;
  if (!table) return 0;
  uint32_t count = 0;
  for (uint32_t i = 0; i < std::min(guest_qb::L32(base, kPlayerCount), 8u); ++i) {
    const uint32_t info = guest_qb::L32(base, table + 4 * i);
    if (info && guest_qb::L32(base, info + kInGame) == 1 && guest_qb::L32(base, info + kLocal) == 1) ++count;
  }
  return count;
}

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
  if (player_gem_colors::Ready()) rows.push_back(NoteColorsRow(user, language));
  // NativeXRenderer draws the pictures (nothing on the Xenos path).
  if (native_x_renderer::Renders() && !highway::FolderPictures().empty()) rows.push_back(PictureRow(user, language));
  return rows;
}

void Save(uint32_t user) {
  if (user >= kUsers) return;
  std::map<std::string, std::string> launchers;
  {
    std::lock_guard lock(g_mutex);
    launchers.swap(g_launchers);
  }
  if (!launchers.empty()) ingame_menu::SaveOptions(std::move(launchers));
  std::lock_guard lock(g_mutex);
  Choices& choices = g_choices[user];
  if (!choices.changed) return;
  choices.changed = false;
  REXLOG_INFO("[players] player {}{}: hit window {}, note colors {}, highway picture {}", user + 1,
              choices.name.empty() ? "" : " (" + choices.name + ")",
              choices.hit_preset.empty() ? "the launcher's" : choices.hit_preset,
              choices.note_colors.empty() ? "the launcher's" : choices.note_colors,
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
  if (!On() || g_alone || user >= kUsers) return {};
  std::lock_guard lock(g_mutex);
  return g_choices[user].hit_preset;
}

std::string Picture(uint32_t user) {
  if (!On() || g_alone || user >= kUsers) return {};
  std::lock_guard lock(g_mutex);
  return g_choices[user].picture;
}

void SetPicture(uint32_t user, const std::string& picture) {
  if (user >= kUsers) return;
  const std::string before = GetSettings().highway_image.Get();
  Choose(user, &Choices::picture, picture, GetSettings().highway_image, "ghwor_highway_image");
  Changed();
  // The launcher's is everyone's: read again as the highway menu does.
  if (GetSettings().highway_image.Get() != before) {
    highway::Reconfigure();
  } else {
    highway::RefreshPlayers();
  }
}

std::string NoteColors(uint32_t user) {
  if (!On() || g_alone || user >= kUsers) return {};
  std::lock_guard lock(g_mutex);
  return g_choices[user].note_colors;
}

void SetNoteColors(uint32_t user, const std::string& choice) {
  if (user >= kUsers) return;
  Choose(user, &Choices::note_colors, choice, GetSettings().gem_colors, "ghwor_gem_colors");
  Changed();
}

void LauncherChanged() { Changed(); }

uint32_t Generation() { return g_generation.load(std::memory_order_acquire); }

}  // namespace ghwor::player_choices
