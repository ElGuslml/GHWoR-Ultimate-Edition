// ghwor - the keyboard's strum on each fret, only in a song (src/keyboard.cpp).

#pragma once

#include <rex/hid/input_system.h>

namespace ghwor {

// Before the guest starts: the SDK's keyboard strums (hid.mnk_tap_target) only while a song runs
// (IInputSystem::SetTapGate).
void InitializeKeyboard(rex::hid::IInputSystem& input);
// The input system InitializeKeyboard was given, null before it: for the hooks that ask it (src/controller_layout.cpp,
// src/players.cpp).
rex::hid::IInputSystem* InputSystem();
// Whether a song is playing now, its pause left out: a player's update ran within the last quarter of a second (the gate
// above; a singer has none), or the scripts say so (SongRuns, src/widescreen.h). For NativeXRenderer's summary of the
// song's frames (native_x_renderer::SetMainActivity, src/framerate.cpp).
bool PlayingSong();

}  // namespace ghwor
