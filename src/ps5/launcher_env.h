// The one Windows function of the launcher's gxnova_mode.h, for the files that read the launcher's tables
// (src/settings_menu.cpp, launcher/game.cpp): no launcher starts the game here, so no variable is set.
#pragma once

#include <cstddef>

inline int _wdupenv_s(wchar_t** value, std::size_t* length, const wchar_t*) {
  *value = nullptr;
  *length = 0;
  return 0;
}
