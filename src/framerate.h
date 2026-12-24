// ghwor - frame rates above 60, and the count of a song's frames by the vertical blanks each took (src/framerate.cpp).
#pragma once

#include <rex/frame_parts.h>

namespace ghwor {

// A song's music stopped (src/song_sync.cpp's hooks of SAP_Stop, SAP_Unload and SAP_DeInit): its frames by the blanks
// they took, in the log.
void FrameBlanksSongEnded();

// The main thread's work and its waits for the render thread (src/thread_waits.cpp adds those).
rex::frame_parts::WorkClock& MainThreadClock();

}  // namespace ghwor
