# Lyrics on screen while playing

**What it does.** With **Lyrics on screen (karaoke)** on (launcher: Customize > Gameplay; `ghwor_show_lyrics = true`,
off by default), the song's lyrics are shown while you play guitar, bass or drums: the current line and the next, with
no microphone, no pitch lanes and no score.

**How.** The game has this display and never switches it on: at a song's start, with the global
`g_backup_vocals_enabled` (0 on the disc) and at most three players, it makes a lyrics-only vocals highway that belongs
to no player and reads the song's Easy vocals chart. The option makes that global 1 (`src/lyrics.cpp`).

They sit at the top of the screen: the game's own place for them is a third down, over the band, and the option moves
it (`g_backup_vocals_highway_offset`, 140 on the disc, -40 here).

**When they appear.** The game makes the display before the band's intro, and it shows the first line at once: it sat
on screen over the intro. It is now made hidden and fades in over a second when the music starts (lines added to the
game's `start_gem_scroller`, `backup_vocals_create_highway` and `begin_song_after_intro`; `ghwor_music_started`).

**Size.** **Lyrics size** under the switch (`ghwor_lyrics_size`): very small 50 %, small 75 %, normal 100 % (default) or
large 125 %. The display is scaled and moved so that the lines stay centered and the first one the same distance from
the top (a line added to the game's `backup_vocals_create_highway` script when it starts). Seen on screen at 50, 100
and 125 %.

**Not shown**

- with a singer in the band (the vocals highway has the lyrics already);
- with four players (the game's own condition), and so in Party Play, which keeps four players' places (seen
  2026-12-21: the display is never asked for there);
- on the calibration screen (it plays its highway as a song does; they ran there, 2026-12-20);
- for your own songs (Clone Hero, Rock Band) without lyrics (those with lyrics have them: see
  [singing your own songs](custom-song-vocals.md)).

**The chart.** The display asks for a backup singer's chart (`backup_vocal`), which no song has: the game misses it
and crashes at the song's start. The option gives it the lead vocals' chart instead (`vocal`, a hook at the chart's
loading).

**Guards.** The same file leaves the highway unmade when nobody is in the game (the game would leak it), and keeps two
of the vocals highway's messages from the one with no player, whose handler writes through a player's data
(`hooks/lyrics.toml`).

**Checked** (2026-12-13, 3440x1440 at 160 FPS, the debug menu's bot): a whole Quickplay+ song and its retry, the
lyrics in time and filling in as they are sung; your own songs, a restart from the pause and a song of yours without
lyrics. **Not checked:** bass and drums, Practice after a section loops, a player changing instrument mid-song.

The log says at each song's start whether it has them (`[lyrics]`).
