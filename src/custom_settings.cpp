// ghwor - "Custom Settings" in the song list's options: the scripts' globals (custom_settings.h, local_docs/174).

#include "custom_settings.h"

#include "guest_qb.h"
#include "settings.h"

#include <rex/logging/log_category.h>

#include <utility>
#include <vector>

namespace {

using namespace guest_qb;

// The texts in the game's language (kernel.user_language: 3 German, 4 French, 5 Spanish, 6 Italian, else English).
// The modifiers' own rows are the game's texts (guitar_hero_cheats' options, "All HOPOs: On"); All Strums is ours.
// speed and percent are FormatText formats: %a the percentage, %b the sign.
std::vector<std::pair<const char*, const char*>> Texts() {
  switch (ghwor::SettingValue<uint32_t>("kernel.user_language", 1)) {
    case 3:
      return {{"entry", "Eigene Einstellungen >"}, {"title", "EIGENE EINSTELLUNGEN"},
              {"modifiers", "Modifikatoren >"}, {"modifiers_title", "MODIFIKATOREN"},
              {"speed", "Songtempo: %a %b >"}, {"speed_title", "SONGTEMPO"}, {"percent", "%a %b"},
              {"all_strums_off", "Alles anschlagen: Aus"}, {"all_strums_on", "Alles anschlagen: An"},
              {"reset", "Alle ausschalten"}};
    case 4:
      return {{"entry", "Param\xC3\xA8tres personnalis\xC3\xA9s >"}, {"title", "PARAM\xC3\x88TRES PERSONNALIS\xC3\x89S"},
              {"modifiers", "Modificateurs >"}, {"modifiers_title", "MODIFICATEURS"},
              {"speed", "Vitesse de la chanson : %a %b >"}, {"speed_title", "VITESSE DE LA CHANSON"},
              {"percent", "%a %b"}, {"all_strums_off", "Tout gratt\xC3\xA9 : D\xC3\xA9sactiv\xC3\xA9"},
              {"all_strums_on", "Tout gratt\xC3\xA9 : Activ\xC3\xA9"}, {"reset", "Tout d\xC3\xA9sactiver"}};
    case 5:
      return {{"entry", "Ajustes personalizados >"}, {"title", "AJUSTES PERSONALIZADOS"},
              {"modifiers", "Modificadores >"}, {"modifiers_title", "MODIFICADORES"},
              {"speed", "Velocidad de la canci\xC3\xB3n: %a %b >"}, {"speed_title", "VELOCIDAD DE LA CANCI\xC3\x93N"},
              {"percent", "%a %b"}, {"all_strums_off", "Todo rasgueado: Desactivado"},
              {"all_strums_on", "Todo rasgueado: Activado"}, {"reset", "Desactivar todos"}};
    case 6:
      return {{"entry", "Impostazioni personalizzate >"}, {"title", "IMPOSTAZIONI PERSONALIZZATE"},
              {"modifiers", "Modificatori >"}, {"modifiers_title", "MODIFICATORI"},
              {"speed", "Velocit\xC3\xA0 del brano: %a %b >"}, {"speed_title", "VELOCIT\xC3\x80 DEL BRANO"},
              {"percent", "%a %b"}, {"all_strums_off", "Tutto pennato: Disattivato"},
              {"all_strums_on", "Tutto pennato: Attivato"}, {"reset", "Disattiva tutti"}};
    default:
      return {{"entry", "Custom Settings >"}, {"title", "CUSTOM SETTINGS"},
              {"modifiers", "Modifiers >"}, {"modifiers_title", "MODIFIERS"},
              {"speed", "Song Speed: %a %b >"}, {"speed_title", "SONG SPEED"}, {"percent", "%a %b"},
              {"all_strums_off", "All Strums: Off"}, {"all_strums_on", "All Strums: On"},
              {"reset", "Turn All Off"}};
  }
}

// guitar_hero_cheats' entries (19 in the game as it ships; ghwor_cs_values holds one value each).
uint32_t CheatCount(const uint8_t* base) {
  const uint32_t cheats = GlobalArray(base, "guitar_hero_cheats");
  const uint32_t n = cheats ? L32(base, cheats + 4) : 0;
  return n && n <= 64 ? n : 19;
}

}  // namespace

namespace custom_settings {

uint32_t GlobalsBytes() {
  // 7 globals, the texts' struct (10 components and their texts), the values' array (64 at most).
  return 7 * 20 + 8 + 10 * 16 + 10 * 96 + 12 + 64 * 4;
}

bool SetGlobals(uint8_t* base, Arena& arena) {
  StructBuilder texts(base, arena);
  for (const auto& [key, text] : Texts()) texts.Add(QbKey(key), kTypeWideString, GuestWideString(base, arena, text));
  const std::vector<uint32_t> values(CheatCount(base), 0);
  const bool on = ghwor::GetSettings().custom_settings.Get();
  const bool ok = !arena.failed() &&
                  SetGlobal(base, arena, QbKey("ghwor_cs_on"), kTypeInteger, on ? 1 : 0) &&
                  SetGlobal(base, arena, QbKey("ghwor_cs_texts"), kTypeStruct, texts.address()) &&
                  SetGlobal(base, arena, QbKey("ghwor_cs_values"), kTypeArray,
                            MakeArray(base, arena, kTypeInteger, values, 0)) &&
                  SetGlobal(base, arena, QbKey("ghwor_cs_all_strums"), kTypeInteger, 0) &&
                  SetGlobal(base, arena, QbKey("ghwor_cs_speed"), kTypeInteger, 100) &&
                  SetGlobal(base, arena, QbKey("ghwor_cs_main_options"), kTypeArray,
                            MakeArray(base, arena, kTypeStruct, {}, 0x00010000));
  if (!ok) {
    REXLOG_WARN("[custom settings] the globals not made: the song's options as the game's");
  } else {
    REXLOG_INFO("[custom settings] {} in the song's options ({} modifiers of the game)", on ? "on" : "off",
                values.size());
  }
  return ok;
}

}  // namespace custom_settings
