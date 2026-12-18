// ghwor - notes the game's own charts hardly use, hit as Clone Hero hits them (ghwor_clonehero_notes, on;
// docs/technical/clone-hero-notes.md, local_docs/132 section 19). sub_82180BA0 is a player's input in each frame.
//
// - Chords in a tap phrase. A phrase takes the frets held as their highest one (sub_821802E0, 0x82181520: a tap is hit
//   with lower frets still held), which no chord ever is, and in a phrase a chord reads nothing else, not even a strum
//   (0x82181BA8): it could not be hit at all. While the next note is a chord the frets are now taken as they are, and a
//   strum counts too, as it does on a single tap.
// - A note under a held one: a sustain held (yellow) while a note on a lower fret (red) comes. A single note is hit by
//   the highest fret held, the sustain's. A chord already leaves the sustain's frets out through the note's mask (the
//   chart's accent byte, sub_821857B8: the frets of the other notes of an extended sustain are not in it); now a single
//   note and a HOPO do too. A note higher than the sustain, all the disc's songs have, reads the same either way. The
//   mask is that of the note to be hit next: see LastHit below.
// - A HOPO chord right after a HOPO, and the reverse. The note hit last is the one the game looks at first until it
//   leaves the window (see LastHit), and its kind decides how the frets held are read for the next one: after a single
//   note only their highest one, which no chord is, so the chord could not be hammered until then (with a strum, or
//   late, it was hit); after a chord exactly as they are, so a lower fret still held spoiled a single note. The next
//   note's kind decides now.
// - Frets played over a held open note (an open sustain with a chord inside it). The game runs one sustain at a time; a
//   note hit during it joins it only when its own mask leaves a fret out (0x82190C98), and a mask has no bit for the
//   open note: the chord's sustain waited in the queue until the open one ended, nothing held, no points. The chord now
//   joins it, and the open note goes on under it: "open" is no fret held for the game (sub_82188020), so its lane would
//   end at the first one, and its flag (+0x18139, set by a sustain begun with an open note: with none of the note's
//   frets held everything goes on) would keep the chord's frets held after they are let go.

#include "hit_engine.h"
#include "settings.h"

#include <rex/kernel/title_runtime.h>
#include <rex/ppc/context.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>

namespace {

// The game's patterns: green 0x10000, red 0x1000, yellow 0x100, blue 0x10, orange 0x1; no fret held reads as the open
// note's.
constexpr uint32_t kAllFrets = 0x11111;
constexpr uint32_t kOpen = 0x100000;

bool On() {
  static const bool on = ghwor::GetSettings().clonehero_notes.Get();
  return on;
}

const uint8_t* Base() {
  rex::kernel::TitleRuntime* runtime = REX_RUNTIME();
  return runtime ? runtime->GetMembase().GetBase() : nullptr;
}

uint32_t Load32(const uint8_t* base, uint32_t address) {
  uint32_t v;
  std::memcpy(&v, base + address, 4);
  return __builtin_bswap32(v);
}

struct Note {
  uint32_t frets = 0;         // sub_821856B8's: the note's own
  uint32_t mask = kAllFrets;  // sub_821857B8's: the frets that count while it is hit
  bool masked() const { return mask != kAllFrets; }
  bool chord() const { return (frets & (frets - 1)) != 0; }
};

// A note of the chart (an array of the engine's: the count at +4, the elements at +8): element 1-5 its frets' lengths,
// green to orange, 6 the open note's, 9-13 the accent byte's bits.
Note ReadNote(const uint8_t* base, uint32_t address) {
  Note note;
  if (!address || Load32(base, address + 4) < 14) return note;
  const uint32_t data = Load32(base, address + 8);
  if (!data) return note;
  uint32_t mask = 0;
  for (uint32_t i = 0; i < 5; ++i) {
    const uint32_t fret = 0x10000u >> (4 * i);
    if (int32_t(Load32(base, data + 4 + 4 * i)) > 0) note.frets |= fret;
    if (int32_t(Load32(base, data + 36 + 4 * i)) > 0) mask |= fret;
  }
  if (int32_t(Load32(base, data + 24)) > 0) note.frets |= kOpen;
  // A guitar's note always has its own frets in its mask; anything else is no mask of this kind.
  if ((note.frets & kAllFrets & ~mask) == 0) note.mask = mask;
  return note;
}

// The frets held, those of the note's extended sustain left out.
uint32_t Held(uint32_t held, const Note& note) {
  if (!note.masked()) return held;
  const uint32_t own = held & (note.mask | kOpen);
  return own == 0 && held != 0 && note.frets == kOpen ? kOpen : own;
}

// The note sub_82180BA0 is testing (0x8218191C); the game's input runs on one thread.
uint32_t g_tested = 0;
// The HOPO or tap chord being tested, its frets; 0 for any other note.
uint32_t g_tested_chord = 0;

// Each player's last note hit and the chart's next one. The note the game looks at before testing any (r22) is the
// oldest one still in the hit window, so one already hit until the window leaves it: its mask drops the frets of the
// notes of its passage that come after it, and a third note rolled onto two held ones waited for the window to pass.
struct LastHit {
  uint32_t player = 0;
  uint32_t note = 0;
  uint32_t next = 0;
  uint32_t chord = 0;  // the frets of a HOPO or tap chord hit last
};
std::array<LastHit, 8> g_hits;
size_t g_oldest = 0;

LastHit& HitFor(uint32_t player) {
  for (LastHit& hit : g_hits) {
    if (hit.player == player || !hit.player) {
      hit.player = player;
      return hit;
    }
  }
  LastHit& hit = g_hits[g_oldest++ % g_hits.size()];
  hit = LastHit{player};
  return hit;
}

// The note to be hit next: the game's r22, or the one after it when that one is hit.
Note NextNote(const uint8_t* base, uint32_t player, uint32_t head) {
  const LastHit& hit = HitFor(player);
  return ReadNote(base, head == hit.note && hit.next ? hit.next : head);
}

}  // namespace

// [[midasm_hook]] 0x82181520 (a tap phrase: r3 = the frets held, r22 = the oldest note in the window, r27 = the player,
// then `bl sub_821802E0`, the highest fret): true = past the call.
bool GHWoRTapHeldHook(PPCRegister& r3, PPCRegister& r22, PPCRegister& r27) {
  const uint8_t* base = On() ? Base() : nullptr;
  if (!base) return false;
  const Note note = NextNote(base, r27.u32, r22.u32);
  r3.u64 = Held(r3.u32, note);
  if (note.chord()) r3.u64 = ghwor::hit_engine::ChordHeld(r3.u32, note.frets);
  return note.chord();
}

// [[midasm_hook]] 0x821815C0 (a HOPO, that note a single one: r3 = r30 = the frets held, r22 = the note, r27 = the
// player, then `bl sub_821802E0`, the highest fret, into r30): true = past the call, a chord comes next.
bool GHWoRHopoHeldHook(PPCRegister& r3, PPCRegister& r22, PPCRegister& r27) {
  const uint8_t* base = On() ? Base() : nullptr;
  if (!base) return false;
  const Note note = NextNote(base, r27.u32, r22.u32);
  if (note.chord()) return true;
  r3.u64 = Held(r3.u32, note);
  return false;
}

// [[midasm_hook]] 0x821815C8 (a HOPO, any: r30 = the frets held or the highest one).
void GHWoRHopoChordHeldHook(PPCRegister& r30, PPCRegister& r22, PPCRegister& r27) {
  const uint8_t* base = On() ? Base() : nullptr;
  if (!base) return;
  const Note note = NextNote(base, r27.u32, r22.u32);
  const uint32_t held = r30.u32;
  r30.u64 = Held(held, note);
  if (note.chord()) {
    r30.u64 = ghwor::hit_engine::ChordHeld(r30.u32, note.frets);
    return;
  }
  // A single note after a chord already hit: its highest fret, as after a single one. The chord's own frets, not moved
  // yet, stay the chord's: the game drops them as the last note's (0x821815D4).
  const Note head = ReadNote(base, r22.u32);
  if (head.chord() && held != head.frets) r30.u64 = r30.u32 & (0u - r30.u32);
}

// [[midasm_hook]] 0x82181AD0 (a note hit, the game has just read the chart's next one: r3 = it, r27 = the player).
void GHWoRNoteHitHook(PPCRegister& r3, PPCRegister& r27) {
  if (!On()) return;
  LastHit& hit = HitFor(r27.u32);
  hit.note = g_tested;
  hit.next = r3.u32;
  hit.chord = g_tested_chord;
}

// [[midasm_hook]] 0x8218191C (a note of the window about to be tested: r29 = the note).
void GHWoRNoteTestedHook(PPCRegister& r29) {
  g_tested = r29.u32;
  g_tested_chord = 0;
}

// [[midasm_hook]] 0x82181974 (a strum on a single note: r3 = the frets strummed, then `bl sub_821802E0`).
void GHWoRStrumHeldHook(PPCRegister& r3) {
  if (const uint8_t* base = On() ? Base() : nullptr) r3.u64 = Held(r3.u32, ReadNote(base, g_tested));
}

// Whether one of the patterns strummed (at [r1 + 288], [r1 + 112] of them: those of this frame's strum, or of one still
// waiting for its frets) hits the HOPO or tap chord tested, its frets in chord.
bool StrumHits(const uint8_t* base, uint32_t r1, uint32_t address, uint32_t chord) {
  const Note note = ReadNote(base, address);
  const int32_t count = std::min<int32_t>(int32_t(Load32(base, r1 + 112)), 32);
  for (int32_t i = 0; i < count; ++i) {
    const uint32_t strummed = Held(Load32(base, r1 + 288 + 4 * uint32_t(i)), note);
    if (ghwor::hit_engine::ChordHeld(strummed, chord) == chord) return true;
  }
  return false;
}

// [[midasm_hook]] 0x82181BA8 (a chord tested: r18 = in a tap phrase, r26 = its frets, r29 = the note): true = hit by a
// strum.
bool GHWoRTapChordStrumHook(PPCRegister& r1, PPCRegister& r18, PPCRegister& r26, PPCRegister& r29) {
  if ((r18.u32 & 0xFF) == 0) return false;
  g_tested_chord = r26.u32;
  const uint8_t* base = On() ? Base() : nullptr;
  return base && StrumHits(base, r1.u32, r29.u32, r26.u32);
}

// [[midasm_hook]] 0x82181BB4 (a chord outside a tap phrase: r31 = 1 for a HOPO, r26 = its frets, r29 = the note): true =
// hit by a strum. The game reads a HOPO chord's strum only in the strum's own frame and with its exact frets.
bool GHWoRHopoChordStrumHook(PPCRegister& r1, PPCRegister& r26, PPCRegister& r29, PPCRegister& r31) {
  if (r31.u32 != 1) return false;
  g_tested_chord = r26.u32;
  const uint8_t* base = On() ? Base() : nullptr;
  return base && ghwor::hit_engine::YargRules() && StrumHits(base, r1.u32, r29.u32, r26.u32);
}

// A player's frets sustaining, one that ended taken out; and the flag of a sustain begun with an open note.
constexpr uint32_t kSustaining = 0x181E0;
constexpr uint32_t kOpenFlag = 0x18139;

// [[midasm_hook]] 0x8218EFCC (sub_8218ED00, a player's sustain in a frame: r29 = the frets held, r22 = them for each
// fret's own end, r26 = the sustain's last note's, r21 = that note's mask, r31 = the player): a HOPO or tap chord hit
// with a lower fret down goes on while that fret stays down, and an open note goes on under the frets of a later note.
void GHWoRSustainChordHook(PPCRegister& r21, PPCRegister& r22, PPCRegister& r26, PPCRegister& r29, PPCRegister& r31) {
  if (!On() || !r26.u32 || !r31.u32) return;
  if (uint8_t* base = const_cast<uint8_t*>(Base())) {
    if (r26.u32 != kOpen) base[r31.u32 + kOpenFlag] = 0;
    if (Load32(base, r31.u32 + kSustaining) & kOpen) {
      // The frets that end it: the open note's own mask's, or any outside the note played over it.
      const uint32_t ending = r26.u32 == kOpen ? r21.u32 : ~r26.u32;
      if ((r22.u32 & kAllFrets & ending) == 0) r22.u64 = r22.u32 | kOpen;
    }
  }
  if (HitFor(r31.u32).chord == r26.u32) r29.u64 = ghwor::hit_engine::ChordHeld(r29.u32, r26.u32);
}

// [[midasm_hook]] 0x8218F1E8 (sub_8218ED00, each fret let go has ended: r25 = the frets held among the note's, r26 = the
// note's, r31 = the player; next the whole sustain ends unless they are the same): with an open note still sustaining
// under the note, letting go some or all of the note's frets ends those alone.
void GHWoRSustainOverOpenHook(PPCRegister& r25, PPCRegister& r26, PPCRegister& r31) {
  const uint8_t* base = On() ? Base() : nullptr;
  if (!base || !r31.u32 || r26.u32 == kOpen || (r25.u32 & ~r26.u32) != 0) return;
  if (Load32(base, r31.u32 + kSustaining) & kOpen) r25.u64 = r26.u32;
}

// [[midasm_hook]] 0x82190CB8 (sub_82190078, a sustained note hit while a sustain runs: r11 = whether its mask leaves a
// fret out, so that it joins that sustain if it starts before its end; [r1 + 500] = its frets, r31 = the player): one
// hit over an open note joins it too.
void GHWoRSustainJoinsOpenHook(PPCRegister& r1, PPCRegister& r11, PPCRegister& r31) {
  const uint8_t* base = On() ? Base() : nullptr;
  if (!base || !r31.u32 || (Load32(base, r1.u32 + 500) & kOpen)) return;
  if (Load32(base, r31.u32 + kSustaining) & kOpen) r11.u64 = 1;
}
