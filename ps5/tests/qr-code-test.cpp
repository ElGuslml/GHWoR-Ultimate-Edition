// The codes of src/qr_code.cpp. Run: ps5/tests/qr-code-test.sh (on a Mac it also reads them back with the system's reader)
#include <cassert>
#include <fstream>
#include <iostream>

#include "qr_code.h"

int main(int argc, char** argv) {
  using ghwor::qr_code::Make;
  assert(argc == 2);
  assert(Make(std::string(43, 'x')).size == 0);
  const std::string texts[] = {"http://10.0.0.7", "http://192.168.1.50:8085", "http://192.168.100.100:65535", std::string(42, 'z'), "a"};
  int i = 0;
  std::ofstream list(std::string(argv[1]) + "/texts");
  for (const std::string& text : texts) {
    const auto code = Make(text);
    assert(code.size >= 21 && code.size <= 29);
    std::vector<std::vector<bool>> drawn(code.size, std::vector<bool>(code.size));
    for (const auto& [x, y, w, h] : code.rectangles)
      for (int b = y; b < y + h; ++b)
        for (int a = x; a < x + w; ++a) drawn[b][a] = true;
    assert(drawn == code.dark);
    std::cout << text.size() << " bytes: " << code.size << " squares, " << code.rectangles.size() << " rectangles\n";
    assert(code.rectangles.size() <= 200);  // the room in src/imported_characters.cpp
    const int m = 8, side = (code.size + 8) * m;
    std::ofstream out(std::string(argv[1]) + "/" + std::to_string(i++) + ".pgm", std::ios::binary);
    out << "P5\n" << side << " " << side << "\n255\n";
    for (int y = 0; y < side; ++y)
      for (int x = 0; x < side; ++x) {
        const int a = x / m - 4, b = y / m - 4;
        out.put(a >= 0 && b >= 0 && a < code.size && b < code.size && drawn[b][a] ? '\0' : '\xff');
      }
    list << text << "\n";
  }
  std::cout << "qr code: every check passed\n";
}
