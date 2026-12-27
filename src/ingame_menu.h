// ghwor - the in-game menu for the note highway (local_docs/155, docs/technical/ingame-menu.md): the SDK's game menu opened
// with BACK in a song's pause, the pause's own elements hidden behind it, every row applied at once.
#pragma once

#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include <rex/ui/game_menu.h>

namespace rex::ui {
class IUISystem;
}

namespace ghwor::ingame_menu {

// Gives the SDK's game menu (IUISystem::SetGameMenu) this game's rows and where it opens; what they change is written
// into the launcher's options file (options_path) at once. Once, from the app's OnInit.
void Register(rex::ui::IUISystem& ui, const std::filesystem::path& options_path);

// The pause's menu, curtain and helpers hidden (true) or shown again: our ghwor_menu_pause_watch reads
// $ghwor_menu_hide each frame while the pause shows (src/imported_scripts.cpp).
void SetPauseHidden(bool hidden);

// Asks the watcher for an action on the game's thread at its next frame: 1 the highways made again
// (ghwor_menu_remake_highways), 2 the lyrics' size.
void RequestAction(int action);

// Values written into the launcher's options file (each key's line in place, a TOML value as text: "\"on\""), as the
// panel's: Custom Settings' choices in the song list (src/custom_settings.cpp).
void SaveOptions(std::map<std::string, std::string> values);
// A setting (its name without "ghwor.") changed on the phone page: shown at once, as after a change in the menu.
void Apply(std::string_view name);

// The launcher's options file as it is: each key's value as text, without quotes.
std::map<std::string, std::string> ReadOptions();

// For the settings menu (src/settings_menu.cpp). Whether a song's pause shows, on this PC alone.
bool SongPaused();
// Everyone's highway picture and its darkening, the launcher's; empty without pictures. What they change is written by
// Save.
std::vector<rex::ui::GameMenuRow> PictureRows(uint32_t language);
void Save();
// A setting of the highway changed: applied to the paused song's highways, else from the next song on.
enum class Highway { kShape, kLook, kLyrics };
void ApplyHighway(Highway what);

// Once a frame on the game's main thread (GHWoRMainFrameHook): the panel's changes of the highway's shape and look
// made in the script globals, then the highways made again.
void OnMainFrame();

// Whether the panel is open.
bool IsOpen();

}  // namespace ghwor::ingame_menu
