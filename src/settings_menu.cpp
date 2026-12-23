// ghwor - the launcher's settings inside the game (ghwor.settings_menu; docs/technical/settings-menu.md).
//
// One menu for what is everyone's (a player's own is in the players' panel, src/player_choices.cpp): the SDK's settings
// menu (rex::ui::GameMenuConfig with sections, over the whole window), opened
// - by START and BACK held together for a second, on any screen. START waits a moment for BACK, since the game acts on it
//   (it pauses, it chooses); BACK waits too but in a song, where it is Star Power. In a song the game is paused first, by
//   its own START; nothing opens in one that cannot pause (online with others, a cutscene).
// - by F1, and by our item in the game's Options (ghwor_open_settings, src/imported_scripts.cpp).
//
// The rows are the launcher's: its tables of switches and choices (launcher/game.h), with its own texts in the five
// languages (launcher/game.cpp and the launcher's texts.cpp, compiled into the game too). A change is written into the
// launcher's options file when the menu closes, under the launcher's names. What the game reads again takes it at once
// (kNow) or in the next song (kNextSong); what it reads once as it starts is only written (kRestart), its setting left
// alone: a renderer half on the new value is worse than one on the old.

#include "settings_menu.h"

#include "custom_settings.h"
#include "guest_qb.h"
#include "ingame_menu.h"
#include "player_choices.h"
#include "players.h"
#include "settings.h"
#include "startup.h"
#include "widescreen.h"

#include "game.h"   // launcher/
#include "texts.h"  // recomp_launcher/src/core/

#include <native_x_renderer/native_x_renderer.h>
#include <rex/hid/pad.h>
#include <rex/input_keys.h>
#include <rex/logging/log_category.h>
#include <rex/settings_registry.h>
#include <rex/ui/game_menu.h>
#include <rex/ui/ui_event.h>
#include <rex/ui/ui_system.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdlib>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// A PS5's names of the buttons, as in the game menu.
#ifdef __PROSPERO__
#define PAD_START "OPTIONS"
#define PAD_BACK "TOUCH PAD"
#else
#define PAD_START "START"
#define PAD_BACK "BACK"
#endif

namespace ghwor::settings_menu {

namespace {

namespace game = launcher::game;
using Row = rex::ui::GameMenuRow;
using Section = rex::ui::GameMenuSection;
using ingame_menu::Highway;

std::atomic<rex::ui::IUISystem*> g_ui{nullptr};

// --- The game's state, from guest memory only (the input thread asks with its lock held).

int32_t GetInt(const std::string& name) {
  const uint8_t* base = guest_qb::GuestBase();
  const uint32_t node = base ? guest_qb::GlobalNode(base, guest_qb::QbKey(name)) : 0;
  return node ? int32_t(guest_qb::L32(base, node + 12)) : 0;
}

void SetInt(const std::string& name, uint32_t value) {
  uint8_t* base = guest_qb::GuestBase();
  if (const uint32_t node = base ? guest_qb::GlobalNode(base, guest_qb::QbKey(name)) : 0) {
    guest_qb::S32(base, node + 12, value);
  }
}

// From a song's start to its end, the pause included.
bool InSong() { return GetInt("playing_song") == 1; }

// Party Play: its songs go on without whoever stops playing, and START there is one player's own menu.
bool PartyPlay() {
  static const uint32_t kFreeplay = guest_qb::QbKey("freeplay");
  return uint32_t(GetInt("game_mode")) == kFreeplay;
}

bool OnlineWithOthers() { return GetInt("is_network_game") != 0 && GetInt("ghwor_cs_local") != 1; }

bool MayOpen() {
  const uint8_t* base = guest_qb::GuestBase();
  // The scripts loaded, and the first press (the profile's, src/players.cpp) made.
  if (!base || !guest_qb::GlobalNode(base, guest_qb::QbKey("ghwor_settings_open")) || !PressWindowDone()) return false;
  return !LoadingShown() && GetInt("is_changing_levels") == 0 && !(InSong() && OnlineWithOthers());
}

bool Ready() { return !InSong() || PartyPlay() || ingame_menu::SongPaused(); }

// The card that tells of the menu, on every screen it opens on but over a song being played: there it is in the pause.
bool Hint() { return MayOpen() && (!InSong() || ingame_menu::SongPaused()); }

uint16_t Withheld() {
  return InSong() && !ingame_menu::SongPaused() ? uint16_t(rex::hid::kPadStart)
                                                : uint16_t(rex::hid::kPadStart | rex::hid::kPadBack);
}

// --- Texts of the menu's own; the rows' are the launcher's.

struct Texts {
  const char* title;
  const char* highway;
  const char* gameplay;
  const char* bands;
  const char* graphics;
  const char* highway_sub;
  const char* own_sub;  // with ghwor.player_slots: where a player's own are
  const char* bands_sub;
  const char* bands_none;
  const char* background;
  const char* shape;
  const char* look;
  const char* effects;
  const char* hit_window;
  const char* notes;
  const char* lyrics;
  const char* screen_effects;
  const char* image;
  const char* now;
  const char* next_song;
  const char* restart;
  const char* item_help;  // Options'
};

const Texts& TextsFor(uint32_t language) {
  static const Texts kEnglish = {
      "Settings", "Highway", "Gameplay", "Songs' bands", "Graphics",
      "In a song's pause, " PAD_BACK " opens these with the highway in view.",
      "For everyone. Each player can choose their own hit window and picture in their panel: " PAD_BACK " held on the main menu.",
      "The bands and guests of the songs of other Guitar Hero games, from the characters you imported.",
      "Nothing here yet: import another Guitar Hero game's characters in the launcher.",
      "BACKGROUND", "SHAPE", "LOOK", "NOTE EFFECTS", "HIT WINDOW", "NOTES", "LYRICS", "SCREEN EFFECTS", "IMAGE",
      "Applies at once", "From the next song", "The next time you open the game",
      "THE LAUNCHER'S SETTINGS. ANYWHERE: HOLD " PAD_START " + " PAD_BACK ""};
  static const Texts kGerman = {
      "Einstellungen", "Highway", "Spielweise", "Bands der Songs", "Grafik",
      "In der Pause eines Songs öffnet " PAD_BACK " diese Werte mit Blick auf den Highway.",
      "Für alle. Jeder Spieler kann sein eigenes Trefferfenster und Bild in seinem Feld wählen: " PAD_BACK " im Hauptmenü halten.",
      "Die Bands und Gäste der Songs anderer Guitar-Hero-Spiele, aus den importierten Charakteren.",
      "Noch nichts: Importiere im Launcher die Charaktere eines anderen Guitar Hero.",
      "HINTERGRUND", "FORM", "AUSSEHEN", "NOTENEFFEKTE", "TREFFERFENSTER", "NOTEN", "SONGTEXT", "BILDEFFEKTE", "BILD",
      "Gilt sofort", "Ab dem nächsten Song", "Beim nächsten Start des Spiels",
      "DIE EINSTELLUNGEN DES LAUNCHERS. ÜBERALL: " PAD_START " + " PAD_BACK " HALTEN"};
  static const Texts kFrench = {
      "Réglages", "Highway", "Jeu", "Groupes des chansons", "Graphismes",
      "Dans la pause d'une chanson, " PAD_BACK " les ouvre avec le highway en vue.",
      "Pour tout le monde. Chaque joueur peut choisir sa fenêtre de frappe et son image dans son panneau : " PAD_BACK " maintenu "
      "dans le menu principal.",
      "Les groupes et les invités des chansons des autres Guitar Hero, parmi les personnages importés.",
      "Rien pour l'instant : importez dans le launcher les personnages d'un autre Guitar Hero.",
      "FOND", "FORME", "ASPECT", "EFFETS DES NOTES", "FENÊTRE DE FRAPPE", "NOTES", "PAROLES", "EFFETS D'ÉCRAN", "IMAGE",
      "S'applique aussitôt", "Dès la prochaine chanson", "Au prochain lancement du jeu",
      "LES RÉGLAGES DU LAUNCHER. PARTOUT : MAINTENIR " PAD_START " + " PAD_BACK ""};
  static const Texts kSpanish = {
      "Ajustes", "Highway", "Jugabilidad", "Bandas de las canciones", "Gráficos",
      "En la pausa de una canción, " PAD_BACK " los abre con el highway a la vista.",
      "Para todos. Cada jugador puede elegir su ventana de golpeo y su fondo en su panel: " PAD_BACK " mantenido en el menú "
      "principal.",
      "Las bandas y los invitados de las canciones de otros Guitar Hero, con los personajes que importaste.",
      "Todavía no hay nada: importa en el launcher los personajes de otro Guitar Hero.",
      "FONDO", "FORMA", "ASPECTO", "EFECTOS DE LAS NOTAS", "VENTANA DE GOLPEO", "NOTAS", "LETRA", "EFECTOS DE PANTALLA",
      "IMAGEN", "Se aplica al momento", "Desde la próxima canción", "La próxima vez que abras el juego",
      "LOS AJUSTES DEL LAUNCHER. EN CUALQUIER SITIO: MANTÉN " PAD_START " + " PAD_BACK ""};
  static const Texts kItalian = {
      "Impostazioni", "Highway", "Gioco", "Band dei brani", "Grafica",
      "Nella pausa di un brano, " PAD_BACK " le apre con l'highway in vista.",
      "Per tutti. Ogni giocatore può scegliere la sua finestra di colpo e il suo sfondo nel suo pannello: " PAD_BACK " tenuto "
      "premuto nel menu principale.",
      "Le band e gli ospiti dei brani degli altri Guitar Hero, dai personaggi importati.",
      "Ancora niente: importa nel launcher i personaggi di un altro Guitar Hero.",
      "SFONDO", "FORMA", "ASPETTO", "EFFETTI DELLE NOTE", "FINESTRA DI COLPO", "NOTE", "TESTO", "EFFETTI SCHERMO",
      "IMMAGINE", "Si applica subito", "Dal prossimo brano", "Alla prossima apertura del gioco",
      "LE IMPOSTAZIONI DEL LAUNCHER. OVUNQUE: TIENI PREMUTI " PAD_START " + " PAD_BACK ""};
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

// --- The launcher's options (the UI thread, while the menu is open).

std::map<std::string, std::string> g_file;     // the options file as the menu opened, each value as text
std::map<std::string, std::string> g_changed;  // what to write, as TOML

enum class When { kNow, kNextSong, kRestart };

// The SDK's name of a launcher option.
std::string SettingName(const std::string& key) {
  constexpr std::string_view kOurs = "ghwor_", kRenderers = "native_x_renderer_";
  if (key.starts_with(kOurs)) return "ghwor." + key.substr(kOurs.size());
  if (key.starts_with(kRenderers)) return "native_x_renderer." + key.substr(kRenderers.size());
  return key;
}

std::string Value(const std::string& key, const std::string& fallback) {
  if (const auto found = g_file.find(key); found != g_file.end()) return found->second;
  if (rex::Result<rex::SettingBase*> setting = REX_SETTINGS().Find(SettingName(key))) return (*setting)->GetText();
  return fallback;
}

void Set(const std::string& key, const std::string& value, bool quoted, When when, void (*apply)()) {
  if (when != When::kRestart) {
    if (rex::Result<void> set = REX_SETTINGS().SetText(SettingName(key), value); !set) {
      REXLOG_WARN("[settings menu] {} not changed: {}", key, set.error().GetDescription());
      return;
    }
  }
  g_file[key] = value;
  g_changed[key] = quoted ? "\"" + value + "\"" : value;
  if (apply) apply();
}

bool SameValue(const std::string& a, const std::string& b) {
  if (a == b) return true;
  if (a.empty() || b.empty()) return false;
  char *end_a = nullptr, *end_b = nullptr;
  const double x = std::strtod(a.c_str(), &end_a), y = std::strtod(b.c_str(), &end_b);
  return !*end_a && !*end_b && x == y;
}

// The launcher's help of a choice: a text, or "all|the first value|the second...", what each one does.
std::pair<std::string, std::vector<std::string>> SplitHelp(const char* help) {
  std::vector<std::string> parts;
  std::string_view rest = help ? help : "";
  for (size_t at; (at = rest.find('|')) != std::string_view::npos; rest.remove_prefix(at + 1)) {
    parts.emplace_back(rest.substr(0, at));
  }
  parts.emplace_back(rest);
  std::string all = std::move(parts.front());
  parts.erase(parts.begin());
  return {std::move(all), std::move(parts)};
}

// A switch on, or a choice away from its default (the perspective, for the notes' speed).
bool IsOn(const std::string& key) {
  for (const game::Choice& choice : game::kChoices) {
    if (key == choice.cvar) return !SameValue(Value(key, choice.default_value), choice.default_value);
  }
  for (const game::Toggle& toggle : game::kToggles) {
    if (key == toggle.cvar) return Value(key, toggle.default_value ? "true" : "false") == "true";
  }
  return true;
}

// Whether the launcher would have a choice's row open.
bool ChoiceShown(const game::Choice& choice) {
  if (choice.needs && !IsOn(choice.needs)) return false;
  // Governed by a preset: the player's own only with Custom.
  if (choice.preset && Value(choice.preset, "") != game::kPresetCustom) return false;
  if (!choice.shown_row) return true;
  const std::string shown = "|" + std::string(choice.shown_values) + "|";
  return shown.find("|" + Value(choice.shown_row, "") + "|") != std::string::npos;
}

Row Group(const char* label) {
  Row row;
  row.kind = Row::Kind::kGroup;
  row.label = label;
  return row;
}

// Rows from the launcher's tables and texts.
class Builder {
 public:
  Builder(uint32_t language, const Texts& t) : t_(t), texts_(game::GameTextsFor(language)) {}

  const char* WhenText(When when) const {
    return when == When::kNow ? t_.now : when == When::kNextSong ? t_.next_song : t_.restart;
  }

  // One of `values` (raw, as the options file has them), shown as `names`.
  Row Choice(const std::string& key, std::vector<std::string> values, std::vector<std::string> names,
             const std::string& default_value, bool quoted, const char* label, const char* hint, const char* help,
             When when, void (*apply)() = nullptr) const {
    Row row;
    row.kind = Row::Kind::kChoice;
    row.label = label;
    row.hint = hint ? hint : "";
    row.when = WhenText(when);
    auto [all, each] = SplitHelp(help ? help : hint);
    row.help = std::move(all);
    if (!each.empty()) {
      row.value_help = [each = std::move(each)](int32_t index) {
        return index >= 0 && size_t(index) < each.size() ? each[size_t(index)] : std::string();
      };
    }
    row.values = std::move(names);
    const auto index_of = [values](const std::string& value) {
      const auto found =
          std::find_if(values.begin(), values.end(), [&](const std::string& v) { return SameValue(v, value); });
      return found == values.end() ? -1 : int32_t(found - values.begin());
    };
    row.default_index = index_of(default_value);
    row.get = [key, default_value, index_of] {
      const int32_t index = index_of(Value(key, default_value));
      return index >= 0 ? index : std::max(0, index_of(default_value));
    };
    row.set = [key, values, quoted, when, apply](int32_t index) {
      if (index >= 0 && size_t(index) < values.size()) Set(key, values[size_t(index)], quoted, when, apply);
    };
    return row;
  }

  // A row of the launcher's tables by its key, shown where the launcher would have it open.
  Row Option(std::string_view key, When when, void (*apply)() = nullptr) const {
    for (size_t i = 0; i < game::kToggles.size(); ++i) {
      const game::Toggle& toggle = game::kToggles[i];
      if (key != toggle.cvar) continue;
      Row row;
      row.kind = Row::Kind::kSwitch;
      row.label = texts_.toggles[2 * i];
      row.hint = texts_.toggles[2 * i + 1];
      row.help = texts_.toggle_help[i] ? texts_.toggle_help[i] : texts_.toggles[2 * i + 1];
      row.when = WhenText(when);
      const std::string name = toggle.cvar;
      const bool on = toggle.default_value;
      row.default_index = on ? 1 : 0;
      row.get = [name, on] { return Value(name, on ? "true" : "false") == "true" ? 1 : 0; };
      row.set = [name, when, apply](int32_t value) { Set(name, value ? "true" : "false", false, when, apply); };
      if (toggle.needs) row.shown = [needs = std::string(toggle.needs)] { return IsOn(needs); };
      return row;
    }
    for (size_t i = 0; i < game::kChoices.size(); ++i) {
      const game::Choice& choice = game::kChoices[i];
      if (key != choice.cvar) continue;
      std::vector<std::string> values, names;
      for (size_t v = 0; v < choice.values.size(); ++v) {
        values.emplace_back(choice.values[v]);
        const char* name = v < texts_.choice_values[i].size() ? texts_.choice_values[i][v] : nullptr;
        names.push_back(name ? std::string(name) : std::string(choice.values[v]) + choice.suffix);
      }
      Row row = Choice(choice.cvar, std::move(values), std::move(names), choice.default_value, choice.quoted,
                       texts_.choices[2 * i], texts_.choices[2 * i + 1], texts_.choice_help[i], when, apply);
      row.shown = [&choice] { return ChoiceShown(choice); };
      return row;
    }
    REXLOG_WARN("[settings menu] {} is not in the launcher's tables", key);
    return {};
  }

 private:
  const Texts& t_;
  const game::GameTexts& texts_;
};

// --- The sections.

// Not in a song: its pause has the highway's own menu (BACK, src/ingame_menu.cpp), with the highway in view.
Section HighwaySection(const Builder& b, const Texts& t, uint32_t language) {
  Section section;
  section.title = t.highway;
  section.subtitle = player_choices::On() ? t.own_sub : t.highway_sub;
  std::vector<Row> pictures = ingame_menu::PictureRows(language);
  if (!pictures.empty()) section.rows.push_back(Group(t.background));
  for (Row& row : pictures) {
    row.when = t.now;
    section.rows.push_back(std::move(row));
  }
  constexpr auto kShape = [] { ingame_menu::ApplyHighway(Highway::kShape); };
  constexpr auto kLook = [] { ingame_menu::ApplyHighway(Highway::kLook); };
  section.rows.push_back(Group(t.shape));
  for (const char* key : {"ghwor_highway_scale", "ghwor_highway_width", "ghwor_highway_length",
                          "ghwor_highway_perspective", "ghwor_highway_keep_speed"}) {
    section.rows.push_back(b.Option(key, When::kNextSong, kShape));
  }
  section.rows.push_back(Group(t.look));
  for (const char* key : {"ghwor_highway_style", "ghwor_highway_opacity"}) {
    section.rows.push_back(b.Option(key, When::kNextSong, kLook));
  }
  section.rows.push_back(Group(t.effects));
  for (const char* key : {"ghwor_fx_hit_burst", "ghwor_fx_star_power_burst", "ghwor_fx_sustain", "ghwor_fx_open_note"}) {
    section.rows.push_back(b.Option(key, When::kNow));
  }
  return section;
}

Section GameplaySection(const Builder& b, const Texts& t) {
  Section section;
  section.title = t.gameplay;
  if (player_choices::On()) section.subtitle = t.own_sub;
  section.rows.push_back(Group(t.hit_window));
  for (const char* key : {"ghwor_hit_preset", "ghwor_hit_window", "ghwor_hit_window_ms", "ghwor_hit_window_min_ms",
                          "ghwor_strum_leniency_ms", "ghwor_strum_miss_overstrum", "ghwor_anti_ghosting",
                          "ghwor_infinite_front_end", "ghwor_hit_window_centered"}) {
    section.rows.push_back(b.Option(key, When::kNow));
  }
  section.rows.push_back(b.Option("ghwor_hit_window_band", When::kRestart));
  section.rows.push_back(Group(t.notes));
  section.rows.push_back(b.Option("ghwor_sustain_leniency_ms", When::kNow));
  section.rows.push_back(Group(t.lyrics));
  section.rows.push_back(b.Option("ghwor_show_lyrics", When::kRestart));
  section.rows.push_back(b.Option("ghwor_lyrics_size", ingame_menu::SongPaused() ? When::kNow : When::kNextSong,
                                  [] { ingame_menu::ApplyHighway(Highway::kLyrics); }));
  return section;
}

// Custom Settings' Special Characters (src/custom_settings.cpp), from the same globals: the scripts read them at each
// song, and $ghwor_cs_save has them written into the options file.
Section BandsSection(const Texts& t) {
  Section section;
  section.title = t.bands;
  const uint8_t* base = guest_qb::GuestBase();
  const uint32_t array = base ? guest_qb::GlobalArray(base, "ghwor_cs_character_rows") : 0;
  const std::vector<uint32_t> rows = array ? guest_qb::ArrayStructs(base, array) : std::vector<uint32_t>();
  if (rows.empty()) {
    Row none;
    none.label = t.bands_none;
    section.rows.push_back(std::move(none));
    return section;
  }
  section.subtitle = t.bands_sub;
  const std::map<std::string, std::string> texts = custom_settings::MenuTexts();
  const auto text = [&texts](const char* key) {
    const auto found = texts.find(key);
    return found == texts.end() ? std::string() : found->second;
  };
  // "Band of %a: %b" without its value, for the row's label.
  const auto label = [&text](const char* key, const std::string& name) {
    std::string out = text(key);
    const char* const value = out.find("%b") != std::string::npos ? "%b" : "%a";
    if (const size_t at = out.find(value); at != std::string::npos) out.erase(at);
    while (!out.empty() && (out.back() == ' ' || out.back() == ':')) out.pop_back();
    if (const size_t at = out.find("%a"); at != std::string::npos) out.replace(at, 2, name);
    return out;
  };
  const auto choice = [&](std::string row_label, const std::string& global, const std::vector<uint32_t>& values,
                          std::vector<std::string> names) {
    Row row;
    row.kind = Row::Kind::kChoice;
    row.label = std::move(row_label);
    row.values = std::move(names);
    row.help = t.bands_sub;
    row.when = t.next_song;
    row.get = [global, values] {
      const auto found = std::find(values.begin(), values.end(), uint32_t(GetInt(global)));
      return found == values.end() ? 0 : int32_t(found - values.begin());
    };
    row.set = [global, values](int32_t index) {
      if (index < 0 || size_t(index) >= values.size()) return;
      SetInt(global, values[size_t(index)]);
      SetInt("ghwor_cs_save", 1);
    };
    section.rows.push_back(std::move(row));
  };
  const auto key = [](std::string_view name) { return guest_qb::QbKey(name); };
  choice(label("who", ""), "imported_auto_assign", {key("all"), key("bots"), key("off")},
         {text("who_all"), text("who_bots"), text("who_off")});
  for (const uint32_t row : rows) {
    const auto field = [&](const char* name) {
      const uint32_t c = guest_qb::Component(base, row, guest_qb::QbKey(name));
      return c ? guest_qb::L32(base, c + 8) : 0u;
    };
    const uint32_t kind = field("kind"), id = field("game"), wide = field("name");
    if (!id || !wide) continue;
    const std::string game_id = reinterpret_cast<const char*>(base + id);
    std::string name;  // ASCII (src/imported_characters.cpp's kGames), a big-endian UTF-16 unit a letter
    for (uint32_t at = wide; name.size() < 64 && (base[at] || base[at + 1]); at += 2) name += char(base[at + 1]);
    if (kind == key("band")) {
      std::vector<uint32_t> values = {key("off"), key("normal"), key("alternate")};
      std::vector<std::string> names = {text("v_off"), text("v_normal"), text(game_id == "ghm" ? "v_80s" : "v_young")};
      if (game_id == "ghm") {
        values.push_back(key("zombie"));
        names.push_back(text("v_zombie"));
      }
      choice(label("band_row", name), "imported_band_look_now_" + game_id, values, std::move(names));
    } else if (kind == key("guests")) {
      choice(label("guests_row", name), "imported_guests_now_" + game_id, {0, 1}, {text("v_off"), text("v_on")});
    } else if (kind == key("kit")) {
      choice(label("kit_row", name), "imported_kit_now_ghvh", {1, 2, 3, 4, 5}, {"1", "2", "3", "4", "5"});
    }
  }
  return section;
}

Section GraphicsSection(const Builder& b, const Texts& t, const launcher::Texts& l) {
  Section section;
  section.title = t.graphics;
  section.rows.push_back(Group(t.screen_effects));
  for (const char* key : {"ghwor_fx_bloom", "ghwor_fx_color", "ghwor_fx_grain", "ghwor_fx_vignette",
                          "ghwor_fx_depth_of_field_strength", "ghwor_fx_motion_blur_strength"}) {
    section.rows.push_back(b.Option(key, When::kNow));
  }
  section.rows.push_back(Group(t.image));
  section.rows.push_back(b.Option("ghwor_scene_every_frame", When::kRestart));
  if (!native_x_renderer::Renders()) return section;
  // The launcher's Graphics page: NativeXRenderer reads them as it starts. With DLSS or FSR 3.1 the antialiasing is
  // theirs, chosen in the launcher.
  const std::string antialiasing = Value("native_x_renderer_antialiasing", "smaa");
  if (antialiasing == "off" || antialiasing == "fxaa" || antialiasing == "smaa") {
    section.rows.push_back(b.Choice("native_x_renderer_antialiasing", {"off", "fxaa", "smaa"}, {l.off, "FXAA", "SMAA"},
                                    "smaa", true, l.antialiasing, l.antialiasing_hint_no_dlaa, nullptr,
                                    When::kRestart));
  }
  section.rows.push_back(b.Choice("native_x_renderer_shadow_scale", {"0", "2", "4"},
                                  {"Original", l.shadows_high, l.shadows_ultra}, "0", false, l.shadows, l.shadows_hint,
                                  nullptr, When::kRestart));
  section.rows.push_back(b.Choice("native_x_renderer_ao", {"off", "low", "medium", "high", "ultra"},
                                  {"Original", l.sharpness_low, l.sharpness_medium, l.sharpness_high, "Ultra"}, "off",
                                  true, l.ambient_occlusion, l.ambient_occlusion_hint, l.ambient_occlusion_help,
                                  When::kRestart));
  section.rows.push_back(b.Choice("native_x_renderer_texture_lod_bias", {"0.0", "-0.5", "-1.0"},
                                  {l.texture_detail_normal, l.texture_detail_sharper, l.texture_detail_sharpest}, "0.0",
                                  false, l.texture_detail, l.texture_detail_hint, l.texture_detail_help,
                                  When::kRestart));
  section.rows.push_back(b.Choice("anisotropic_override", {"0", "2", "3", "4", "5"}, {l.off, "2×", "4×", "8×", "16×"},
                                  "5", false, l.anisotropic, l.anisotropic_hint, nullptr, When::kRestart));
  return section;
}

rex::ui::GameMenuPage Build(uint32_t language) {
  const Texts& t = TextsFor(language);
  g_file = ingame_menu::ReadOptions();
  const Builder builder(language, t);
  rex::ui::GameMenuPage page;
  page.eyebrow = "GHWoR: ULTIMATE EDITION";
  page.title = t.title;
  if (!InSong()) page.sections.push_back(HighwaySection(builder, t, language));
  page.sections.push_back(GameplaySection(builder, t));
  page.sections.push_back(BandsSection(t));
  page.sections.push_back(GraphicsSection(builder, t, launcher::TextsFor(language)));
  REXLOG_INFO("[settings menu] opened{}", !InSong() ? "" : PartyPlay() ? " in Party Play" : " over a song's pause");
  return page;
}

void Closed() {
  ingame_menu::Save();  // the pictures' rows are its own
  ingame_menu::SaveOptions(std::exchange(g_changed, {}));
}

// F1, where the menu may open at once.
class OpeningKey final : public rex::ui::IUIEventListener {
 public:
  void OnUIEvent(const rex::ui::UIEvent&) override {}
  void OnInputEvent(rex::InputEvent& event) override {
    if (event.type != rex::InputEvent::Type::kKeyDown || event.repeat || event.key != rex::VirtualKey::kF1) return;
    rex::ui::IUISystem* ui = g_ui.load(std::memory_order_acquire);
    if (!ui || ui->IsExclusiveInputActive() || !MayOpen() || !Ready()) return;
    ui->OpenSettingsMenu(0);
    event.handled = true;
  }
};

}  // namespace

void Register(rex::ui::IUISystem& ui) {
  if (!GetSettings().settings_menu.Get()) return;
  rex::ui::GameMenuConfig config;
  config.build = Build;
  config.condition = MayOpen;
  config.hint = Hint;
  config.card_small = true;
  config.ready = Ready;
  config.withheld = Withheld;
  config.closed = Closed;
  config.button = rex::hid::kPadStart | rex::hid::kPadBack;
  config.hold_seconds = 1.0f;
  config.card_label = TextsFor(SettingValue<uint32_t>("kernel.user_language", 1)).title;
  ui.SetSettingsMenu(std::move(config));
  static OpeningKey key;
  // Never let go: at the program's end the UI system is gone before this file's statics.
  static auto* const keys = new rex::ScopeGuard(ui.AddEventListener(key));
  (void)keys;
  g_ui.store(&ui, std::memory_order_release);
  REXLOG_INFO("[settings menu] START + BACK held, or F1, opens the settings (ghwor.settings_menu = false turns it off)");
}

uint32_t GlobalsBytes() { return 4 * 20 + 512; }

void SetGlobals(uint8_t* base, guest_qb::Arena& arena) {
  using guest_qb::QbKey;
  using guest_qb::SetGlobal;
  const Texts& t = TextsFor(SettingValue<uint32_t>("kernel.user_language", 1));
  const bool ok = SetGlobal(base, arena, QbKey("ghwor_settings_on"), guest_qb::kTypeInteger,
                            GetSettings().settings_menu.Get() ? 1 : 0) &&
                  SetGlobal(base, arena, QbKey("ghwor_settings_open"), guest_qb::kTypeInteger, 0) &&
                  SetGlobal(base, arena, QbKey("ghwor_settings_text"), guest_qb::kTypeWideString,
                            guest_qb::GuestWideString(base, arena, "Ultimate Edition")) &&
                  SetGlobal(base, arena, QbKey("ghwor_settings_help"), guest_qb::kTypeWideString,
                            guest_qb::GuestWideString(base, arena, t.item_help));
  if (!ok) REXLOG_WARN("[settings menu] the scripts' globals not made: no item in Options");
}

void OnMainFrame() {
  rex::ui::IUISystem* ui = g_ui.load(std::memory_order_acquire);
  if (!ui) return;
  if (GetInt("ghwor_settings_open") == 1) {
    SetInt("ghwor_settings_open", 0);
    ui->OpenSettingsMenu(0);
  }
  if (!ui->IsSettingsMenuOpen()) return;
  // The main menu left alone goes to Party Play (mainmenu_freeplay_timer): not while its settings are open.
  SetInt("ghwor_slots_busy", 1);
  // A song on its way (online, another player chose it): the menu does not cover it.
  if (LoadingShown() || !Ready()) ui->CloseSettingsMenu();
}

}  // namespace ghwor::settings_menu
