// ghwor - the game's own settings (see settings.h).

#include "settings.h"

#include <string>

namespace ghwor {

Settings& GetSettings() {
  static Settings settings;
  return settings;
}

rex::Result<void> RegisterSettings(rex::SettingsRegistry& registry) {
  Settings& settings = GetSettings();
  REX_TRY_VOID(registry.Register(settings));
  // The cvar names before SDK 0.13: ghwor.frame_rate was ghwor_frame_rate. The importers' were named either way
  // (imported_characters_off, ghwor_imported_characters), so an imported_* setting takes both names.
  for (rex::SettingBase* setting : settings.GetOwnedSettings()) {
    const std::string& name = setting->GetName();
    const std::string short_name = name.substr(name.find('.') + 1);
    registry.AddAlias("ghwor_" + short_name, name);
    if (short_name.starts_with("imported_")) {
      registry.AddAlias(short_name, name);
    }
  }
  return rex::Ok();
}

}  // namespace ghwor
