// ghwor - what becomes of a song as it starts, in the log (song_start_trace.cpp).

#pragma once

namespace ghwor::song_start_trace {

// Step `step` of a song's start is reached ($ghwor_start_1..6, src/imported_scripts.cpp). Step 5 begins a start and
// step 6 ends it: one that has not ended 10 seconds later has its running scripts written to the log, two times.
void OnStep(int step);

}  // namespace ghwor::song_start_trace
