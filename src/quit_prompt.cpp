// ghwor - quitting from the main menu.
//
// The game has no way out of itself (on the console the dashboard was). In the main menu, B now asks whether to quit
// the game: the SDK's quit prompt (rex::ui::IUISystem::OfferQuitPrompt), a dialog in the game's
// language where A quits (the window closes, as with its close button) and B cancels. The game does not see those
// presses. GH Van Halen also offered it on its title screen ("PRESS ANY BUTTON TO ROCK"); this game has none: after
// the intro video and the autosave notice ("CONTINUE") it opens the main menu (Play, Create, Shop, My Stuff, Options;
// Party Play on Y), as GH5 opened Party Play.
//
// The game's screens are made of screen elements that its scripts create and destroy (CreateScreenElement,
// sub_823C6BF0; DestroyScreenElement, sub_823C6708: the script function table), each with an id, the checksum of its
// name. One of them is on the main menu only: 0x55074978, destroyed by the script 0xA7A635C3 that ui_destroy_mainmenu
// calls (DATA/COMPRESSED/PAK/qb.pab.xen). GH5's and GH Van Halen's main menu container, 0xA7988D2C, is still in this
// game's scripts but never exists: found by listing the table's ids in the main menu, in its Options and Play submenus
// and under its "Getting Started" message (2026-11-01, temporary logging); 0x55074978 is the one id present in the
// main menu and in none of the others. The engine finds an element by id in a hash table (sub_823CC0B0,
// GH5's sub_82216F98 instruction for instruction, the table object at [0x829A8854]); the hook reads the same table
// once per frame on the main thread, which runs the scripts, and offers the prompt while that element exists and no
// dialog box does (0xCC5FECBC, dialog_box_container, as GH5's: a message box over the menu takes B itself; GH Van
// Halen's popupelement). ui.quit_prompt = false (an SDK setting) disables it.

#include "quit_prompt.h"

#include "player_slots.h"
#include "players.h"

#include <rex/logging/log_category.h>
#include <rex/ppc/context.h>
#include <rex/kernel/title_runtime.h>
#include <rex/ui/ui_system.h>

#include <atomic>
#include <cstdint>
#include <cstring>

namespace {

constexpr uint32_t kElementTable = 0x829A8854;  // the screen elements' table object (a pointer)
constexpr uint32_t kMainMenuContainer = 0x55074978;  // GH5's 0xA7988D2C
constexpr uint32_t kPlayMenu = 0xD84DF594;  // QBKey("mainmenu_play_id"), the main menu's Play
constexpr uint32_t kDialogBox = 0xCC5FECBC;  // QBKey("dialog_box_container")

// The UI system that shows the prompt (RegisterQuitPrompt; null before it). The app stops the title before the UI
// system goes away, so the hook never sees it destroyed.
std::atomic<rex::ui::IUISystem*> g_ui{nullptr};

const uint8_t* GuestBase() {
  rex::kernel::TitleRuntime* runtime = REX_RUNTIME();
  return runtime ? runtime->GetMembase().GetBase() : nullptr;
}

uint32_t Load32(const uint8_t* base, uint32_t address) {
  uint32_t value;
  std::memcpy(&value, base + address, 4);
  return __builtin_bswap32(value);
}

// sub_823CC0B0: the element with this id, or 0. The table object holds two hash tables (+12, +16; GH Van Halen's +8,
// +12), each {uint32 bits, entry* buckets, ..., uint8 keep_empty at +21}; an entry is {uint32 key, uint32 value,
// entry* next} and the chain starts at buckets[id & ((1 << bits) - 1)].
uint32_t FindElement(const uint8_t* base, uint32_t id) {
  const uint32_t table = Load32(base, kElementTable);
  if (!table) {
    return 0;
  }
  for (uint32_t offset : {12u, 16u}) {
    const uint32_t hash = Load32(base, table + offset);
    if (!hash) {
      continue;
    }
    const uint32_t bits = Load32(base, hash);
    const uint32_t buckets = Load32(base, hash + 4);
    if (!buckets || bits > 24) {
      continue;
    }
    uint32_t entry = buckets + (id & ((1u << bits) - 1)) * 12;
    for (int length = 0; entry && length < 4096; ++length) {
      if (Load32(base, entry) == id) {
        if (const uint32_t value = Load32(base, entry + 4)) {
          return value;
        }
        break;
      }
      entry = Load32(base, entry + 8);
    }
  }
  return 0;
}

}  // namespace

// [[midasm_hook]] 0x8242C510 (sub_8242C450, the main thread's frame, before it waits for the previous one): once per
// frame.
void GHWoRQuitPromptHook() {
  const uint8_t* base = GuestBase();
  if (!base) {
    return;
  }
  const bool main_menu = FindElement(base, kMainMenuContainer) != 0;
  const bool dialog = FindElement(base, kDialogBox) != 0;
  static int last_state = -1;
  const int state = (main_menu ? 1 : 0) | (dialog ? 2 : 0);
  if (state != last_state) {
    REXLOG_DEBUG("[quit_prompt] main menu {} dialog {}", main_menu, dialog);
    last_state = state;
  }
  ghwor::UpdatePressWindow(dialog);
  ghwor::player_slots::Update(main_menu, FindElement(base, kPlayMenu) != 0, dialog);
  if (main_menu && !dialog) {
    if (rex::ui::IUISystem* ui = g_ui.load(std::memory_order_acquire)) {
      ui->OfferQuitPrompt();
    }
  }
}

namespace ghwor {

void RegisterQuitPrompt(rex::ui::IUISystem& ui) { g_ui.store(&ui, std::memory_order_release); }

}  // namespace ghwor
