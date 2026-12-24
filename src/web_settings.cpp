#include "web_settings.h"

#include <rex/logging/log_category.h>
#include <rex/settings_registry.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <map>
#include <vector>

#include "ingame_menu.h"
#include "settings.h"

namespace ghwor::web_settings {
namespace {

// `values`: "" a switch, "a|b|c" the choices, "40:120:5" a range and its step, "@pictures" a file of the highway folder,
// "@keys" keys with commas between them. `live`: changed while the game runs, else at its next start.
struct Known {
  const char* name;
  const char* values;
  bool live;
};
constexpr Known kKnown[] = {
    {"ghwor.highway_image", "@pictures", true},
    {"ghwor.highway_style", "original|dark", true},
    {"ghwor.highway_scale", "40:120:5", true},
    {"ghwor.highway_width", "50:120:5", true},
    {"ghwor.highway_length", "100|125|150|170", true},
    {"ghwor.highway_perspective", "25:150:5", true},
    {"ghwor.highway_opacity", "0:100:10", true},
    {"ghwor.highway_dim", "off|auto|90|80|70|60|50|40", true},
    {"ghwor.highway_keep_speed", "", true},
    {"ghwor.hit_window_band", "", false},
    {"ghwor.fx_hit_burst", "", false},
    {"ghwor.fx_sustain", "", false},
    {"ghwor.fx_open_note", "", false},
    {"ghwor.fx_star_power_burst", "", false},
    {"ghwor.crowd", "", false},
    {"ghwor.imported_venues", "", false},
    {"ghwor.imported_encore_intro", "", false},
    {"ghwor.auto_assign_characters", "all|bots|off", false},
    {"ghwor.imported_band_look_ghm", "off|normal|alternate|zombie", false},
    {"ghwor.imported_band_look_ghvh", "off|normal|alternate", false},
    {"ghwor.imported_kit_ghvh", "1|2|3|4|5", false},
    {"ghwor.imported_guests_gh3", "on|off", false},
    {"ghwor.imported_guests_gha", "on|off", false},
    {"ghwor.imported_guests_ghwt", "on|off", false},
    {"ghwor.imported_guests_ghm", "on|off", false},
    {"ghwor.imported_guests_gh5", "on|off", false},
    {"ghwor.imported_guests_bh", "on|off", false},
    {"ghwor.hit_preset", "wor|casual|precise|custom", false},
    {"ghwor.hit_window_ms", "40:216:4", false},
    {"ghwor.strum_leniency_ms", "20:120:2", false},
    {"ghwor.infinite_front_end", "", false},
    {"ghwor.anti_ghosting", "", false},
    {"ghwor.strum_miss_overstrum", "", false},
    {"ghwor.sustain_leniency_ms", "0:200:5", true},
    {"ghwor.clonehero_notes", "", false},
    {"ghwor.show_lyrics", "", false},
    {"ghwor.lyrics_size", "50|75|100|125", true},
    {"ghwor.songlist_ignore_the", "", false},
    {"ghwor.hide_duplicate_songs", "", true},
    {"ghwor.dlc_with_its_game", "", false},
    {"ghwor.stage_each_song", "", true},
    {"ghwor.all_stages", "", true},
    {"ghwor.skip_intro", "", false},
    {"ghwor.miss_lower", "", true},
    {"ghwor.miss_volume", "0:100:10", true},
    {"ghwor.whammy_sound", "", false},
    {"ghwor.speed_keep_pitch", "", false},
    {"ghwor.star_power_reverb", "", false},
    {"ghwor.fx_bloom", "", false},
    {"ghwor.fx_color", "", false},
    {"ghwor.fx_grain", "", false},
    {"ghwor.fx_vignette", "", false},
    {"ghwor.fx_depth_of_field", "", false},
    {"ghwor.fx_motion_blur", "", false},
    {"ghwor.fx_ambient_occlusion", "", false},
    {"hid.keybind_a", "@keys", false},
    {"hid.keybind_b", "@keys", false},
    {"hid.keybind_y", "@keys", false},
    {"hid.keybind_x", "@keys", false},
    {"hid.keybind_left_shoulder", "@keys", false},
    {"hid.keybind_dpad_up", "@keys", false},
    {"hid.keybind_dpad_down", "@keys", false},
    {"hid.keybind_dpad_left", "@keys", false},
    {"hid.keybind_dpad_right", "@keys", false},
    {"hid.keybind_song_star", "@keys", false},
    {"hid.keybind_song_whammy", "@keys", false},
    {"hid.keybind_back", "@keys", false},
    {"hid.keybind_start", "@keys", false},
};

// Saved for the next start, where the running game does not take a change. Only the server's thread uses it.
std::map<std::string, std::string, std::less<>> g_pending;

void AppendJson(std::string& out, std::string_view s) {
  out += '"';
  for (const char c : s) {
    if (c == '"' || c == '\\') out += '\\';
    if (static_cast<unsigned char>(c) < 0x20) out += ' ';
    else out += c;
  }
  out += '"';
}

std::vector<std::string> Pictures() {
  std::vector<std::string> out;
  std::error_code ec;
  const std::filesystem::path folder = std::filesystem::u8path(GetSettings().highway_folder.Get());
  if (folder.empty()) return out;
  for (const auto& entry : std::filesystem::directory_iterator(folder, ec)) {
    std::string end = entry.path().extension().string();
    std::transform(end.begin(), end.end(), end.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    if (end == ".png" || end == ".jpg" || end == ".jpeg" || end == ".bmp" || end == ".tga") {
      const std::u8string name = entry.path().filename().u8string();
      out.emplace_back(name.begin(), name.end());
    }
  }
  std::sort(out.begin(), out.end());
  return out;
}

std::vector<std::string> Split(std::string_view s) {
  std::vector<std::string> out;
  for (size_t at = 0; at <= s.size();) {
    const size_t end = std::min(s.find('|', at), s.size());
    out.emplace_back(s.substr(at, end - at));
    at = end + 1;
  }
  return out;
}

bool Range(const char* values, int& low, int& high, int& step) {
  return std::sscanf(values, "%d:%d:%d", &low, &high, &step) == 3;
}

bool Valid(const Known& k, const std::string& value) {
  const std::string_view values = k.values;
  int low = 0, high = 0, step = 0;
  if (values.empty()) return value == "true" || value == "false";
  if (values == "@keys") {
    return value.size() <= 100 && std::all_of(value.begin(), value.end(), [](unsigned char c) {
      return std::isalnum(c) || (c && std::string_view(" ,;'./-=[]`").find(char(c)) != std::string_view::npos);
    });
  }
  if (values == "@pictures") {
    if (value.empty() || value == "<random>") return true;
    const std::vector<std::string> have = Pictures();
    return value.find_first_of("\"\\|\r\n") == std::string::npos && std::find(have.begin(), have.end(), value) != have.end();
  }
  if (Range(k.values, low, high, step)) {
    if (value.empty() || value.size() > 4 || value.find_first_not_of("0123456789") != std::string::npos) return false;
    const int n = std::atoi(value.c_str());
    return n >= low && n <= high;
  }
  const std::vector<std::string> choices = Split(values);
  return std::find(choices.begin(), choices.end(), value) != choices.end();
}

std::string SettingsJson() {
  std::string out = "{\"settings\":[";
  bool first = true;
  for (const Known& k : kKnown) {
    const rex::Result<rex::SettingBase*> found = rex::GetSettingsRegistry().Find(k.name);
    if (!found) continue;
    const rex::SettingBase& s = **found;
    out += first ? "{\"name\":" : ",{\"name\":";
    first = false;
    AppendJson(out, k.name);
    out += ",\"value\":";
    const auto pending = g_pending.find(std::string_view(k.name));
    AppendJson(out, pending != g_pending.end() ? pending->second : s.GetText());
    out += ",\"values\":";
    AppendJson(out, k.values);
    out += std::string(",\"live\":") + (k.live ? "true" : "false") + "}";
  }
  out += "],\"pictures\":[";
  first = true;
  for (const std::string& name : Pictures()) {
    if (!first) out += ',';
    first = false;
    AppendJson(out, name);
  }
  return out + "]}";
}

}  // namespace

std::pair<int, std::string> Handle(std::string_view method, std::string_view path, const std::string& body) {
  if (method == "GET" && path == "/settings") return {200, SettingsJson()};
  constexpr std::string_view kSet = "/setting/";
  if (method != "POST" || path.substr(0, kSet.size()) != kSet) return {404, "{\"error\":\"page\"}"};
  const std::string_view name = path.substr(kSet.size());
  const auto k = std::find_if(std::begin(kKnown), std::end(kKnown), [&](const Known& x) { return name == x.name; });
  if (k == std::end(kKnown)) return {404, "{\"error\":\"setting\"}"};
  if (!Valid(*k, body)) return {400, "{\"error\":\"value\"}"};
  const rex::Result<rex::SettingBase*> found = rex::GetSettingsRegistry().Find(name);
  if (!found) return {404, "{\"error\":\"setting\"}"};
  const bool text = (*found)->GetType() == rex::SettingType::kString;
  const rex::Result<void> set = rex::GetSettingsRegistry().SetText(name, body);
  const bool now = set && (*found)->GetText() == body;
  if (now) g_pending.erase(std::string(name));
  else g_pending[std::string(name)] = body;
  std::string key(name);
  if (key.starts_with("ghwor.")) key.replace(0, 6, "ghwor_");
  ingame_menu::SaveOptions({{key, text ? "\"" + body + "\"" : body}});
  if (now && k->live) ingame_menu::Apply(name.substr(6));
  REXLOG_INFO("[phone page] {} = {}{}", name, body, now ? "" : " from the next start");
  return {200, "{\"ok\":true}"};
}

}  // namespace ghwor::web_settings
