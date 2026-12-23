// ghwor - the players join on the main menu (ghwor.player_slots; docs/technical/player-slots.md).
//
// Four places at the bottom of the main menu, one for each of the console's users: the first is the profile's (the
// controller that pressed first at the start, src/players.cpp), and Start on another controller takes the next free one.
// The places, the swap of controllers that gives each its number and the bar are the SDK's
// (rex::hid::IInputSystem::OfferPlayers, rex::ui::PlayerBarConfig); here is when they are offered and what they do in
// the game:
// - The main menu (its element, src/quit_prompt.cpp) offers the bar. Its Play menu keeps the others' buttons from the
//   game too: the game makes whoever chooses there its primary controller, and a guest cannot lead a band
//   (guest_can_not_lead). The other menus are the primary controller's by themselves.
// - The band lobby (Quickplay+, the Quest, Competitive) joins the controller that opened it as it starts
//   (ui_init_band_lobby); our ghwor_slots_join_lobby then joins the others in the same way, each in its own column, as
//   the lobby is after a song.
// - Party Play joins the one that opened it once its first song shows (create_freeplay_jump_in_event_handler); our
//   ghwor_slots_join_freeplay sends the others' own button to it.
// - Who joined or left in the lobby is in the places when the main menu shows again (ghwor_slots_from_lobby, before the
//   lobby forgets its players).
// - The main menu left alone goes to Party Play by itself (mainmenu_freeplay_timer), and the game does not see what is done
//   in the bar: a panel open, or a player who joins or leaves, starts its time again (ghwor_slots_busy).
// The scripts read and write globals of ours: 1 for a user that plays, a user being a controller of the game's (0-3).

#include "player_slots.h"

#include "guest_qb.h"
#include "keyboard.h"
#include "player_choices.h"
#include "players.h"
#include "settings.h"
#include "startup.h"
#include <rex/hid/input_system.h>
#include <rex/logging/log_category.h>
#include <rex/ui/player_bar.h>
#include <rex/ui/ui_system.h>

#include <array>
#include <atomic>
#include <string>
#include <utility>

namespace ghwor::player_slots {

namespace {

constexpr uint32_t kUsers = rex::hid::IInputSystem::kMaxUsers;

// Users 1-3: who comes into the lobby and Party Play with the first, and who was in the lobby when it ended.
constexpr std::array<const char*, kUsers> kPlays = {nullptr, "ghwor_slot_1", "ghwor_slot_2", "ghwor_slot_3"};
constexpr std::array<const char*, kUsers> kLobby = {nullptr, "ghwor_slot_lobby_1", "ghwor_slot_lobby_2",
                                                    "ghwor_slot_lobby_3"};
constexpr const char* kLobbyEnded = "ghwor_slot_lobby_ended";
// 1 once the bar was used, until the main menu's timer starts again for it.
constexpr const char* kBusy = "ghwor_slots_busy";

// The UI system that shows the bar, null with the setting off.
std::atomic<rex::ui::IUISystem*> g_ui{nullptr};

// A global's value in place; 0 before the scripts are loaded.
uint32_t Node(const uint8_t* base, const char* name) { return guest_qb::GlobalNode(base, guest_qb::QbKey(name)); }

// The game's names (the SDK's XAM): the profile's, for a guest the one it plays as (src/player_choices.cpp) or "Name
// (1)", within an Xbox 360 gamertag's 15.
std::string UserName(uint32_t user) {
  if (std::string own = player_choices::NameOf(user); !own.empty()) return own;
  std::string name = SettingValue<std::string>("kernel.profile_name", {});
  if (user == 0 || name.empty()) return name;
  const std::string suffix = " (" + std::to_string(user) + ")";
  size_t length = name.size();
  while (length + suffix.size() > 15) {
    --length;
    while (length > 0 && (static_cast<unsigned char>(name[length]) & 0xC0) == 0x80) --length;  // a UTF-8 character whole
  }
  return name.substr(0, length) + suffix;
}

// Who was in the lobby takes a place, who left it there gives it back.
void TakeLobby(uint8_t* base, rex::hid::IInputSystem& input) {
  const uint32_t ended = Node(base, kLobbyEnded);
  if (!ended || guest_qb::L32(base, ended + 12) == 0) return;
  guest_qb::S32(base, ended + 12, 0);
  std::string players = "1";
  for (uint32_t user = 1; user < kUsers; ++user) {
    const uint32_t node = Node(base, kLobby[user]);
    const bool in = node && guest_qb::L32(base, node + 12) == 1;
    input.SetPlayerJoined(user, in);
    if (in) players += " " + std::to_string(user + 1);
  }
  REXLOG_INFO("[players] back from the lobby: players {}", players);
}

void SetBusy(uint8_t* base) {
  if (const uint32_t node = Node(base, kBusy)) guest_qb::S32(base, node + 12, 1);
}

void WritePlayers(uint8_t* base, rex::hid::IInputSystem& input) {
  static std::array<bool, kUsers> last{};
  const rex::hid::IInputSystem::PlayerPlaces places = input.GetPlayerPlaces();
  uint32_t count = 1;  // the first, who may have given up its place until the next Start
  for (uint32_t user = 1; user < kUsers; ++user) {
    const bool plays = places.users[user].joined;
    if (plays) ++count;
    if (const uint32_t node = Node(base, kPlays[user])) guest_qb::S32(base, node + 12, plays ? 1 : 0);
    if (plays != last[user]) {
      last[user] = plays;
      SetBusy(base);
      if (!plays) player_choices::Left(user);
      REXLOG_INFO("[players] player {} {}{}{}", user + 1, plays ? "joined" : "left",
                  plays && places.users[user].keyboard ? " (keyboard)" : "",
                  plays && !places.users[user].device.empty() ? " (" + places.users[user].device + ")" : "");
    }
  }
  player_choices::SetPlayers(count);
}

}  // namespace

void Register(rex::ui::IUISystem& ui) {
  if (!GetSettings().player_slots.Get()) return;
  player_choices::Register();
  rex::ui::PlayerBarConfig config;
  config.name = UserName;
  config.rows = player_choices::Rows;
  config.closed = player_choices::Save;
  ui.SetPlayerBar(std::move(config));
  g_ui.store(&ui, std::memory_order_release);
  REXLOG_INFO("[players] players join on the main menu with START");
}

void Update(bool main_menu, bool play_menu, bool dialog) {
  rex::ui::IUISystem* ui = g_ui.load(std::memory_order_acquire);
  rex::hid::IInputSystem* input = InputSystem();
  uint8_t* base = guest_qb::GuestBase();
  if (!ui || !input || !base) return;
  if (!(main_menu || play_menu)) return player_choices::SetPlayers(player_choices::PlayersInGame());
  // Until someone pressed a button the first press is still to come: it takes the profile, not a place.
  if (!PressWindowDone()) return;
  if (main_menu && !dialog) {
    ui->OfferPlayerBar();
    if (ui->IsPlayerPanelOpen()) SetBusy(base);
  } else {
    input->OfferPlayers(false);
  }
  TakeLobby(base, *input);
  WritePlayers(base, *input);
}

uint32_t GlobalsBytes() { return 8 * 20; }

void SetGlobals(uint8_t* base, guest_qb::Arena& arena) {
  bool ok = guest_qb::SetGlobal(base, arena, guest_qb::QbKey(kLobbyEnded), guest_qb::kTypeInteger, 0);
  ok = guest_qb::SetGlobal(base, arena, guest_qb::QbKey(kBusy), guest_qb::kTypeInteger, 0) && ok;
  for (uint32_t user = 1; user < kUsers; ++user) {
    ok = guest_qb::SetGlobal(base, arena, guest_qb::QbKey(kPlays[user]), guest_qb::kTypeInteger, 0) && ok;
    ok = guest_qb::SetGlobal(base, arena, guest_qb::QbKey(kLobby[user]), guest_qb::kTypeInteger, 0) && ok;
  }
  if (!ok) REXLOG_WARN("[players] the scripts' globals not made: the players join on the game's own screens");
}

}  // namespace ghwor::player_slots
