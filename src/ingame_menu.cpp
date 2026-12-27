// ghwor - the in-game menu for the note highway (local_docs/155, docs/technical/ingame-menu.md): the SDK's game menu
// (rex::ui::GameMenuConfig, change 142 and its GXNova look) opened by BACK in a song's pause. While it shows, the
// pause's menu, curtain and helpers are hidden (our ghwor_menu_pause_watch reads $ghwor_menu_hide), so the frozen
// highway is seen behind the panel, and every row applies at once:
// - the shape (scale, width, length, perspective, the notes' speed): the script globals made again (src/mods.cpp's
//   ReapplyHighway, on the game's main thread) and every highway reshaped in place (ghwor_menu_reshape_highways: the
//   game's generate_pos_table, init_morph_targets and update_highway_scale, as when Party Play's highways change, and
//   what setup_highway places only when it makes an element): nothing destroyed, so the gems, the HUD and its meters
//   stay as they are;
// - the look (style, opacity): the values, and each highway's color set again (action 3); the C's copy of the colors
//   read again (src/mods.cpp's kHighwayColorsRead), and the venue's cut-out under the highway (UpdateHighwayCutout);
// - the picture and its darkening: NativeXRenderer's texture replacement chosen again (src/highway_images.cpp);
// - the lyrics' size: the lyrics highway's position and scale (action 2).
// What changes is written into the launcher's options file at once, each key's line in place, under the launcher's
// names (ghwor_highway_scale, ...), so the launcher shows it after the game (it reads the file again then).

#include "ingame_menu.h"

#include "gem_colors.h"
#include "guest_call.h"
#include "guest_qb.h"
#include "highway_images.h"
#include "hit_window_band.h"
#include "lyrics.h"
#include "mods.h"
#include "player_choices.h"
#include "player_gem_colors.h"
#include "settings.h"
#include <native_x_renderer/native_x_renderer.h>
#include <rex/kernel/title_runtime.h>
#include <rex/logging/log_category.h>
#include <rex/ppc/context.h>
#include <rex/ppc/hook.h>
#include <rex/ui/game_menu.h>
#include <rex/ui/ui_system.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ghwor::ingame_menu {

namespace {

using Row = rex::ui::GameMenuRow;

uint8_t* Base() {
  rex::kernel::TitleRuntime* runtime = REX_RUNTIME();
  return runtime ? runtime->GetMembase().GetBase() : nullptr;
}

// An integer global of ours (made by src/imported_characters.cpp's LoadScripts) set; nothing before the scripts load.
void SetInt(const char* name, int32_t value) {
  uint8_t* base = Base();
  if (!base) return;
  const uint32_t node = guest_qb::GlobalNode(base, guest_qb::QbKey(name));
  if (node) guest_qb::S32(base, node + 12, uint32_t(value));
}

void SetFloat(const char* name, float value) {
  uint32_t bits;
  std::memcpy(&bits, &value, 4);
  SetInt(name, int32_t(bits));
}

int32_t GetInt(const char* name) {
  const uint8_t* base = Base();
  if (!base) return 0;
  const uint32_t node = guest_qb::GlobalNode(base, guest_qb::QbKey(name));
  return node ? int32_t(guest_qb::L32(base, node + 12)) : 0;
}

// --- Texts, in the game's languages (XLanguage: 1 English, 3 German, 4 French, 5 Spanish, 6 Italian).

struct Texts {
  const char* eyebrow;
  const char* title;
  const char* subtitle;
  const char* group_background;
  const char* group_shape;
  const char* group_look;
  const char* group_lyrics;
  const char* picture;
  const char* original;
  const char* random;
  const char* dim;
  const char* dim_as_all;
  const char* dim_off;
  const char* dim_auto;
  const char* scale;
  const char* width;
  const char* length;
  const char* perspective;
  const char* keep_speed;
  const char* style;
  const char* style_dark;
  const char* opacity;
  const char* lyrics_size;
  const char* console;
};

const Texts& TextsFor(uint32_t language) {
  static const Texts kEnglish = {
      "PAUSE  ·  LIVE", "Highway", "The changes show at once behind.", "BACKGROUND", "SHAPE", "LOOK", "LYRICS",
      "Picture", "Original", "Random", "Darken this picture", "As the others", "Off", "Automatic", "Scale", "Width",
      "Length", "Perspective", "Notes at the console's speed", "Style", "Dark", "Opacity", "Lyrics size",
      "Back to the console's values"};
  static const Texts kGerman = {
      "PAUSE  ·  LIVE", "Highway", "Änderungen sind sofort dahinter zu sehen.", "HINTERGRUND", "FORM", "AUSSEHEN",
      "SONGTEXT", "Bild", "Original", "Zufällig", "Dieses Bild abdunkeln", "Wie die anderen", "Aus", "Automatisch",
      "Größe", "Breite", "Länge", "Perspektive", "Noten im Tempo der Konsole", "Stil", "Dunkel", "Deckkraft",
      "Textgröße", "Zurück zu den Werten der Konsole"};
  static const Texts kFrench = {
      "PAUSE  ·  EN DIRECT", "Highway", "Les changements se voient aussitôt derrière.", "FOND", "FORME", "ASPECT",
      "PAROLES", "Image", "Originale", "Aléatoire", "Assombrir cette image", "Comme les autres", "Non", "Automatique",
      "Échelle", "Largeur", "Longueur", "Perspective", "Notes à la vitesse de la console", "Style", "Sombre",
      "Opacité", "Taille des paroles", "Revenir aux valeurs de la console"};
  static const Texts kSpanish = {
      "PAUSA  ·  EN VIVO", "Highway", "Los cambios se ven al momento detrás.", "FONDO", "FORMA", "ASPECTO", "LETRA",
      "Imagen", "Original", "Aleatoria", "Oscurecer esta imagen", "Como las demás", "Desactivado", "Automático",
      "Escala", "Ancho", "Largo", "Perspectiva", "Notas a la velocidad de la consola", "Estilo", "Oscuro", "Opacidad",
      "Tamaño de la letra", "Volver a los valores de la consola"};
  static const Texts kItalian = {
      "PAUSA  ·  DAL VIVO", "Highway", "Le modifiche si vedono subito dietro.", "SFONDO", "FORMA", "ASPETTO", "TESTO",
      "Immagine", "Originale", "Casuale", "Scurisci questa immagine", "Come le altre", "No", "Automatico", "Scala",
      "Larghezza", "Lunghezza", "Prospettiva", "Note alla velocità della console", "Stile", "Scuro", "Opacità",
      "Dimensione del testo", "Torna ai valori della console"};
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

// --- The values, as the launcher's rows (launcher/game.h).

constexpr std::array<int32_t, 17> kScales = {40, 45, 50, 55, 60, 65, 70, 75, 80, 85, 90, 95, 100, 105, 110, 115, 120};
constexpr std::array<int32_t, 15> kWidths = {50, 55, 60, 65, 70, 75, 80, 85, 90, 95, 100, 105, 110, 115, 120};
constexpr std::array<int32_t, 4> kLengths = {100, 125, 150, 170};
constexpr std::array<int32_t, 6> kPerspectives = {25, 50, 75, 100, 125, 150};
constexpr std::array<int32_t, 8> kOpacities = {30, 40, 50, 60, 70, 80, 90, 100};
constexpr std::array<int32_t, 4> kLyricsSizes = {50, 75, 100, 125};
// A picture's own darkening (ghwor_highway_image_dims): "" as the others (ghwor_highway_dim), then the launcher's.
constexpr std::array<const char*, 9> kDims = {"", "off", "auto", "90", "80", "70", "60", "50", "40"};
constexpr const char* kRandom = "<random>";

// --- State (UI thread, but the condition: the input thread).

std::filesystem::path g_options_path;
std::map<std::string, std::string> g_changed;  // launcher name -> value written
std::vector<std::string> g_pictures;           // the folder's pictures when the panel opened
uint32_t g_opener = 0;                         // the user whose BACK opened it
std::atomic<bool> g_open{false};

std::string Lower(std::string s) {
  std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return char(std::tolower(c)); });
  return s;
}

int32_t NearestIndex(std::span<const int32_t> values, int32_t value) {
  int32_t best = 0;
  for (size_t i = 1; i < values.size(); ++i) {
    if (std::abs(values[i] - value) < std::abs(values[size_t(best)] - value)) best = int32_t(i);
  }
  return best;
}

int32_t IndexOf(std::span<const int32_t> values, int32_t value) {
  for (size_t i = 0; i < values.size(); ++i) {
    if (values[i] == value) return int32_t(i);
  }
  return -1;
}

// --- Saving: each key's line in place in the launcher's options file, a missing one added before any [table].

bool LineSets(std::string_view line, std::string_view key) {
  const size_t start = line.find_first_not_of(" \t");
  if (start == std::string_view::npos || line.substr(start, key.size()) != key) return false;
  const size_t after = line.find_first_not_of(" \t", start + key.size());
  return after != std::string_view::npos && line[after] == '=';
}

std::string Quoted(const std::string& value) {
  std::string out = "\"";
  for (char c : value) {
    if (c == '\\' || c == '"') out += '\\';
    out += c;
  }
  return out + "\"";
}

// One writer at a time: the panel's (the UI thread) and Custom Settings' (the game's main thread, SaveOptions).
std::mutex g_write_mutex;

void WriteOptions(std::map<std::string, std::string> changed) {
  if (changed.empty() || g_options_path.empty()) return;
  std::lock_guard lock(g_write_mutex);
  const std::filesystem::path& path = g_options_path;
  std::string text;
  if (std::ifstream in(path, std::ios::binary); in) {
    text.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  }
  const std::string newline = text.find("\r\n") != std::string::npos ? "\r\n" : "\n";
  std::vector<std::string> lines;
  for (size_t at = 0; at < text.size();) {
    size_t end = text.find('\n', at);
    if (end == std::string::npos) end = text.size();
    std::string line = text.substr(at, end - at);
    if (!line.empty() && line.back() == '\r') line.pop_back();
    lines.push_back(std::move(line));
    at = end + 1;
  }
  std::string summary;
  for (const auto& [key, value] : changed) {
    const std::string sdk_name =
        key.rfind("ghwor_", 0) == 0 ? "ghwor." + key.substr(std::string_view("ghwor_").size()) : key;
    bool found = false;
    bool top_level = true;
    for (std::string& line : lines) {
      const size_t start = line.find_first_not_of(" \t");
      if (start != std::string::npos && line[start] == '[') top_level = false;
      if (!top_level) continue;
      const std::string_view written = LineSets(line, key)        ? std::string_view(key)
                                       : LineSets(line, sdk_name) ? std::string_view(sdk_name)
                                                                  : std::string_view();
      if (written.empty()) continue;
      line = std::string(written) + " = " + value;
      found = true;
    }
    if (!found) {
      auto table = std::find_if(lines.begin(), lines.end(), [](const std::string& line) {
        const size_t start = line.find_first_not_of(" \t");
        return start != std::string::npos && line[start] == '[';
      });
      while (table != lines.begin() && std::prev(table)->empty()) --table;
      lines.insert(table, key + " = " + value);
    }
    summary += (summary.empty() ? "" : ", ") + key + " = " + value;
  }
  std::string out;
  for (const std::string& line : lines) out += line + newline;
  std::filesystem::path temporary = path;
  temporary += ".tmp";
  {
    std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
    file << out;
    if (!file.flush()) {
      REXLOG_WARN("[ingame menu] {} not written: the values stay for this session ({})", temporary.string(), summary);
      return;
    }
  }
  std::error_code error;
  std::filesystem::rename(temporary, path, error);
  if (error) {
    REXLOG_WARN("[ingame menu] {} not replaced ({}): the values stay for this session ({})", path.string(),
                error.message(), summary);
    std::filesystem::remove(temporary, error);
    return;
  }
  REXLOG_INFO("[ingame menu] {}: {}", path.filename().string(), summary);
}

void SaveChanges() { WriteOptions(std::exchange(g_changed, {})); }

// --- Applying.

// The shape's script globals are made again on the game's main thread (OnMainFrame, from GHWoRMainFrameHook): the
// game's own code reads them there, so no frame ever sees them half written (on a worker thread the values were
// restored to the console's and set again while the game ran, 2026-12-14). A quick series of steps joins into one:
// the values are made again once no step has come for 40 ms.
std::atomic<int64_t> g_apply_due{0};  // steady-clock nanoseconds of the last step, 0 none
std::atomic<bool> g_apply_remake{false};  // a step of the shape among them: the highways made again
std::atomic<uint32_t> g_relane{0};  // a bit a player: the gems on its highway to put on the new lanes (GHWoRMenuGemLanesHook)
std::atomic<bool> g_gems_wait{false};  // a highway was reshaped with gems on it (GHWoRMenuGemWaitsHook)

bool g_targets_old = false;  // the game's main thread

void ApplyLater() {
  const int64_t now = std::chrono::steady_clock::now().time_since_epoch().count();
  g_apply_due.store(now ? now : 1, std::memory_order_release);
}

// The shape (scale, width, length, perspective, the notes' speed): the highways made again.
void ApplyShape() {
  g_apply_remake.store(true, std::memory_order_release);
  ApplyLater();
}

// The look (style, opacity): the values and the highway's color only.
void ApplyLook() { ApplyLater(); }

void ApplyLyricsSize() {
  double x = 0, y = 0, scale = 1;
  lyrics::SizeProps(GetSettings().lyrics_size.Get(), x, y, scale);
  SetFloat("ghwor_menu_lyrics_x", float(x));
  SetFloat("ghwor_menu_lyrics_y", float(y));
  SetFloat("ghwor_menu_lyrics_scale", float(scale));
  if (GetInt("ghwor_menu_paused") == 1) RequestAction(2);
}

template <typename T>
bool Change(rex::Setting<T>& setting, const T& value, const char* launcher_name, std::string text) {
  if (rex::Result<void> set = setting.Set(value); !set) {
    REXLOG_WARN("[ingame menu] {} not changed: {}", launcher_name, set.error().GetDescription());
    return false;
  }
  g_changed[launcher_name] = std::move(text);
  return true;
}

Row Group(const char* label) {
  Row row;
  row.kind = Row::Kind::kGroup;
  row.label = label;
  return row;
}

// A shape row: a percentage of the launcher's steps.
Row ShapeRow(const char* label, std::span<const int32_t> values, rex::Setting<int32_t>& setting,
             const char* launcher_name, int32_t default_value, bool look = false) {
  Row row;
  row.kind = Row::Kind::kChoice;
  row.label = label;
  for (const int32_t value : values) row.values.push_back(std::to_string(value) + " %");
  row.default_index = IndexOf(values, default_value);
  row.get = [values, &setting] { return NearestIndex(values, setting.Get()); };
  row.set = [values, &setting, launcher_name, look](rex::i32 index) {
    const int32_t value = values[size_t(std::clamp<rex::i32>(index, 0, rex::i32(values.size()) - 1))];
    if (Change(setting, value, launcher_name, std::to_string(value))) look ? ApplyLook() : ApplyShape();
  };
  return row;
}

// The picture's own darkening in ghwor_highway_image_dims ("name:value|..."): "" when it has none.
std::string OwnDim(const std::string& picture) {
  const std::string list = GetSettings().highway_image_dims.Get();
  size_t at = 0;
  while (at <= list.size()) {
    size_t end = list.find('|', at);
    if (end == std::string::npos) end = list.size();
    const std::string item = list.substr(at, end - at);
    const size_t colon = item.rfind(':');
    if (colon != std::string::npos && Lower(item.substr(0, colon)) == Lower(picture)) return item.substr(colon + 1);
    at = end + 1;
  }
  return {};
}

void SetOwnDim(const std::string& picture, const std::string& value) {
  const std::string list = GetSettings().highway_image_dims.Get();
  std::string out;
  size_t at = 0;
  while (at <= list.size()) {
    size_t end = list.find('|', at);
    if (end == std::string::npos) end = list.size();
    const std::string item = list.substr(at, end - at);
    const size_t colon = item.rfind(':');
    if (!item.empty() && !(colon != std::string::npos && Lower(item.substr(0, colon)) == Lower(picture))) {
      out += (out.empty() ? "" : "|") + item;
    }
    at = end + 1;
  }
  if (!value.empty()) out += (out.empty() ? "" : "|") + picture + ":" + value;
  if (Change(GetSettings().highway_image_dims, out, "ghwor_highway_image_dims", Quoted(out))) highway::Reconfigure();
}

// The picture on the highway of the player who opened the menu: with ghwor.player_slots a player's own
// (src/player_choices.cpp), else everyone's. Empty for the game's, kRandom for everyone's random one.
std::string ShownPicture() {
  return player_choices::On() ? highway::PictureOf(g_opener) : GetSettings().highway_image.Get();
}

std::string PictureName(const std::string& file) {
  const size_t dot = file.rfind('.');
  return dot == std::string::npos ? file : file.substr(0, dot);
}

// Everyone's picture, the launcher's.
Row EveryonesPicture(const Texts& t) {
  Row picture;
  picture.kind = Row::Kind::kChoice;
  picture.label = t.picture;
  picture.values = {t.original, t.random};
  for (const std::string& file : g_pictures) picture.values.push_back(PictureName(file));
  picture.default_index = 0;
  picture.get = [] {
    const std::string image = GetSettings().highway_image.Get();
    if (image.empty()) return 0;
    if (image == kRandom) return 1;
    for (size_t i = 0; i < g_pictures.size(); ++i) {
      if (Lower(g_pictures[i]) == Lower(image)) return int(i) + 2;
    }
    return 0;
  };
  picture.set = [](rex::i32 index) {
    const std::string value = index <= 0                              ? std::string()
                              : index == 1                            ? std::string(kRandom)
                              : size_t(index - 2) < g_pictures.size() ? g_pictures[size_t(index - 2)]
                                                                      : std::string();
    if (Change(GetSettings().highway_image, value, "ghwor_highway_image", Quoted(value))) highway::Reconfigure();
  };
  picture.picture = [] { return highway::PicturePath(GetSettings().highway_image.Get()); };
  return picture;
}

// The darkening of the picture `shown` names.
Row Darkening(const Texts& t, std::string (*shown)()) {
  Row dim;
  dim.kind = Row::Kind::kChoice;
  dim.label = t.dim;
  dim.values = {t.dim_as_all, t.dim_off, t.dim_auto};
  for (size_t i = 3; i < kDims.size(); ++i) dim.values.push_back(std::string(kDims[i]) + " %");
  dim.default_index = 0;
  dim.get = [shown] {
    const std::string own = Lower(OwnDim(shown()));
    for (size_t i = 0; i < kDims.size(); ++i) {
      if (own == kDims[i]) return int(i);
    }
    return 0;
  };
  dim.set = [shown](rex::i32 index) {
    SetOwnDim(shown(), kDims[size_t(std::clamp<rex::i32>(index, 0, int(kDims.size()) - 1))]);
  };
  dim.shown = [shown] {
    const std::string image = shown();
    return !image.empty() && image != kRandom;
  };
  return dim;
}

rex::ui::GameMenuPage BuildPage(uint32_t language) {
  const Texts& t = TextsFor(language);
  // The pause hidden while the panel shows; the highways made again are no new song (no new random picture).
  g_open = true;
  SetPauseHidden(true);
  highway::HoldSong(true);
  g_pictures = highway::FolderPictures();

  rex::ui::GameMenuPage page;
  page.eyebrow = t.eyebrow;
  page.title = t.title;
  // Not over the highway it changes.
  page.left = player_choices::On() && highway::AtTheRight(g_opener);
  page.subtitle = t.subtitle;
  Settings& s = GetSettings();

  // The picture: NativeXRenderer draws it (nothing on the Xenos path).
  if (native_x_renderer::Renders()) {
    page.rows.push_back(Group(t.group_background));
    if (player_choices::On()) {
      page.rows.push_back(player_choices::PictureRow(g_opener, language));
    } else {
      page.rows.push_back(EveryonesPicture(t));
    }

    page.rows.push_back(Darkening(t, ShownPicture));
  }

  page.rows.push_back(Group(t.group_shape));
  page.rows.push_back(ShapeRow(t.scale, kScales, s.highway_scale, "ghwor_highway_scale", 100));
  page.rows.push_back(ShapeRow(t.width, kWidths, s.highway_width, "ghwor_highway_width", 100));
  page.rows.push_back(ShapeRow(t.length, kLengths, s.highway_length, "ghwor_highway_length", 100));
  page.rows.push_back(ShapeRow(t.perspective, kPerspectives, s.highway_perspective, "ghwor_highway_perspective", 100));
  {
    Row keep;
    keep.kind = Row::Kind::kSwitch;
    keep.label = t.keep_speed;
    keep.default_index = 0;
    keep.get = [] { return GetSettings().highway_keep_speed.Get() ? 1 : 0; };
    keep.set = [](rex::i32 on) {
      if (Change(GetSettings().highway_keep_speed, on != 0, "ghwor_highway_keep_speed", on ? "true" : "false")) {
        ApplyShape();
      }
    };
    keep.shown = [] { return GetSettings().highway_perspective.Get() != 100; };
    page.rows.push_back(std::move(keep));
  }

  page.rows.push_back(Group(t.group_look));
  if (player_choices::On() && player_gem_colors::Ready()) {
    page.rows.push_back(player_choices::NoteColorsRow(g_opener, language));
  }
  {
    Row style;
    style.kind = Row::Kind::kChoice;
    style.label = t.style;
    style.values = {t.original, t.style_dark};
    style.default_index = 0;
    style.get = [] { return GetSettings().highway_style.Get() == "dark" ? 1 : 0; };
    style.set = [](rex::i32 index) {
      const std::string value = index ? "dark" : "original";
      if (Change(GetSettings().highway_style, value, "ghwor_highway_style", Quoted(value))) ApplyLook();
    };
    page.rows.push_back(std::move(style));
  }
  page.rows.push_back(ShapeRow(t.opacity, kOpacities, s.highway_opacity, "ghwor_highway_opacity", 100, true));

  {
    page.rows.push_back(Group(t.group_lyrics));
    page.rows.back().shown = [] { return GetSettings().show_lyrics.Get(); };
    Row size;
    size.kind = Row::Kind::kChoice;
    size.label = t.lyrics_size;
    for (const int32_t value : kLyricsSizes) size.values.push_back(std::to_string(value) + " %");
    size.default_index = IndexOf(kLyricsSizes, 100);
    size.get = [] { return NearestIndex(kLyricsSizes, GetSettings().lyrics_size.Get()); };
    size.set = [](rex::i32 index) {
      const int32_t value = kLyricsSizes[size_t(std::clamp<rex::i32>(index, 0, int(kLyricsSizes.size()) - 1))];
      if (Change(GetSettings().lyrics_size, value, "ghwor_lyrics_size", std::to_string(value))) ApplyLyricsSize();
    };
    size.shown = [] { return GetSettings().show_lyrics.Get(); };
    page.rows.push_back(std::move(size));
  }

  {
    Row console;
    console.kind = Row::Kind::kButton;
    console.label = t.console;
    console.press = [] {
      Settings& s = GetSettings();
      bool shape = false;
      shape |= Change(s.highway_scale, 100, "ghwor_highway_scale", "100");
      shape |= Change(s.highway_width, 100, "ghwor_highway_width", "100");
      shape |= Change(s.highway_length, 100, "ghwor_highway_length", "100");
      shape |= Change(s.highway_perspective, 100, "ghwor_highway_perspective", "100");
      shape |= Change(s.highway_keep_speed, false, "ghwor_highway_keep_speed", "false");
      const bool look = Change(s.highway_style, std::string("original"), "ghwor_highway_style", "\"original\"") |
                        Change(s.highway_opacity, 100, "ghwor_highway_opacity", "100");
      if (shape) {
        ApplyShape();
      } else if (look) {
        ApplyLook();
      }
      if (player_choices::On()) {
        player_choices::SetPicture(g_opener, player_choices::kOriginal);
        player_choices::SetNoteColors(g_opener, gem_colors::kGameColors);
      } else if (Change(s.highway_image, std::string(), "ghwor_highway_image", "\"\"")) {
        highway::Reconfigure();
      }
      if (s.show_lyrics.Get() && Change(s.lyrics_size, 100, "ghwor_lyrics_size", "100")) ApplyLyricsSize();
    };
    page.rows.push_back(std::move(console));
  }
  REXLOG_INFO("[ingame menu] opened over the pause");
  return page;
}

void Closed() {
  g_relane.store(0, std::memory_order_release);  // a highway made later is made on the lanes of its time
  SetPauseHidden(false);
  highway::HoldSong(false);
  g_open = false;
  SaveChanges();
  if (player_choices::On()) player_choices::Save(g_opener);
}

// Where BACK opens the menu: a song's pause showing (our watcher's $ghwor_menu_paused), not in a song online with
// someone else (the song does not stop there). With online play on every band lobby is a network game, a player alone
// too: $ghwor_cs_local (src/custom_settings.cpp, set at each song's start) says nobody else is in it. The input thread,
// with the input lock held: guest memory only.
bool PauseShown() {
  return GetInt("ghwor_menu_paused") == 1 && (GetInt("is_network_game") == 0 || GetInt("ghwor_cs_local") == 1);
}

}  // namespace

void SetPauseHidden(bool hidden) { SetInt("ghwor_menu_hide", hidden ? 1 : 0); }

void RequestAction(int action) { SetInt("ghwor_menu_action", action); }

namespace {

// --- The gems already on a highway (GHWoRMenuGemLanesHook).
//
// A gem keeps the lane it was made on in its highway object's arrays (one float a gem in each, 1024 a highway):
// its start's x and y at +0x403C / +0x503C, its end's at +0x603C / +0x703C, its sizes at the start and at the end
// at +0x803C / +0x903C and +0xA03C / +0xB03C (found with a probe, 2026-12-14: a lane next to the middle one at the
// fifth of the top and bottom widths, the middle at 0). The lanes are a fraction of the highway's width at each end
// (generate_pos_table) and the sizes follow the same widths (gem_start_scale with the lanes), so after a reshape each
// gem goes to its new lane by the ratios of the widths, and its height from the strike line by that of the heights.
struct Lanes {
  float top = 0, bottom = 0, playline = 0, height = 0;
  float wof = 0;
  float button = 0;  // the outer button's x at the strike line (button_up_models' pos_2d)
  bool valid() const { return top > 0 && bottom > 0 && height > 0; }
};
Lanes g_old_lanes[4];

constexpr uint32_t kGemCount = 56;
constexpr uint32_t kGemStartX = 0x403C, kGemStartY = 0x503C, kGemEndX = 0x603C, kGemEndY = 0x703C;
constexpr uint32_t kGemStartScaleX = 0x803C, kGemStartScaleY = 0x903C, kGemEndScaleX = 0xA03C, kGemEndScaleY = 0xB03C;
constexpr uint32_t kGemStart = 0xC03C;  // when it is at the highway's far end, s (its note less the time on the highway)
constexpr uint32_t kGemMade = 0x1103C;  // when it was made, s
constexpr uint32_t kGemsMax = 1024;

float LoadF(const uint8_t* base, uint32_t a) {
  const uint32_t v = guest_qb::L32(base, a);
  float f;
  std::memcpy(&f, &v, 4);
  return f;
}

void StoreF(uint8_t* base, uint32_t a, float f) {
  uint32_t v;
  std::memcpy(&v, &f, 4);
  guest_qb::S32(base, a, v);
}

float Number(const uint8_t* base, uint32_t s, const char* name) {
  const uint32_t c = guest_qb::Component(base, s, guest_qb::QbKey(name));
  if (!c) return 0;
  if (base[c + 2] == guest_qb::kTypeFloat) return LoadF(base, c + 8);
  if (base[c + 2] == guest_qb::kTypeInteger) return float(int32_t(guest_qb::L32(base, c + 8)));
  return 0;
}

// highway_pos_table[player - 1]'s widths and heights (generate_pos_table's copy of the player's highway struct).
Lanes PosTableLanes(const uint8_t* base, uint32_t player) {
  Lanes lanes;
  const uint32_t table = guest_qb::GlobalArray(base, "highway_pos_table");
  if (!table || !player) return lanes;
  const std::vector<uint32_t> rows = guest_qb::ArrayStructs(base, table);
  if (player > rows.size()) return lanes;
  const uint32_t row = rows[player - 1];
  lanes.top = Number(base, row, "highway_top_width");
  lanes.wof = Number(base, row, "widthoffsetfactor");
  lanes.bottom = lanes.top * (1.0f + lanes.wof);
  lanes.playline = Number(base, row, "highway_playline");
  lanes.height = Number(base, row, "highway_height");
  if (const uint32_t models = guest_qb::GlobalArray(base, "button_up_models")) {
    const std::vector<uint32_t> players = guest_qb::ArrayStructs(base, models);
    if (player <= players.size()) {
      for (const char* color : {"green", "orange"}) {
        const uint32_t c = guest_qb::Component(base, players[player - 1], guest_qb::QbKey(color));
        if (!c || base[c + 2] != guest_qb::kTypeStruct) continue;
        const uint32_t pos = guest_qb::Component(base, guest_qb::L32(base, c + 8), guest_qb::QbKey("pos_2d"));
        if (!pos) continue;
        const float x = std::abs(LoadF(base, guest_qb::L32(base, pos + 8) + 4));
        lanes.button = std::max(lanes.button, x);
      }
    }
  }
  return lanes;
}

}  // namespace

bool SongPaused() { return PauseShown(); }

void ApplyHighway(Highway what) {
  switch (what) {
    case Highway::kShape:
      return ApplyShape();
    case Highway::kLook:
      return ApplyLook();
    case Highway::kLyrics:
      return ApplyLyricsSize();
  }
}

std::vector<rex::ui::GameMenuRow> PictureRows(uint32_t language) {
  std::vector<Row> rows;
  g_pictures = highway::FolderPictures();
  if (!native_x_renderer::Renders() || g_pictures.empty()) return rows;
  const Texts& t = TextsFor(language);
  rows.push_back(EveryonesPicture(t));
  rows.push_back(Darkening(t, [] { return GetSettings().highway_image.Get(); }));
  return rows;
}

void Save() { SaveChanges(); }

std::map<std::string, std::string> ReadOptions() {
  std::map<std::string, std::string> values;
  std::lock_guard lock(g_write_mutex);
  std::ifstream in(g_options_path, std::ios::binary);
  for (std::string line; std::getline(in, line);) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    const size_t start = line.find_first_not_of(" \t");
    if (start == std::string::npos || line[start] == '#') continue;
    if (line[start] == '[') break;
    const size_t equals = line.find('=', start);
    if (equals == std::string::npos) continue;
    std::string value = line.substr(std::min(line.find_first_not_of(" \t", equals + 1), line.size()));
    if (!value.empty() && value.front() == '"') {
      std::string text;
      for (size_t i = 1; i < value.size() && value[i] != '"'; ++i) {
        if (value[i] == '\\' && i + 1 < value.size()) ++i;
        text += value[i];
      }
      value = std::move(text);
    }
    values[line.substr(start, line.find_last_not_of(" \t", equals - 1) + 1 - start)] = std::move(value);
  }
  return values;
}

void SaveOptions(std::map<std::string, std::string> values) { WriteOptions(std::move(values)); }

void OnMainFrame(PPCRegister& r1) {
  // The shape changed with no highway paused (the settings menu): the next song's highways are made with it, and the
  // targets the game works out once a session (init_morph_targets) again then.
  if (g_targets_old && GetInt("playing_song") == 0) {
    g_targets_old = false;
    SetInt("g_has_inited_highway_scale_targets", 0);
  }
  const int64_t due = g_apply_due.load(std::memory_order_acquire);
  if (!due) return;
  const auto since = std::chrono::steady_clock::now().time_since_epoch() - std::chrono::steady_clock::duration(due);
  if (since < std::chrono::milliseconds(40)) return;
  int64_t expected = due;
  if (!g_apply_due.compare_exchange_strong(expected, 0)) return;  // a newer step came: the next frame
  const bool remake = g_apply_remake.exchange(false, std::memory_order_acq_rel);
  if (remake) {
    // The lanes the gems on the highways were made on, before the shape's values change.
    if (const uint8_t* base = guest_qb::GuestBase()) {
      for (uint32_t p = 1; p <= 4; ++p) g_old_lanes[p - 1] = PosTableLanes(base, p);
    }
  }
  if (mods::ReapplyHighway()) {
    mods::UpdateHighwayCutout(r1);
    if (GetInt("ghwor_menu_paused") == 1) {
      if (remake) g_relane.store(0xF, std::memory_order_release);
      RequestAction(remake ? 1 : 3);
    } else if (remake) {
      g_targets_old = true;
    }
  }
}

bool IsOpen() { return g_open.load(); }

void Register(rex::ui::IUISystem& ui, const std::filesystem::path& options_path) {
  static std::once_flag once;
  std::call_once(once, [&ui, &options_path] {
    g_options_path = options_path;
    rex::ui::GameMenuConfig config;
    config.build = BuildPage;
    config.opening = [](rex::u32 user) { g_opener = user; };
    config.condition = PauseShown;
    config.hint = PauseShown;
    config.closed = Closed;
    config.button = rex::hid::kPadBack;
    config.hold_seconds = 0.0f;  // BACK does nothing in the pause menu: its press opens ours
    config.dim = 0.0f;           // the highway behind is what the rows change
    config.card_label = "Highway";
    ui.SetGameMenu(std::move(config));
    REXLOG_INFO("[ingame menu] BACK in a song's pause opens the highway's menu (ui.game_menu = false turns it off)");
  });
}

}  // namespace ghwor::ingame_menu

// A gem's element placed for the notes' time: the highway object's slot 16 (sub_82184E18 in the base highway class:
// r4 points to the gem's index, r5 to the time, r6 a flag; it sets the element's place, size and alpha), as the
// object's per-frame update (slot 13, sub_8219F708) calls it for each gem through sub_8219F240.
REX_IMPORT(__imp__sub_82184E18, PlaceGem, uint32_t(uint32_t, uint32_t, uint32_t, uint32_t));

namespace {

constexpr uint32_t kPlaceGemSlot = 0x40;          // slot 16 of the highway object's table
constexpr uint32_t kPlaceGemFunction = 0x82184E18;
constexpr uint32_t kNotesClock = 0x82993A58;      // the notes' time, a double (sub_823D1168)
constexpr uint32_t kGemFlagFloat = 0x828B12AC;    // $pause_grace_period's copy: sub_8219F240's flag is 0 while above 0

// sub_8219F240's loop, on the hook's thread's own guest context (src/guest_call.h). Placing a gem past the highway's
// end can remove it: the last gem takes its index, which the function then hands back one lower.
bool PlaceGems(PPCRegister& r1, uint8_t* base, uint32_t highway) {
  const uint32_t table = guest_qb::L32(base, highway);
  if (!table || guest_qb::L32(base, table + kPlaceGemSlot) != kPlaceGemFunction) return false;
  ghwor::GuestCall call(r1);
  if (!call) return false;
  uint64_t clock_bits = (uint64_t(guest_qb::L32(base, kNotesClock)) << 32) | guest_qb::L32(base, kNotesClock + 4);
  double clock;
  std::memcpy(&clock, &clock_bits, 8);
  const uint32_t flag = ghwor::ingame_menu::LoadF(base, kGemFlagFloat) > 0.0f ? 0u : 1u;
  const uint32_t index = call.Scratch(0x10);
  const uint32_t time = call.Scratch(0x0C);
  for (int32_t i = 0; i < int32_t(guest_qb::L32(base, highway + ghwor::ingame_menu::kGemCount));
       i = int32_t(guest_qb::L32(base, index)) + 1) {
    guest_qb::S32(base, index, uint32_t(i));
    ghwor::ingame_menu::StoreF(base, time, float(clock));
    call(PlaceGem, highway, index, time, flag);
  }
  return true;
}

}  // namespace

// [[midasm_hook]] 0x8219B69C (hooks/ingame_menu.toml; the end of UpdateGemPositions' work, r26 = a player's highway
// object, +4 its player): the gems on it put on the lanes of the panel's new shape, once after each reshape
// (morph_scroll_speed calls updategempositions after generate_pos_table and set_highway_speed). At the end, since the
// function has just worked out each gem's start again from its note and the new time on the highway: placed at the entry,
// a gem kept the start of the time before (a note half a second away went past the strike line when the time got shorter).
void GHWoRMenuGemLanesHook(PPCRegister& r1, PPCRegister& r26) {
  using namespace ghwor::ingame_menu;
  const uint32_t mask = g_relane.load(std::memory_order_acquire);
  if (!mask || !r26.u32) return;
  uint8_t* base = guest_qb::GuestBase();
  if (!base) return;
  const uint32_t hw = r26.u32;
  const uint32_t player = guest_qb::L32(base, hw + 4);
  if (player < 1 || player > 4 || !(mask & (1u << (player - 1)))) return;
  g_relane.fetch_and(~(1u << (player - 1)), std::memory_order_acq_rel);
  g_gems_wait.store(true, std::memory_order_relaxed);
  const uint32_t count = std::min(guest_qb::L32(base, hw + kGemCount), kGemsMax);
  const Lanes before = g_old_lanes[player - 1];
  const Lanes after = PosTableLanes(base, player);
  float top = 1, bottom = 1, height = 1;
  if (before.valid() && after.valid()) {
    top = after.top / before.top;
    // The strike line's lanes by the buttons' places (generate_pos_table's SetButtonData), where the strings end.
    bottom = before.button > 0 && after.button > 0 ? after.button / before.button : after.bottom / before.bottom;
    height = after.height / before.height;
    for (uint32_t i = 0; i < count; ++i) {
      const uint32_t at = hw + 4 * i;
      StoreF(base, at + kGemStartX, LoadF(base, at + kGemStartX) * top);
      StoreF(base, at + kGemEndX, LoadF(base, at + kGemEndX) * bottom);
      for (const uint32_t y : {kGemStartY, kGemEndY}) {
        StoreF(base, at + y, after.playline + (LoadF(base, at + y) - before.playline) * height);
      }
      StoreF(base, at + kGemStartScaleX, LoadF(base, at + kGemStartScaleX) * top);
      StoreF(base, at + kGemStartScaleY, LoadF(base, at + kGemStartScaleY) * top);
      StoreF(base, at + kGemEndScaleX, LoadF(base, at + kGemEndScaleX) * bottom);
      StoreF(base, at + kGemEndScaleY, LoadF(base, at + kGemEndScaleY) * bottom);
    }
  }
  uint32_t waiting = 0;
  uint64_t clock_bits = (uint64_t(guest_qb::L32(base, kNotesClock)) << 32) | guest_qb::L32(base, kNotesClock + 4);
  double clock;
  std::memcpy(&clock, &clock_bits, 8);
  for (uint32_t i = 0; i < count; ++i) waiting += LoadF(base, hw + 4 * i + kGemStart) > float(clock);
  // Their elements placed at once, and the hit window's band: the game places them every game frame (the object's slot
  // 16, a gem by its index), and none passes in the pause.
  const bool placed = PlaceGems(r1, base, hw);
  ghwor::hit_window_band::Place(r1, hw);
  REXLOG_INFO("[ingame menu] player {}: {} gems on the highway put on the new lanes (top x {:.3f}, bottom x {:.3f}, "
              "heights x {:.3f}, strike line {:.0f} -> {:.0f}), {} of them not on it yet{}",
              player, count, top, bottom, height, before.playline, after.playline, waiting,
              placed ? ", placed" : ", placed at the next game frame (no live context, or another highway class)");
}

// [[midasm_hook]] 0x821854A4 (hooks/ingame_menu.toml; sub_82184E18, a gem or beat line outside the highway's time,
// hidden): r31 = the highway object, r24 -> the gem's index, r22 -> the time, r30 = the frames it has been so. After ten
// the game removes it: a note played, or one of a song taken back. After a reshape to a shorter time on the highway
// there is a third kind, the gems made for the longer one whose new start is still to come: nothing makes them again
// (the song's stepper is past them), so they stay hidden until then, when the game shows them. Else no note was seen for as
// long as the two times differ. The game makes no gem before its start, so a start after the making tells them.
void GHWoRMenuGemWaitsHook(PPCRegister& r22, PPCRegister& r24, PPCRegister& r30, PPCRegister& r31) {
  using namespace ghwor::ingame_menu;
  if (!g_gems_wait.load(std::memory_order_relaxed)) return;
  const uint8_t* base = guest_qb::GuestBase();
  if (!base) return;
  const uint32_t at = r31.u32 + 4 * guest_qb::L32(base, r24.u32);
  const float now = LoadF(base, r22.u32), start = LoadF(base, at + kGemStart), made = LoadF(base, at + kGemMade);
  constexpr float kBack = 0.25f;  // a song taken back further than this before the making: the game's own removal
  if (now < start && start > made + 0.001f && now > made - kBack) r30.s64 = std::min<int64_t>(r30.s32, 8);
}
