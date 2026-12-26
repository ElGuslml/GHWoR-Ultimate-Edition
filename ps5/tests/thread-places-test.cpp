// src/thread_places.h on a stack made here. Run: ps5/tests/thread-places-test.sh
#include "../../src/thread_places.h"

using namespace ghwor::thread_places;

static int g_bad = 0;
static void Check(const char* what, bool good) {
  std::printf("%s %s\n", good ? "ok " : "BAD", what);
  g_bad += good ? 0 : 1;
}

int main() {
  // Three frames: 0x1000 (the innermost) -> 0x1080 -> 0x1100, the root, whose back chain is 0.
  constexpr uint32_t kBottom = 0x1000, kTop = 0x1100;
  std::map<uint32_t, uint32_t> memory{{0x1000, 0x1080}, {0x1078, 0x82000200}, {0x1080, 0x1100}, {0x10F8, 0x82000100}, {0x1100, 0}};
  bool outside = false;
  const auto load = [&](uint32_t address) {
    outside |= address < kBottom || address > kTop;
    const auto found = memory.find(address);
    return found == memory.end() ? 0 : found->second;
  };
  Check("the top of the stack", Top(0x1000, load) == kTop);
  Check("the calls, the innermost first", Walk(0x82000300, 0x1000, kTop, load) == Chain{0x82000300, 0x82000200, 0x82000100});
  Check("the same call twice is one", Walk(0x82000200, 0x1000, kTop, load) == Chain{0x82000200, 0x82000100});
  Check("nothing above the top is read", Walk(1, kTop, kTop, load) == Chain{1} && Walk(1, 0x9000, kTop, load) == Chain{1} && !outside);
  Check("a stack pointer of 0 or not a word's", Walk(1, 0, kTop, load) == Chain{1} && Walk(1, 0x1002, kTop, load) == Chain{1});
  Check("one far below the top", Walk(1, 0x1000, 0x1000 + kStackMost + 4, load) == Chain{1});
  for (const uint32_t bad : {0x0F00u, 0x1000u, 0x1008u, 0x1081u, 0x2000u, 0xFFFFFFF0u}) {
    memory[0x1000] = bad;  // a word read while the thread changes it
    Walk(1, 0x1000, kTop, load);
  }
  Check("a wrong back chain ends the walk inside the stack", !outside);
  std::map<uint32_t, uint32_t> deep;
  for (uint32_t frame = 0; frame < 100; ++frame) {
    deep[0x1000 + frame * 32] = 0x1000 + (frame + 1) * 32;
    deep[0x1000 + (frame + 1) * 32 - 8] = 0x82000000 + frame * 4;
  }
  const auto load_deep = [&](uint32_t address) { return deep.contains(address) ? deep[address] : 0; };
  Check("a deep stack: the innermost six", Walk(7, 0x1000, 0x1000 + 3200, load_deep)[5] == 0x82000010);

  Places places;
  Check("no lines without a sample", places.Lines("main", 5).empty());
  for (int i = 0; i < 70; ++i) places.Add({0xA, 0xB});
  for (int i = 0; i < 20; ++i) places.Add({0xA, 0xC});
  for (int i = 0; i < 10; ++i) places.Add({0xD});
  const auto lines = places.Lines("main", 2);
  for (const auto& line : lines) std::printf("    %s\n", line.c_str());
  Check("the shares", lines.size() == 3 && lines[0] == "main: 100 samples, 0 in no list. By the last call: 0000000A 90.0 % 0000000D 10.0 %" &&
                          lines[1] == "main, 70.0 %: 0000000A 0000000B" && lines[2] == "main, 20.0 %: 0000000A 0000000C");
  Places many;
  for (uint32_t i = 0; i < Places::kMostChains + 5; ++i) many.Add({1, i + 1});
  Check("the list has an end, and says so", many.Lines("x", 1)[0].find(" 5 in no list") != std::string::npos);
  std::printf("%s\n", g_bad ? "FAILED" : "all checks passed");
  return g_bad ? 1 : 0;
}
