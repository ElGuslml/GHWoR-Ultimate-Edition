// ghwor - which note a player's update may start from (src/chart_guard.cpp), without the game: ps5/tests tests it.

#pragma once

#include <cstdint>

namespace ghwor::chart_guard {

enum class Action {
  kLeave,  // the note is there: the game's update runs as it is
  kMove,   // the note is gone and the chart's first one kept is there: the player goes on from that one
  kSkip,   // neither can be read: this player's update waits for the next frame
};

// head: the player's first note still in the window. first(): the oldest note the chart still keeps. readable(index):
// the game's lookup finds a note whose time can be read. first() is asked only when head cannot be read.
template <typename First, typename Readable>
Action Decide(int32_t head, First&& first, Readable&& readable, int32_t& to) {
  if (readable(head)) return Action::kLeave;
  to = first();
  return to > head && readable(to) ? Action::kMove : Action::kSkip;
}

}  // namespace ghwor::chart_guard
