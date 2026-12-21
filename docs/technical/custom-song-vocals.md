# Singing your own songs (Clone Hero, Rock Band)

**Symptom.** Your own songs had no vocals: their vocal sections were written empty, so a singer got an empty highway and
the lyrics on screen never showed.

**What it does now.** The launcher (Custom > Songs) writes the game's vocal chart from the song's lyrics, and a song
with lyrics is played as **Vocals** in the lobby, like any song of the disc:

- **With sung notes** (a `.mid` with `PART VOCALS`, or `HARM1` without it): the notes at their pitches, slides where a
  syllable is carried to a new pitch, spoken syllables (`#`, `^`) as talkies.
- **Lyrics without notes** (a `.chart`, or a `.mid` without them): **talkies**, any voice in rhythm, one note a
  syllable. A chart with a whole line in one lyric is split into its words.
- **Phrases** from the chart (105 / 106, `phrase_start` / `phrase_end`), else made at pauses; **star power** from the
  chart's overdrive, else by the rule the imported songs use.
- **No lyrics, or another alphabet** (Japanese, Cyrillic, ...): no vocals, as the disc's instrumentals: a lone singer
  cannot pick the song.

The game's lyric font has Western Europe's letters but no `"`, curly quotes, `ã`, `õ`, `Å` or `ý`: quotes become
`'`, and the letters lose their accent.

**Scan again** after updating: the songs are converted again (Custom > Songs > Scan again).

**How.** `recomp_launcher/modules/guitar_hero/vocal_chart.cpp` writes the `.note`'s six vocal sections; the game gets
`vocals_difficulty_rating` and, without a chart, `doesnt_support_vocals` (`src/clonehero_songs.cpp`). The rules were
read from the disc's songs (167 charts, 113 with lyrics) and checked against them: the disc's own lines are its
syllables joined by these rules in 4,726 of 4,728 phrases.

**Turning it off.** There is no switch: a song without vocals in its folder stays without them.

**Checked** (2026-12-13): 455 songs of Clone Hero and Rock Band converted and every section verified; played in Quickplay+
as Vocals (Rock Band, `.mid` and `.chart`, English and Spanish), on guitar with the lyrics on screen, restarted, and a
singer joining Party Play. **Not checked:** the score with a real voice.
