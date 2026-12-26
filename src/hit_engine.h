// ghwor - the hit engine's presets (src/hit_engine.cpp): what src/gameplay.cpp's hooks share with it.
#pragma once

#include <cstdint>

namespace ghwor::hit_engine {

// The infinite front-end of the preset chosen (Custom: ghwor.infinite_front_end).
bool InfiniteFrontEnd();
// How long after a fret change the front-end lasts, real ms (Precise's: a third of the window); 0 =
// for ever.
double FrontEndLimitMs();
// Casual, Precise or Custom (src/gameplay.cpp: their 5 ms sustain drop leniency when the setting is 0).
bool StrictRules();
// Each sustain frame (src/gameplay.cpp, 0x8218EFC8): the frets the player sustains, for the bot (it holds
// them under the next note).
void OnSustainFrame(uint32_t held, uint32_t player);
// Each frame before the hammer candidate is made (0x821814E4): the frets held now and in the last frame (player +
// 0x180D8, before the front-end changes it), and whether the player strummed (anti-ghosting, HOPO leniency).
void OnInputFrame(uint32_t player, uint32_t held, uint32_t last, bool strum);
// A player's note hit: without a strum (a hammer-on, pull-off or tap: fretted) or by a strum; note_ms its time and
// reference_ms the frame's reference time (f30 and f29 at 0x82181AB8). The ghosting ends; a fretted hit starts the
// preset's HOPO leniency.
void OnHit(uint32_t player, bool fretted, double note_ms, double reference_ms);
// Whether YARG's rules stand in for the console's on HOPO and tap chords and on a strum that skips notes (every preset
// but Default).
bool YargRules();
// The frets held for a HOPO or tap chord (the game's patterns): the chord's own when the rest are lower than its lowest
// one (YARG lets them stay down), else what is held.
uint32_t ChordHeld(uint32_t held, uint32_t chord);
// The hit window of the next note to hit, for src/hit_window_band.cpp: how long before and after the note it can be hit
// (ms), and the input's offset: the notes are judged at the song's clock plus it.
struct ShownWindow {
  double early = 0, late = 0;
  double input_offset = 0;
};
// A player's (1-8), null before its first frame with notes.
const ShownWindow* WindowOf(uint32_t player);
// A note missed, or a strum with nothing to hit (an overstrum): the ghosting and the strum state end.
void OnMiss(uint32_t player);
// A note that left the window without a hit, for the phone page's Timing page (src/timing_report.h).
void OnNoteMissed(uint32_t player);

}  // namespace ghwor::hit_engine
