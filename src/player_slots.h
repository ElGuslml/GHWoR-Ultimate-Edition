// ghwor - the players join on the main menu (src/player_slots.cpp, docs/technical/player-slots.md).
#pragma once

#include <cstdint>

namespace guest_qb {
class Arena;
}

namespace rex::ui {
class IUISystem;
}

namespace ghwor::player_slots {

// Gives the SDK its bar of players (ghwor.player_slots; nothing with it off). Once, from the app's OnInit.
void Register(rex::ui::IUISystem& ui);

// Each frame on the game's main thread (src/quit_prompt.cpp's hook): whether the main menu shows, its Play menu, and a
// dialog box over either.
void Update(bool main_menu, bool play_menu, bool dialog);

// The scripts' globals (src/imported_characters.cpp's LoadScripts), and the memory they take.
uint32_t GlobalsBytes();
void SetGlobals(uint8_t* base, guest_qb::Arena& arena);

}  // namespace ghwor::player_slots
