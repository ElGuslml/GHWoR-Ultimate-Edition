# The hit window and its presets

**Symptom.** In a fast strummed passage a note could count as missed even when it was played right on time. The game
offered one way to judge notes, with no strum or HOPO leniency to choose and no anti-ghosting.

**Cause.** Each frame the game (`sub_82180BA0`) makes the window of the next note to hit. A strummed note gets 116 ms
before it and 100 ms after it (`check_time_early` / `check_time_late`). Each side shrinks with the gap to the note
before it (x 1.15) and after it (x 0.5). The window then starts 116 ms before the note whatever the sizes, so a
shortened early side only made it close sooner. Notes 60 ms apart closed 17 ms before reaching the strike line. Forced
in a song with the split at 0.1, a 77 ms window closed 39 ms early; the same sizes around the note close 38 ms after it
(`local_docs/154`, phase 0).

**Fix.** `src/hit_engine.cpp`, `hooks/hit_engine.toml`. Launcher: Customize > Hit window. `ghwor.hit_preset`:

| | Default (WoR) | Casual | Precise | Custom |
|---|---|---|---|---|
| Window | WoR's sizes, around the note | WoR's whole window, never shortened | YARG's dynamic, 120 to 40 ms, 50 / 50 | `hit_window` (`wor`, `fixed`, `yarg`), `hit_window_ms`, `hit_window_min_ms` |
| Strum leniency | 34 ms (the game's) | 60 ms | 40 ms | `strum_leniency_ms` |
| A strum with no note in the window | an overstrum at once | waits 30 ms for one | waits 20 ms | waits half the strum leniency |
| A strum that hits nothing | no penalty (the game's) | no penalty | an overstrum | `strum_miss_overstrum` |
| HOPO leniency | the game's only | the game's and YARG's 80 ms | the game's and YARG's 80 ms | the game's and YARG's 80 ms |
| Anti-ghosting | off | off | on | `anti_ghosting` |
| Infinite front-end | off | on | off | `infinite_front_end` |
| HOPO and tap chords | the game's | YARG's rules | YARG's rules | YARG's rules |
| A strum whose frets match a later note | hits it, the notes before it are missed (the game's) | only when nearer to it | only when nearer to it | only when nearer to it |

Casual and Precise are YARG's Casual and Precision. Casual keeps the game's own window instead of YARG's 140 ms, which
is narrower. YARG's window sizes are the whole window: 140 ms is 70 before the note and 70 after. In Custom a fixed window
of 216 ms is the game's whole one, Casual's (116 before, 100 after).

**Fewer settings (2026-12-15).** Custom had eleven, some of them undoing others: three window types ignored the size, the
early share moved the window as the centering switch does. Gone: the console's own window (the fault above), WoR's whole
window as a type of its own (a fixed 216 ms), the early share (always half), the leniency with no note (half the strum's, as
in each of YARG's presets) and the HOPO leniency (80 ms, the same in all of them). An options file with them plays with the
nearest of what is left.

- **The window.** Hooks at `0x82180CC4` set the four sides for the preset. At `0x82180D94` the frame's reference time
  moves back by what the early side lacks of 116 ms, so the window is [note - early, note + late]. YARG's window comes
  from the mean of the gaps to the notes on either side (`Dark_Yarg_Impl` with Precision's values).
- **Strum leniency.** `strum_before_forming` (cached at `0x828B1FD8`). A strum with no note in the window skips the
  overstrum at `0x82181FF4`, and at `0x82181D98`, the game's other way there, for a strum that shares a fret with the last
  HOPO hit (until 2026-12-15 such a strum was an overstrum at once). An expired strum gets the game's own overstrum (`sub_821887D0`, `0x82180DA4`).
- **HOPO leniency.** The game's own is always kept: after a note hit without a strum, until that note leaves the
  window or the next one enters it (player + `0x180D4`), a strum waits for no frets and cannot hit with the HOPO's
  own frets, and with no note in the window a strum of those frets is no overstrum. A preset's time adds YARG's: the
  first strum within it after such a hit is never an overstrum: not when its wait for frets ends, not with no note in
  the window (`0x82181D98`, `0x82181FF4`), not when a note leaves the window while it waits, and a strum inside its
  wait is no double strum (`0x821813B4`). It still waits for frets and can hit the note they form or that enters the
  window (YARG's does not wait; that made the bot miss notes it strummed just before their window opened). It counts
  from the later of the hit and the note's own time, so a HOPO hit early by the infinite front-end keeps all of it. Until 2026-12-14 a preset's time replaced the game's
  without its cap, so a strummed note of the HOPO's own frets right after it could not be hit.
- **Anti-ghosting** (YARG's rule). A fret pressed in a frame that takes the highest fret held above the last frame's,
  while the first note in the window is a HOPO or tap and none of its frets is held (`0x82181A70`), keeps fret-only
  hits off that note (`0x82181A90`, `0x82181AAC`) until it is hit or missed. Letting a fret go is never a ghost, nor
  is a fret pressed with none held (counted as one until 2026-12-14), nor anything on the chart's first note. The game counted wrong candidates and never used the count
  (`allowable_hammer_on_fails`).
- **HOPO and tap chords** (`src/clonehero_notes.cpp`, `0x82181BB4`, `0x821815C8`, `0x8218EFCC`). The game hits a HOPO
  chord by a strum only in the strum's own frame and only with its exact frets. As in YARG, a strum waiting for its frets
  hits one now (a chord completed 6 ms after the strum was missed), and a fret lower than the chord's may stay down, also
  while the chord is held. A chord that is not a HOPO or tap still needs its exact frets.
  A HOPO chord right after a single HOPO, which no preset could hammer, is `docs/technical/clone-hero-notes.md`'s (every preset).
- **A strum that skips notes** (`GHWoRStrumSkipHook`, `0x82181C78`; chords `0x82181AB0`). The game gives a strum to any note in the window its
  frets match and misses the ones before it. With a window as wide as Casual's, notes 100 ms apart are in it together: a
  strum 10 ms before a blue, the last yellow still held, went to the next yellow, 114 ms away, and the blue was missed.
  While the streak is alive a strum now goes to a later note only when it came nearer to it than to the first one; it
  waits for the first one's frets instead. YARG gives it to the first note only.
- **Infinite front-end** (`src/gameplay.cpp`). The game lets a hammer-on or pull-off hit a later note in the window and
  counts the notes before it missed, in the frame the frets change. The front-end makes every frame such a frame, so
  frets put down early for a pull-off took the following HOPO and missed the note being strummed. With the front-end a
  note is hit without a strum only as the first one in the window, as in YARG, unless the streak is broken. A strummed
  hit leaves the front-end armed (YARG's), so frets already moved to the next HOPO still count.

## The window on the highway

`ghwor.hit_window_band` (off; launcher: Customize > Hit window > Show the hit window), as Clone Hero's "Show Hit
Window": a gray band under the notes, from where a note is when its window opens to where it is when it closes. It is the
engine's window of the next note to hit, so YARG's dynamic one shrinks and grows on screen. `src/hit_window_band.cpp`,
hook `0x8219F2E0`.

- It is 24 flat white sprites made by our script `ghwor_hit_window_make` from the game's `setup_highway`, placed in each
  frame from the same position tables as the notes: the highway's scale, width, length, perspective and Hyperspeed are
  followed.
- **It sits lower than Clone Hero's.** The game judges a note 16 ms after it crosses the buttons (its own constants: -45 ms
  for the notes, -61 for the input), so more of the window is past them.
- **`ghwor.hit_window_centered`** (off; "Center the window on the buttons") judges every note those 16 ms earlier, with any
  preset: the window's center is where a note crosses the buttons, as in Clone Hero and YARG. A player used to the game's
  own timing plays late for it: two recorded tries that hit the first solo of "Sudden Death" whole lost the streak in its
  first notes with it on, the first time by one fret about 5 ms late.

## Notes

Guitar and bass only; the drums keep their own window. One preset for every player.

**Corrected 2026-12-14** (`local_docs/157`): the anti-ghosting, the infinite front-end's first note and the HOPO
leniency above. Before, the ghost was judged in every frame against the last note hit, so a wrong fret pressed before
the note's window, or any fret let go after a miss, made the note need a strum.

**Checked against YARG (2026-12-14/15).** A player's frets and strums recorded in Megadeth's "Sudden Death" on Expert and
played again by YARG's rules: Precise hit 171 / 231 / 132 notes, YARG's Precision 170 / 231 / 137. Replayed in the game
with the rules above and the infinite front-end on, every HOPO chord YARG's rules hit is hit.

**Checked.** All on a copy of the store, on a hidden desktop:
- The note's close moved, as measured.
- The bot played Expert with no miss in Default, Casual and Precise.
- Random fret and strum input: ghosts caught, strums waiting for a note, expired strums made overstrums, no error.

**Off.** `ghwor.hit_preset = "wor"`, the default: as on the console but for the fault above, which has no switch.
