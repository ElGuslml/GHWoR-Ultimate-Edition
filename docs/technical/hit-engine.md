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
| Window | WoR's sizes, around the note | 140 ms, 70 / 70 | dynamic, 42 to 100 ms by the gaps to the notes on either side, 50 / 50 | `hit_window` (`wor`, `fixed`, `yarg`, `dynamic`), `hit_window_ms`, `hit_window_min_ms` |
| Centered on the buttons | only with `hit_window_centered` | always | always | always |
| A strum's frets | its frame's and those of the 25 ms before it (`form_before_strumming`) | its frame's only | its frame's only | its frame's only |
| Strum leniency | 34 ms (the game's) | 84 ms | 66 ms | `strum_leniency_ms` |
| A strum with no note in the window | an overstrum at once | waits for a note opening within 48 ms | waits a third of the window | as Casual |
| A strum that hits nothing | no penalty (the game's) | an overstrum; none before the first note, after the last, or while the first note in the window is a HOPO or tap and the streak lives | as Casual | `strum_miss_overstrum` (on: as Casual) |
| A second strum while the first waits for its frets | the first note in the window is missed (the game's) | the first strum is an overstrum (forgiven as above), the note can still be hit | as Casual | as Casual |
| A hit ends the strum's wait | the game's | always | always | always |
| Sustain drop leniency when its setting is 0 | none | 5 ms | 5 ms | 5 ms |
| HOPO leniency | the game's only | the game's, and every strum within 96 ms (48 if a strum was waiting) while no note is in the window | the game's and the first strum until the note's window closes | as Casual |
| Anti-ghosting | off | off | on, more than 4 ghosts | `anti_ghosting` (on: as Precise) |
| Infinite front-end | off | on | a third of the window after a fret change | `infinite_front_end` (off: as Precise) |
| HOPO and tap chords | the game's | YARG's rules | YARG's rules | YARG's rules |
| A strum whose frets match a later note | hits it, the notes before it are missed (the game's) | never while the streak lives | never while the streak lives | never while the streak lives |
| The debug menu's bot | the game's | plays each note as it enters its window | as Casual | as Casual |

Custom is Casual with its rows' values. In 2.0.0 Casual and Precise were YARG's Casual and Precision; those are kept in
the game as `yarg_casual` and `yarg_precise` (not offered by the launcher). The leniencies count in real time. A HOPO
is told by the note's own flag, a tap by the player's tap phrase (player + `0x18270`, stored by the game each frame).
There is no double strum prevention of its own: the game reads the controller once a frame, and the SDK's debounce
(`hid.sdl.debounce_ms`) keeps a switch's bounce from it. The window sizes are the whole window: 140 ms is 70 before the
note and 70 after. In Custom a fixed window of 216 ms is the game's whole one (116 before, 100 after).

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

## At another song speed

Custom Settings' song speed and practice's run the song's clock faster or slower. The game multiplies its window by the
speed, so the window keeps its length in real time; at 300-500 % it then held several notes at once and the presets'
rules met them together (the bot missed notes). Every preset but Default now has the window in
the song's time (the same notes in it at any speed, so narrower in real time when faster), and the strum,
"no note" and HOPO leniencies in real time (the game counts them down by `current_deltatime`, which the speed scales, so
they are stored x the speed). Default keeps the console's. With Casual, Precise and Custom the debug menu's bot (its `bot_play`,
player info + 216) plays each note as it enters its window: its frets are read as the first note not hit while that note is inside
its window, plus the sustains it holds (`0x82188068`, where the input logic and the sustain's frame both read the
controller), and it strums once in the first frame of that window with no strum waiting (`0x82181104`); its own
strums and fret timing are dropped. Its window
and every rule are a person's. WoR's bot, which strums, needs one strum to take two notes at high speeds (a strum's wait
outlives its hit in WoR's engine), which these presets do not allow.

After the song is unpaused a sustaining fret counts as held for 300 ms, so the fingers that left the
neck for the pause menu find it again (`src/gameplay.cpp`, from `SAP_UnPause`). With every preset but Default, and with
Default when the sustain drop leniency is on.

## The window on the highway

`ghwor.hit_window_band` (off; launcher: Customize > Hit window > Show the hit window): a gray
band under the notes, from where a note is when its window opens to where it is when it closes. It is the
engine's window of the next note to hit, so YARG's dynamic one shrinks and grows on screen. `src/hit_window_band.cpp`,
hook `0x8219F2E0`.

- It is 24 flat white sprites made by our script `ghwor_hit_window_make` from the game's `setup_highway`, placed in each
  frame from the same position tables as the notes: the highway's scale, width, length, perspective and Hyperspeed are
  followed.
- **With two to four players** the game makes each highway smaller in three ways: all of it narrower (`hw_x_scale`, set on its
  containers), its near end narrower still (`extra_bottom_x_scale`), and lower (`hw_y_scale`, 0.77 with two), which cuts the near
  end off without changing the sides' slope. The sprites are in the beat lines' container, which has the first, take the
  second on the near end only, and go by the game's own table of each row's share of the way (`0x828B12B0`), as a beat line's
  width does. Before, the band was wider than the highway (played with two).
- **The same window is shorter on screen on an easier difficulty:** its notes take longer to cross the highway, so the same
  milliseconds are fewer pixels.
- **With Default it sits a little low.** The game judges a note 16 ms after it crosses the buttons (its own constants: -45 ms
  for the notes, -61 for the input), so more of the window is past them.
- **`ghwor.hit_window_centered`** (off; "Center the window on the buttons", shown with Default only) judges every note
  those 16 ms earlier: the window's center is where a note crosses the buttons, as in YARG. A player used to the game's
  own timing plays late for it: two recorded tries that hit the first solo of "Sudden Death" whole lost the streak in its
  first notes with it on, the first time by one fret about 5 ms late.
- **Casual, Precise and Custom are always centered** (2026-12-20); the switch is for
  Default. They also match a strum against the frets of its own frame only: the game's `form_before_strumming` (25 ms,
  cached at `0x828B1FE8`) also takes the frets of the frames before the strum; 0 with them.

## Notes

Guitar and bass only; the drums keep their own window. One preset for every player, or each their own with
[the players on the main menu](player-slots.md): the config is picked as a player's frame begins (`Select`: the hit window's
hook, the frets' read and the sustain's frame), and the two values the game keeps once for everybody
(`strum_before_forming`, `form_before_strumming`) are written in each player's frame before it reads them.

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
