# Custom Settings in the song list

**What.** A song chosen in the song list (green) offers **Custom Settings >** second, after Play Song, in place of
"Download Similar Songs" (which opened the store). It opens two pages:
- **Modifiers**: the first row chooses whose: the whole band or one player. Then that player's instrument's own: All
  HOPOs, All Taps, All Strums, Mirror Mode, Note Shuffle, Color Shuffle, Hyperspeed (guitar and bass); Mirror, Note
  Shuffle, Color Shuffle, Hyperspeed, Auto Kick, Freedrum (drums); Hyperspeed (vocals). Then the band's: No Fail,
  Performance Mode, Focus Mode, HUD Free Mode, Air Instruments, Invisible Rockers. "Turn All Off" at the end. All HOPOs,
  All Taps and All Strums exclude each other. The texts are the game's own (All Strums is ours).
- **Song Speed**: 50 % to 200 % by 5, then to 500 % by 25: the game's own song speed (practice's), in Quickplay+ and Party Play with
  nobody else; the music, the scene and the notes at that speed. The hit window: Default's keeps its length in real
time (the game's); every other preset's is in the song's time (`docs/technical/hit-engine.md`). At any speed
  but 100 % the score is not saved. The music keeps its pitch (see below).
- **Special Characters** (with imported songs' bands or guests): who gets a song's band (everyone, bots only, nobody),
  each game's band look (GH Metallica: normal, 80s, zombie, off; GH Van Halen: normal, young, off), each game's guests
  (on, off) and Alex Van Halen's kit (1-5). They play from the next song, and are written into the launcher's options
  file at once.

Online with another player the item is hidden. The game's modifiers are set where the game itself keeps them (as its
lobby's Extras do, which then show the same values), so the song plays them; the game's rule stays (with most of them
the score is not saved). They are not written into the save. All Strums is ours: the player's notes are neither HOPOs
nor taps.

**How.** The panel is the game's own song-options panel; its pages are types of our own, drawn by our scripts
(`src/imported_scripts.cpp`: `ghwor_cs_*`, and the game's `songlist_options_create_menu_options` and
`ui_create_songlist_options`, whose first four items' flags are read by position). Their data and texts are globals
made at the start (`src/custom_settings.cpp`). All Strums: two hooks (`hooks/custom_settings.toml`): each note's HOPO
flag cleared where the game builds the notes (`sub_82192858`), and the player's tap phrases answered as none
(`sub_82188388`).

**The songs' bands in game.** Every band a song can get is made at the start (each look, the guests'), and our
`imported_band_apply` takes the one the values name at each song; before, only the launcher's choice was made.
Online play on, alone, the songs' bands, Alex's kits and the in-game highway menu now work too (they waited for no
network game, and with online play on every band lobby is one).

**Online play on, alone.** The game plays no cheat in a network game, and with online play on every band lobby is one,
a player alone too: its cheats' own checks read "not a network game" when nobody else is in the game (11 hooks, the
cheats' gates only). A song's end no longer turns off the cheats not unlocked with the game's codes while Custom
Settings is on.

**The music's pitch at another speed.** The game's song player already keeps the pitch in practice: at a slow speed
it makes a pitch shifter, puts the song's streams through it instead of their busses, and sets its pitch to 1 / speed.
It does so only when its mode is practice; three hooks (`GHWoRSongSpeedPitchHook`, `sub_820D7D68` and `sub_820D8548`)
make a speed other than 100 % read as practice at those three checks only, so Custom Settings' speed takes the same
path. While the speed is not 100 % the streams skip their busses, as in practice (the instruments' own volume rows and
the venue's EQ do not apply then). FMOD's pitch shifter takes a pitch from 0.5 to 2.0 by its parameter's description
(enough to 200 %); the hook lowers that minimum to 0.1 once, so above 200 % its 1 / speed is kept (the shifter's own
code takes any factor). `ghwor.speed_keep_pitch = false`: the pitch rises and falls with the speed.

**Mirror and Note Shuffle keep the sustains.** With either cheat the game's note builder (`sub_82192858`) set every
fret's sustain end to 1 for most notes on guitar and bass (any note with a lane of no time), so a sustained note had no
tail. Two hooks keep the ends (`ghwor.cheats_keep_sustains`, on); the mirroring and the shuffle are the game's. While
such a note is held any fret counts, as the game makes its lanes for both cheats (`local_docs/177`).

**Turn it off.** `ghwor.custom_settings = false` in `ghwor.toml`: the game's own song options.
