// own_menus' texts: nothing here knows the game, so they run on a Mac for tests.
#include "own_menus.h"

#include <algorithm>
#include <cctype>

namespace ghwor::own_menus {

std::string Plain(std::string text, size_t most) {
  std::erase(text, '\\');
  if (text.size() <= most) return text;
  size_t end = most;
  while (end && (uint8_t(text[end]) & 0xC0) == 0x80) --end;  // not in the middle of a character
  return text.substr(0, end) + "...";
}

std::string When(const std::string& backup) {
  static constexpr const char* kMonths[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                            "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  constexpr std::string_view kShape = "dddd-dd-dd_dddddd";
  if (backup.size() < kShape.size()) return backup;
  for (size_t i = 0; i < kShape.size(); ++i) {
    if (kShape[i] == 'd' ? !std::isdigit(uint8_t(backup[i])) : backup[i] != kShape[i]) return backup;
  }
  const int month = std::stoi(backup.substr(5, 2));
  if (month < 1 || month > 12) return backup;
  return std::to_string(std::stoi(backup.substr(8, 2))) + " " + kMonths[month - 1] + " " + backup.substr(0, 4) + ", " +
         backup.substr(11, 2) + ":" + backup.substr(13, 2);
}

std::string StatisticsText(const Played& p, int hit, int missed, int note_songs) {
  if (p.songs <= 0 && note_songs <= 0) return "Finish a song in Quickplay+ to start your statistics.";
  // At most five lines: the dialog has its button on the sixth.
  std::string s = "Songs finished: " + std::to_string(p.songs) + " (" + std::to_string(p.times) + " times)" +
                  "\\nStars: " + std::to_string(p.stars) + "\\nSongs with six stars: " + std::to_string(p.full);
  if (!p.most.empty()) s += "\\nPlayed most: " + Plain(p.most, 40) + " (" + std::to_string(p.most_times) + ")";
  if (note_songs > 0 && hit + missed > 0) {
    s += "\\nNotes hit in the last " + std::to_string(note_songs) + " results: " +
         std::to_string(int(100.0 * hit / (hit + missed))) + " percent";
  }
  return s;
}

std::string SongsText(const std::string& address) {
  if (address.empty()) return "The phone page is off, so songs cannot be added from here.";
  return "On a phone or a computer in your home, open\\nhttp://" + address +
         "\\nThen choose Songs. The song list on this TV shows the PIN.";
}

}  // namespace ghwor::own_menus
