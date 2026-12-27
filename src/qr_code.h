// qr_code - a short text as a QR code, for the phone page's address on the TV (docs/PS5.md): the dark squares as a few
// rectangles, which the song list's script draws as white-texture sprites (ghwor_phone_panel in src/imported_scripts.cpp).
#pragma once

#include <array>
#include <string_view>
#include <vector>

namespace ghwor::qr_code {

struct Code {
  int size = 0;                              // squares on a side (21, 25 or 29); 0: the text is too long
  std::vector<std::vector<bool>> dark;       // [y][x]
  std::vector<std::array<int, 4>> rectangles;  // x, y, width, height: together exactly the dark squares, some covered twice
};
/** Versions 1 to 3, error correction M, bytes: at most 42 of them. */
Code Make(std::string_view text);

}  // namespace ghwor::qr_code
