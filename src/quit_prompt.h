// ghwor - quitting from the main menu (src/quit_prompt.cpp).
#pragma once

namespace rex::ui {
class IUISystem;
}  // namespace rex::ui

namespace ghwor {

// Gives the main menu's hook (GHWoRQuitPromptHook) the UI system whose quit prompt it offers (from the app's OnInit,
// with GetUI()). Until then the hook offers nothing.
void RegisterQuitPrompt(rex::ui::IUISystem& ui);

}  // namespace ghwor
