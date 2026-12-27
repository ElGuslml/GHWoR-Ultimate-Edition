// The texts of src/own_menus_texts.cpp. Run: ps5/tests/own-menus-test.sh
#include <cassert>
#include <iostream>

#include "own_menus.h"

using namespace ghwor::own_menus;

int main() {
  assert(When("2026-12-27_104656") == "27 Dec 2026, 10:46");
  assert(When("2026-01-05_000159") == "5 Jan 2026, 00:01");
  assert(When("2026-13-05_000159") == "2026-13-05_000159");
  assert(When("") == "" && When("notes") == "notes");
  assert(Plain("AC\\nDC", 40) == "ACnDC");
  assert(Plain("Bj\xC3\xB6rk", 3) == "Bj...");  // the o is two bytes: not cut in half
  assert(StatisticsText({}, 0, 0, 0).find("Finish a song") == 0);
  const std::string s = StatisticsText({57, 143, 212, 3, "2nd Sucks", 12}, 900, 100, 40);
  assert(s.find("Songs finished: 57 (143 times)\\nStars: 212") == 0);
  assert(s.find("Played most: 2nd Sucks (12)") != std::string::npos);
  assert(s.find("last 40 results: 90 percent") != std::string::npos);
  assert(StatisticsText({1, 1, 1, 0, "", 0}, 0, 0, 0).find("percent") == std::string::npos);
  assert(StatisticsText({925, 99999, 5550, 925, std::string(80, 'W'), 9999}, 1, 1, 200).size() <= 400);
  assert(SongsText("192.168.1.50:8085").find("http://192.168.1.50:8085") != std::string::npos);
  assert(SongsText("192.168.1.50:8085").size() <= 300);
  assert(SongsText("").find("off") != std::string::npos);
  std::cout << "own menus: every check passed\n" << s << "\n" << SongsText("192.168.1.50:8085") << "\n";
}
