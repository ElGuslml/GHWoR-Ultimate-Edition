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
| HOPO leniency | the rest of the note's window (the game's) | 80 ms | 80 ms | `hopo_leniency_ms` (-1 = the game's) |
| Anti-ghosting | off | off | on | `anti_ghosting` |
| Infinite front-end | off | on | off | `infinite_front_end` |

Casual and Precise are YARG's Casual and Precision. Casual keeps the game's own window instead of YARG's 140 ms, which
is narrower. YARG's window sizes are the whole window: 140 ms is 70 before the note and 70 after.

- **The window.** Hooks at `0x82180CC4` set the four sides for the preset. At `0x82180D94` the frame's reference time
  moves back by what the early side lacks of 116 ms, so the window is [note - early, note + late]. YARG's window comes
  from the mean of the gaps to the notes on either side (`Dark_Yarg_Impl` with Precision's values).
- **Strum leniency.** `strum_before_forming` (cached at `0x828B1FD8`). A strum with no note in the window skips the
  overstrum at `0x82181FF4`. An expired strum gets the game's own overstrum (`sub_821887D0`, `0x82180DA4`).
- **HOPO leniency.** The ignore time at player + `0x180D4`, set at `0x821821B4`.
- **Anti-ghosting.** A wrong hammer candidate above the last note's fret (`0x82181A70`) keeps fret-only hits off that
  note (`0x82181A90`, `0x82181AAC`) until it is hit or missed. The game counted such candidates and never used the
  count (`allowable_hammer_on_fails`).

Guitar and bass only; the drums keep their own window. One preset for every player.

**Checked.** All on a copy of the store, on a hidden desktop:
- The note's close moved, as measured.
- The bot played Expert with no miss in the console's mode, Default and Precise.
- Random fret and strum input: ghosts caught, strums waiting for a note, expired strums made overstrums, no error.

**Off.** `ghwor.hit_preset = "custom"` with `ghwor.hit_window = "console"` and the other Custom values at their
defaults: as on the console.
