// ghwor - "Custom Settings" in the song list's options: the scripts' globals and All Strums (custom_settings.h,
// local_docs/174, docs/technical/custom-settings.md).
//
// The game's own modifiers (guitar_hero_cheats) are set where the game keeps them: a player's in its player info, the
// band's in a global (the scripts call the game's cheat_set_playerinfo_or_global, as its lobby does). The song reads
// them from there, and the lobby's Extras show the same values. All Strums is ours: ghwor_cs_all_strums, one value
// per player (1-8), read here by two hooks:
// - sub_82192858 builds each note; its HOPO flag (allHOPOs' too) goes to sub_82191E38 in r10: 0 for the player's
//   guitar and bass notes.
// - sub_82188388 says whether a time is in the player's tap phrases (the input logic asks it, and All Taps answers
//   yes): no for that player.
//
// The game plays no cheat in a network game (is_network_game). With online play on every band lobby is one, a player
// alone too, so the cheats' own checks read 0 when nobody else is in the game (ghwor_cs_local, set at each song's
// start by our guitar_support_init_players).

#include "custom_settings.h"

#include "guest_qb.h"
#include "ingame_menu.h"
#include "settings.h"

#include <rex/logging/log_category.h>
#include <rex/ppc/context.h>

#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace guest_qb;

constexpr uint32_t kMaxPlayers = 8;
const uint32_t kAllStrumsKey = QbKey("ghwor_cs_all_strums");
const uint32_t kLocalKey = QbKey("ghwor_cs_local");
const uint32_t kGuitar = QbKey("guitar");
const uint32_t kBass = QbKey("bass");

// The texts in the game's language (kernel.user_language: 3 German, 4 French, 5 Spanish, 6 Italian, else English).
// The modifiers' own rows are the game's texts (guitar_hero_cheats' options, "All HOPOs: On"); All Strums is ours.
// speed, percent and player are FormatText formats (%a a number, %b the sign or the instrument).
std::vector<std::pair<const char*, const char*>> Texts() {
  switch (ghwor::SettingValue<uint32_t>("kernel.user_language", 1)) {
    case 3:
      return {{"entry", "Eigene Einstellungen >"}, {"title", "EIGENE EINSTELLUNGEN"},
              {"modifiers", "Modifikatoren >"}, {"modifiers_title", "MODIFIKATOREN"},
              {"speed", "Songtempo: %a %b >"}, {"speed_title", "SONGTEMPO"}, {"percent", "%a %b"},
              {"all_strums_off", "Alles anschlagen: Aus"}, {"all_strums_on", "Alles anschlagen: An"},
              {"reset", "Alle ausschalten"}, {"band", "Spieler: Ganze Band"}, {"player", "Spieler %a (%b)"},
              {"guitar", "Gitarre"}, {"bass", "Bass"}, {"drum", "Schlagzeug"}, {"vocals", "Gesang"},
              {"band_rows", "F\xC3\xBCr die ganze Band:"},
              {"chars", "Besondere Charaktere >"}, {"chars_title", "BESONDERE CHARAKTERE"}, {"who", "Wer sie spielt: %a"},
              {"who_all", "Alle"}, {"who_bots", "Nur Bots"}, {"who_off", "Niemand"}, {"band_row", "Band von %a: %b"},
              {"guests_row", "G\xC3\xA4ste von %a: %b"}, {"kit_row", "Alex' Schlagzeug: %a"}, {"v_off", "Aus"},
              {"v_on", "An"}, {"v_normal", "Normal"}, {"v_80s", "80er"}, {"v_young", "Jung"}, {"v_zombie", "Zombie"}};
    case 4:
      return {{"entry", "Param\xC3\xA8tres personnalis\xC3\xA9s >"}, {"title", "PARAM\xC3\x88TRES PERSONNALIS\xC3\x89S"},
              {"modifiers", "Modificateurs >"}, {"modifiers_title", "MODIFICATEURS"},
              {"speed", "Vitesse de la chanson : %a %b >"}, {"speed_title", "VITESSE DE LA CHANSON"},
              {"percent", "%a %b"}, {"all_strums_off", "Tout gratt\xC3\xA9 : D\xC3\xA9sactiv\xC3\xA9"},
              {"all_strums_on", "Tout gratt\xC3\xA9 : Activ\xC3\xA9"}, {"reset", "Tout d\xC3\xA9sactiver"},
              {"band", "Joueur : Tout le groupe"}, {"player", "Joueur %a (%b)"}, {"guitar", "Guitare"},
              {"bass", "Basse"}, {"drum", "Batterie"}, {"vocals", "Chant"}, {"band_rows", "Pour tout le groupe :"},
              {"chars", "Personnages sp\xC3\xA9" "ciaux >"}, {"chars_title", "PERSONNAGES SP\xC3\x89" "CIAUX"},
              {"who", "Qui les joue : %a"}, {"who_all", "Tout le monde"}, {"who_bots", "Bots seulement"},
              {"who_off", "Personne"}, {"band_row", "Groupe de %a : %b"}, {"guests_row", "Invit\xC3\xA9s de %a : %b"},
              {"kit_row", "Batterie d'Alex : %a"}, {"v_off", "D\xC3\xA9sactiv\xC3\xA9"}, {"v_on", "Activ\xC3\xA9"},
              {"v_normal", "Normal"}, {"v_80s", "Ann\xC3\xA9" "es 80"}, {"v_young", "Jeune"}, {"v_zombie", "Zombie"}};
    case 5:
      return {{"entry", "Ajustes personalizados >"}, {"title", "AJUSTES PERSONALIZADOS"},
              {"modifiers", "Modificadores >"}, {"modifiers_title", "MODIFICADORES"},
              {"speed", "Velocidad de la canci\xC3\xB3n: %a %b >"}, {"speed_title", "VELOCIDAD DE LA CANCI\xC3\x93N"},
              {"percent", "%a %b"}, {"all_strums_off", "Todo rasgueado: Desactivado"},
              {"all_strums_on", "Todo rasgueado: Activado"}, {"reset", "Desactivar todos"},
              {"band", "Jugador: Toda la banda"}, {"player", "Jugador %a (%b)"}, {"guitar", "Guitarra"},
              {"bass", "Bajo"}, {"drum", "Bater\xC3\xAD" "a"}, {"vocals", "Voz"}, {"band_rows", "Para toda la banda:"},
              {"chars", "Personajes especiales >"}, {"chars_title", "PERSONAJES ESPECIALES"}, {"who", "Qui\xC3\xA9n los usa: %a"},
              {"who_all", "Todos"}, {"who_bots", "Solo bots"}, {"who_off", "Nadie"}, {"band_row", "Banda de %a: %b"},
              {"guests_row", "Invitados de %a: %b"}, {"kit_row", "Kit de Alex: %a"}, {"v_off", "Desactivado"},
              {"v_on", "Activado"}, {"v_normal", "Normal"}, {"v_80s", "A\xC3\xB1os 80"}, {"v_young", "Joven"},
              {"v_zombie", "Zombi"}};
    case 6:
      return {{"entry", "Impostazioni personalizzate >"}, {"title", "IMPOSTAZIONI PERSONALIZZATE"},
              {"modifiers", "Modificatori >"}, {"modifiers_title", "MODIFICATORI"},
              {"speed", "Velocit\xC3\xA0 del brano: %a %b >"}, {"speed_title", "VELOCIT\xC3\x80 DEL BRANO"},
              {"percent", "%a %b"}, {"all_strums_off", "Tutto pennato: Disattivato"},
              {"all_strums_on", "Tutto pennato: Attivato"}, {"reset", "Disattiva tutti"},
              {"band", "Giocatore: Tutta la band"}, {"player", "Giocatore %a (%b)"}, {"guitar", "Chitarra"},
              {"bass", "Basso"}, {"drum", "Batteria"}, {"vocals", "Voce"}, {"band_rows", "Per tutta la band:"},
              {"chars", "Personaggi speciali >"}, {"chars_title", "PERSONAGGI SPECIALI"}, {"who", "Chi li usa: %a"},
              {"who_all", "Tutti"}, {"who_bots", "Solo bot"}, {"who_off", "Nessuno"}, {"band_row", "Band di %a: %b"},
              {"guests_row", "Ospiti di %a: %b"}, {"kit_row", "Batteria di Alex: %a"}, {"v_off", "Disattivato"},
              {"v_on", "Attivato"}, {"v_normal", "Normale"}, {"v_80s", "Anni '80"}, {"v_young", "Giovane"},
              {"v_zombie", "Zombie"}};
    default:
      return {{"entry", "Custom Settings >"}, {"title", "CUSTOM SETTINGS"},
              {"modifiers", "Modifiers >"}, {"modifiers_title", "MODIFIERS"},
              {"speed", "Song Speed: %a %b >"}, {"speed_title", "SONG SPEED"}, {"percent", "%a %b"},
              {"all_strums_off", "All Strums: Off"}, {"all_strums_on", "All Strums: On"},
              {"reset", "Turn All Off"}, {"band", "Player: Whole Band"}, {"player", "Player %a (%b)"},
              {"guitar", "Guitar"}, {"bass", "Bass"}, {"drum", "Drums"}, {"vocals", "Vocals"},
              {"band_rows", "For the whole band:"},
              {"chars", "Special Characters >"}, {"chars_title", "SPECIAL CHARACTERS"}, {"who", "Who plays them: %a"},
              {"who_all", "Everyone"}, {"who_bots", "Bots only"}, {"who_off", "Nobody"}, {"band_row", "%a band: %b"},
              {"guests_row", "%a guests: %b"}, {"kit_row", "Alex's kit: %a"}, {"v_off", "Off"}, {"v_on", "On"},
              {"v_normal", "Normal"}, {"v_80s", "80s"}, {"v_young", "Young"}, {"v_zombie", "Zombie"}};
  }
}

// The calibration screen's orange pill (local_docs/179 step 1, src/imported_scripts.cpp "The calibration's range"):
// the step with the orange fret held. Capitals, as the game's pills. Not Custom Settings', made here with its texts.
const char* CalibrationStepText() {
  switch (ghwor::SettingValue<uint32_t>("kernel.user_language", 1)) {
    case 3:
      return "HALTEN: 10-MS-SCHRITTE";
    case 4:
      return "MAINTENIR : PAS DE 10 MS";
    case 5:
      return "MANTENER: SALTOS DE 10 MS";
    case 6:
      return "TIENI PREMUTO: PASSI DI 10 MS";
    default:
      return "HOLD: 10 MS STEPS";
  }
}

// The main menu's red pill (src/imported_scripts.cpp "The main menu's quit pill"): B quits there (the SDK's quit
// prompt, src/quit_prompt.cpp). Capitals, as the game's pills. Not Custom Settings', made here with its texts.
const char* QuitText() {
  switch (ghwor::SettingValue<uint32_t>("kernel.user_language", 1)) {
    case 3:
      return "SPIEL BEENDEN";
    case 4:
      return "QUITTER LE JEU";
    case 5:
      return "SALIR DEL JUEGO";
    case 6:
      return "ESCI DAL GIOCO";
    default:
      return "QUIT GAME";
  }
}

// Whether player `player` (1-8) has All Strums on.
bool AllStrums(const uint8_t* base, uint32_t player) {
  if (!base || player < 1 || player > kMaxPlayers) return false;
  const uint32_t node = GlobalNode(base, kAllStrumsKey);
  if (!node || base[node + 2] != kTypeArray) return false;
  const uint32_t array = L32(base, node + 12);
  if (!array || L32(base, array + 4) < kMaxPlayers) return false;
  return L32(base, L32(base, array + 8) + 4 * (player - 1)) != 0;
}

// Whether this song is played with nobody else (ghwor_cs_local, set by our guitar_support_init_players at each song's
// start: Custom Settings on and no remote player).
bool LocalGame() {
  const uint8_t* base = GuestBase();
  if (!base) return false;
  const uint32_t node = GlobalNode(base, kLocalKey);
  return node && base[node + 2] == kTypeInteger && L32(base, node + 12) == 1;
}

}  // namespace

namespace custom_settings {

std::map<std::string, std::string> MenuTexts() {
  std::map<std::string, std::string> texts;
  for (const auto& [name, text] : Texts()) texts.emplace(name, text);
  return texts;
}

uint32_t GlobalsBytes() {
  // 8 globals, the texts' struct (32 components and their texts), the All Strums array (8 values).
  // And the calibration screen's step text and the main menu's quit pill (two globals with their texts, a flag).
  return 8 * 20 + 8 + 32 * 16 + 32 * 112 + 12 + kMaxPlayers * 4 + 3 * 20 + 2 * 112;
}

bool SetGlobals(uint8_t* base, Arena& arena) {
  StructBuilder texts(base, arena);
  for (const auto& [key, text] : Texts()) texts.Add(QbKey(key), kTypeWideString, GuestWideString(base, arena, text));
  const std::vector<uint32_t> strums(kMaxPlayers, 0);
  const bool on = ghwor::GetSettings().custom_settings.Get();
  const bool ok = !arena.failed() &&
                  SetGlobal(base, arena, QbKey("ghwor_cs_on"), kTypeInteger, on ? 1 : 0) &&
                  SetGlobal(base, arena, QbKey("ghwor_cs_texts"), kTypeStruct, texts.address()) &&
                  SetGlobal(base, arena, kAllStrumsKey, kTypeArray, MakeArray(base, arena, kTypeInteger, strums, 0)) &&
                  SetGlobal(base, arena, QbKey("ghwor_cs_player"), kTypeInteger, 0) &&
                  SetGlobal(base, arena, kLocalKey, kTypeInteger, 0) &&
                  SetGlobal(base, arena, QbKey("ghwor_cs_save"), kTypeInteger, 0) &&
                  SetGlobal(base, arena, QbKey("ghwor_cs_speed"), kTypeInteger, 100) &&
                  SetGlobal(base, arena, QbKey("ghwor_cs_main_options"), kTypeArray,
                            MakeArray(base, arena, kTypeStruct, {}, 0x00010000)) &&
                  SetGlobal(base, arena, QbKey("ghwor_calibration_step_text"), kTypeWideString,
                            GuestWideString(base, arena, CalibrationStepText())) &&
                  SetGlobal(base, arena, QbKey("ghwor_quit_pill"), kTypeInteger,
                            ghwor::SettingValue<bool>("ui.quit_prompt", true) ? 1 : 0) &&
                  SetGlobal(base, arena, QbKey("ghwor_quit_text"), kTypeWideString,
                            GuestWideString(base, arena, QuitText()));
  if (!ok) {
    REXLOG_WARN("[custom settings] the globals not made: the song's options as the game's");
  } else {
    REXLOG_INFO("[custom settings] {} in the song's options", on ? "on" : "off");
  }
  return ok;
}

// Special Characters' choices (our scripts set $ghwor_cs_save = 1 after one): written into the launcher's options
// file under its names, so the launcher shows them after the game and the next start begins with them.
void OnMainFrame() {
  uint8_t* base = GuestBase();
  if (!base) return;
  const uint32_t save = GlobalNode(base, QbKey("ghwor_cs_save"));
  if (!save || L32(base, save + 12) != 1) return;
  S32(base, save + 12, 0);
  std::map<std::string, std::string> values;
  auto name_of = [&](const char* global, std::initializer_list<const char*> names) -> std::string {
    const uint32_t node = GlobalNode(base, QbKey(global));
    if (!node || base[node + 2] != kTypeName) return "";
    for (const char* n : names) {
      if (L32(base, node + 12) == QbKey(n)) return n;
    }
    return "";
  };
  auto int_of = [&](const char* global, int32_t& out) {
    const uint32_t node = GlobalNode(base, QbKey(global));
    if (!node || base[node + 2] != kTypeInteger) return false;
    out = int32_t(L32(base, node + 12));
    return true;
  };
  for (const char* game : {"ghm", "ghvh"}) {
    const std::string look = name_of((std::string("imported_band_look_now_") + game).c_str(),
                                     {"off", "normal", "alternate", "zombie"});
    if (!look.empty()) values[std::string("imported_band_look_") + game] = "\"" + look + "\"";
  }
  for (const char* game : {"gh3", "gha", "ghwt", "ghm", "gh5", "bh"}) {
    int32_t on = 0;
    if (int_of((std::string("imported_guests_now_") + game).c_str(), on)) {
      values[std::string("imported_guests_") + game] = on == 1 ? "\"on\"" : "\"off\"";
    }
  }
  int32_t kit = 0;
  if (int_of("imported_kit_now_ghvh", kit) && kit >= 1 && kit <= 5) {
    values["imported_kit_ghvh"] = "\"" + std::to_string(kit) + "\"";
  }
  const std::string who = name_of("imported_auto_assign", {"all", "bots", "off"});
  if (!who.empty()) values["ghwor_auto_assign_characters"] = "\"" + who + "\"";
  if (!values.empty()) ghwor::ingame_menu::SaveOptions(std::move(values));
}

}  // namespace custom_settings

// [[midasm_hook]] 0x821933A4 (sub_82192858, a note about to be made: r10 its HOPO flag, r23 the part, [r1 + 492] the
// player): no HOPO for a guitar or bass player with All Strums.
void GHWoRAllStrumsHopoHook(PPCRegister& r1, PPCRegister& r10, PPCRegister& r23) {
  if (r10.u32 == 0 || (r23.u32 != kGuitar && r23.u32 != kBass)) return;
  const uint8_t* base = GuestBase();
  if (base && AllStrums(base, L32(base, r1.u32 + 492))) r10.u64 = 0;
}

// [[midasm_hook]] 0x82188388 (sub_82188388's entry: r3 the player's object, its number at +4): true = returns r3 = 0,
// no tap phrase, for a player with All Strums.
bool GHWoRAllStrumsTapHook(PPCRegister& r3) {
  const uint8_t* base = GuestBase();
  if (!base || r3.u32 < 0x1000 || !AllStrums(base, L32(base, r3.u32 + 4))) return false;
  r3.u64 = 0;
  return true;
}

// [[midasm_hook]]s after the game's cheats read is_network_game (r3, hooks/custom_settings.toml): 0 in a game with
// nobody else. With online play on every band lobby is an internet session and is_network_game is 1 even alone, so
// the game's own cheats (Custom Settings' and its lobby's Extras) were never played.
void GHWoRCustomLocalGameHook(PPCRegister& r3) {
  if (r3.u32 == 1 && LocalGame()) r3.u64 = 0;
}

// The same in the input logic, where the C copy of is_network_game is loaded into r11 (All Taps).
void GHWoRCustomLocalGameR11Hook(PPCRegister& r11) {
  if (r11.u32 == 1 && LocalGame()) r11.u64 = 0;
}

constexpr uint32_t kPitchShifterPitchDesc = 0x82848F18;  // FMOD_DSP_PARAMETERDESC "Pitch": float min, max, default

// [[midasm_hook]]s at the song audio player's three practice checks (hooks/custom_settings.toml, local_docs/174 "The
// pitch"): `cmpwi cr6,r3,1` after its mode is read (sub_820D13A8, +3132 of the player's state; 1 is practice), each
// followed by a test of the speed (+3684) against 1. At a speed but 1 in practice the player makes a pitch shifter
// (effect type 8, at +76), puts the song's streams through it instead of their busses, and sets its pitch to 1 /
// speed. Only practice changes current_speedfactor besides Custom Settings, so a speed but 1 in another mode is
// ours: it reads as practice there, and the music keeps its pitch. `state` is the player's state (+1824).
void GHWoRSongSpeedPitchHook(PPCRegister& r3, PPCRegister& state) {
  if (r3.u32 == 1) return;
  static const bool on = ghwor::GetSettings().speed_keep_pitch.Get();
  if (!on) return;
  uint8_t* base = GuestBase();
  if (!base || state.u32 < 0x1000) return;
  // FMOD's pitch shifter takes a pitch from 0.5 to 2.0 (its parameter's description, "Pitch" at 0x82848F18 in .data:
  // min, max, default), so above 200 % its 1 / speed stopped at 0.5 and the pitch rose again. Its own code (a phase
  // vocoder, sub_8232A810 stores the value as it comes) takes any factor: the description's minimum is lowered once.
  static bool range_set = false;
  if (!range_set) {
    range_set = true;
    if (L32(base, kPitchShifterPitchDesc) == 0x3F000000) S32(base, kPitchShifterPitchDesc, 0x3DCCCCCD);  // 0.5 -> 0.1
  }
  uint32_t bits = L32(base, state.u32 + 3684);
  float speed;
  std::memcpy(&speed, &bits, 4);
  if (speed > 0.0f && speed != 1.0f) r3.u64 = 1;
}

// [[midasm_hook]]s in the note builder sub_82192858 (hooks/custom_settings.toml, local_docs/177): for guitar and bass,
// Mirror (0x82192F04) and Note Shuffle (0x82192C94) first give every lane the note's whole time (r22, r21, r20, r16,
// r19 = r25) when any lane had none, then set each fret's sustain end ([r1+192..208], 0 = no fret) to 1: a sustained
// note keeps its gem and loses its tail (a probe: Sudden Death's first note, yellow ending at 3329, became 1). True =
// the ends are kept (the jump to the code after them); the lanes, the swap or rotation and every other step as the
// game's.
bool GHWoRCheatsKeepSustainsHook() {
  static const bool on = ghwor::GetSettings().cheats_keep_sustains.Get();
  return on;
}
