// The choice of src/chart_guard.h against the game's ring of notes: total notes written so far, the last `size` kept.
#include "chart_guard.h"

#include <algorithm>
#include <cstdio>

using ghwor::chart_guard::Action;
using ghwor::chart_guard::Decide;

int main() {
  int checks = 0, bad = 0;
  auto check = [&](bool ok, const char* what, int head, int total, int size) {
    ++checks;
    if (!ok && ++bad < 20) std::printf("FAIL %s: head %d total %d size %d\n", what, head, total, size);
  };
  for (int size : {1, 2, 8, 64})
    for (int total = 0; total <= 200; ++total)
      for (int hole : {0, 1})  // 1: the oldest note kept has no data yet
        for (int head = -3; head <= total + 3; ++head) {
          const int oldest = std::max(0, total - size);
          int asked = 0, to = head;
          // sub_821918C0: past the last note its end marker, in the ring the note, before it nothing.
          auto there = [&](int i) { return i >= total || (i >= oldest && i >= 0 && !(hole && i == oldest)); };
          const Action a = Decide(head, [&] { ++asked; return oldest; }, there, to);
          if (there(head)) {
            check(a == Action::kLeave && to == head && asked == 0, "a note that is there is left alone", head, total, size);
          } else if (a == Action::kMove) {
            check(to == oldest && to > head && there(to), "moves forward, to a readable note", head, total, size);
          } else {
            check(a == Action::kSkip && (!there(oldest) || oldest <= head), "waits only with nothing to read", head, total, size);
          }
        }
  std::printf("%d checks, %d failed\n", checks, bad);
  return bad != 0;
}
