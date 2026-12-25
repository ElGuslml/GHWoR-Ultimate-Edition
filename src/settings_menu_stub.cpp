// ghwor - settings_menu.h where the launcher does not build (not Windows): no settings menu inside the game.

#include "settings_menu.h"

namespace ghwor::settings_menu {

void Register(rex::ui::IUISystem&) {}

uint32_t GlobalsBytes() { return 0; }

void SetGlobals(uint8_t*, guest_qb::Arena&) {}

void OnMainFrame() {}

}  // namespace ghwor::settings_menu
