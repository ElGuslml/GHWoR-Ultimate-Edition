# Clone Hero's notes the game could not hit

**Symptom.** In a Clone Hero song, chords in a tap phrase counted neither tapped nor strummed, and a note played on a
lower fret while a sustain is held (yellow held, then red) counted as missed.

**Cause.** The game's own charts hardly have either (24 of 586,448 notes; a lower note mostly in the developers'
"DebugDownExtSust"), and its input (`sub_82180BA0`) does not foresee them. In a tap phrase the frets held are taken as
the highest one only, which no chord is, and a chord there reads nothing else. A single note is hit by the highest fret
held, the sustain's.

**Fix.** `src/clonehero_notes.cpp`, `hooks/clonehero_notes.toml`:

- In a tap phrase, while the next note is a chord, the frets held are taken as they are; a strum hits it too.
- For a single note or a HOPO, the frets of the extended sustain it is in are left out, as the game already does for a
  chord (the note's accent byte).

Every song plays by it; in the game's own nothing changes but those few notes.

**A note rolled onto held ones came late.** With green, red and yellow 70 ms apart and all three sustained, yellow
counted only after red had left the hit window (and was lost without the infinite front-end). The frets left out were
taken from the oldest note in the window, red, already hit. They are now taken from the note to be hit next.

**A HOPO chord right after a HOPO could not be hammered** (the disc has 33, nearly all in Rush's 2112 part 7, Stray Cat
Blues and Cherry Bomb; Clone Hero's and Rock Band's charts many more). It took a strum, or every fret let go and the chord
pressed late. The note just hit is the one the game looks at first until it leaves the window, and its kind decides how
the frets held are read for the next one: after a single note only the highest one, which no chord is. The next note's
kind decides now. The reverse is fixed too: a single HOPO after a chord with a lower fret still held, which the game read
as the exact frets. Every hit window preset, Default too.

**A chord inside a held open note** (Talk, Nasty: an open sustain with blue and orange over it; 2026-12-15). The chord
was hit, but its sustain did nothing until the open one was over. The game runs one sustain at a time; a note joins the
running one only when its accent mask leaves a fret out, and the mask has no bit for the open note, so the chord waited
in the queue. It now joins it (`GHWoRSustainJoinsOpenHook`), and the open note goes on under the chord's frets: the game
takes "open" as no fret held, which would have ended it. Each ends on its own: the chord's frets when let go, the open
note at its end, or at a fret that is neither's. Checked by playing.

**Off.** `ghwor_clonehero_notes = false`.

**The guitar's open notes had no flames.** The game's guitar charts have none, so `GuitarEvent_WhammyOn` /
`GuitarEvent_WhammyOff` and `GuitarEvent_Open_Note_Sustain` ask for the bass, and the wave on a hit takes the drum kick's
orange off the bass. Five scripts patched at the start (`src/imported_scripts.cpp`, `PatchOpenWhammy` and the three after
it): a guitar's open note has the bass's purple wave and its flames while held. `ghwor_fx_open_note` and
`ghwor_fx_sustain` hide them as the bass's. Checked by playing.

**The puffs of smoke on the highway** were open notes inside a tap phrase: the game's picture for an open tap is its
placeholder (`Mat_Placeholder`). The launcher's importer ends a tap phrase before an open note, which stays a HOPO. Songs
converted before: Custom > Songs > Scan again.
