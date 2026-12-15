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
| Window | WoR's sizes, around the note | WoR's whole window, never shortened | YARG's dynamic, 120 to 40 ms, 50 / 50 | `hit_window`, `hit_window_ms`, `hit_window_min_ms`, `hit_window_early_pct` |
| Strum leniency | 34 ms (the game's) | 60 ms | 40 ms | `strum_leniency_ms` |
| A strum with no note in the window | an overstrum at once | waits 30 ms for one | waits 20 ms | `strum_leniency_no_note_ms` |
| A strum that hits nothing | no penalty (the game's) | no penalty | an overstrum | `strum_miss_overstrum` |
| HOPO leniency | the game's only | the game's and YARG's 80 ms | the game's and YARG's 80 ms | `hopo_leniency_ms` (-1 = the game's only) |
| Anti-ghosting | off | off | on | `anti_ghosting` |
| Infinite front-end | off | on | off | `infinite_front_end` |

Casual and Precise are YARG's Casual and Precision. Casual keeps the game's own window instead of YARG's 140 ms, which
is narrower. YARG's window sizes are the whole window: 140 ms is 70 before the note and 70 after.

- **The window.** Hooks at `0x82180CC4` set the four sides for the preset. At `0x82180D94` the frame's reference time
  moves back by what the early side lacks of 116 ms, so the window is [note - early, note + late]. YARG's window comes
  from the mean of the gaps to the notes on either side (`Dark_Yarg_Impl` with Precision's values).
- **Strum leniency.** `strum_before_forming` (cached at `0x828B1FD8`). A strum with no note in the window skips the
  overstrum at `0x82181FF4`. An expired strum gets the game's own overstrum (`sub_821887D0`, `0x82180DA4`).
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
  is anything on the chart's first note. The game counted wrong candidates and never used the count
  (`allowable_hammer_on_fails`).
- **Infinite front-end** (`src/gameplay.cpp`). The game lets a hammer-on or pull-off hit a later note in the window and
  counts the notes before it missed, in the frame the frets change. The front-end makes every frame such a frame, so
  frets put down early for a pull-off took the following HOPO and missed the note being strummed. With the front-end a
  note is hit without a strum only as the first one in the window, as in YARG, unless the streak is broken. A strummed
  hit leaves the front-end armed (YARG's), so frets already moved to the next HOPO still count.

Guitar and bass only; the drums keep their own window. One preset for every player.

**Corrected 2026-12-14** (`local_docs/157`): the anti-ghosting, the infinite front-end's first note and the HOPO
leniency above. Before, the ghost was judged in every frame against the last note hit, so a wrong fret pressed before
the note's window, or any fret let go after a miss, made the note need a strum.

**Checked.** All on a copy of the store, on a hidden desktop:
- The note's close moved, as measured.
- The bot played Expert with no miss in the console's mode, Default and Precise.
- Random fret and strum input: ghosts caught, strums waiting for a note, expired strums made overstrums, no error.

**Off.** `ghwor.hit_preset = "custom"` with `ghwor.hit_window = "console"` and the other Custom values at their
defaults: as on the console.
