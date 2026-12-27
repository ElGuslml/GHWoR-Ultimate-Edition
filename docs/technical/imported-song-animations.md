# The band's animations in the imported songs

**Symptom.** In songs imported from a disc, some cameras showed a member doing something else, or a stand-in shot (Hell
Bent for Leather, Mother of Mercy); drummers played from the notes where their game has a motion capture (Overkill, The
Thing That Should Not Be); some shots stood still on the floor, under a foot (Battery) or, in World Tour's venues, were
another shot; the shot of a singer's own bass or guitar (Ace of Spades, at the start) showed something else; the left thumb
of GH Metallica's singers who play (Lemmy, James) came out through the neck of the bass or guitar; the drummer sat still
while his kit played (Overkill and nearly every capture of World Tour's); a member stayed out of sight long after the shot
that hid him (Beat It's guitarist, missing at his solo); and the band moved with Warriors of Rock's animations between one
capture and the next, not with those of the song's game.

**Cause.** The importer left out:
- the clips of GH Metallica's guest songs, which are among that game's globals and not in the songs;
- the drummers' captures that a song starts with an event of their own, and animations kept in another pak of the disc;
- the body loops with a name Warriors of Rock has too. The games changed many of them and kept the name;
- the events that send a member back to the idle animation, which end a clip before its file does;
- GH Metallica's cameras for its stage in the round (six songs: five shots from each of its four sides).

It also wrote the drummers' hands with too few keys. In World Tour's era the hands hang from the sticks, and the capture moves
the sticks; in Warriors of Rock the sticks hang from the hands, so the importer works out the hands' track from both. It
did that at the times the hands' track already had: two in World Tour's captures, where the hands never move on their stick.

And the game:
- skipped a clip that is only a camera and moves nobody (12 in GH Metallica's songs: Battery, Creeping Death, The
  Unforgiven), but still cut to that camera, which nothing had placed;
- left the members a clip does not name in the clip they were in. In GH World Tour, GH Metallica, GH Van Halen and GH Smash
  Hits a clip sends them back to their idle (World Tour's, to their place too). Beat It puts its guitarist under the stage
  for a shot of the singer dancing; there the next clip, the singer's, brings him back, and here he stayed for the 30
  seconds his animation lasts;
- took any other clip camera when the venue lacked the one the song asked for. GH World Tour's venues have the first four
  (`Moment01` to `Moment04`); the songs of the others, Warriors of Rock's too, ask for up to ten;
- did not have GH Metallica's shot of the instrument the singer plays (camera note 34, `solo_vocal`; 14 cuts in seven of its
  songs, and one in GH Smash Hits' Free Bird). GH World Tour's and GH Van Halen's venues have a camera nobody placed under
  that name, Warriors of Rock's showed the guitarist's instrument, and GH5's and Band Hero's the singer's face;
- poses the left hand another way. GH Metallica's captures hold the singer's fingers open, and with a clip's `chord` on that
  game adds a pose of a hand on the neck to them, another one at each note of his part. Warriors of Rock's `chord`
  replaces the whole hand with a pose of its own, made for a palm about 4 cm away from where the capture has it.

**Fix.** The importer brings them (**the songs of the six games have to be imported again**: DLC > Import says so).
- Each game's body loops are in one archive in its songs' folder, `loops\data\pak\archive\anim_loops_<game>`, under names
  of their own (`_ghm`, `_ghvh`, `_ghsh`, `_ghwt`, `_gh5`, `_bh`): none replaces one of Warriors of Rock's. A loop that is
  the same as Warriors of Rock's keeps its name and is not copied.
- The game puts each `loops` folder over its files (`ConfigureModPacks`, `src/startup.cpp`; before the mod packs, whose
  files win), registers the archives, and adds the lists of `loops.txt` to `g_gh5_anim_sets`
  (`src/imported_characters.cpp`). A song loads its band's loops only: at most 76 animations (the engine takes 96) and
  7.6 MB, in the heap the console had for them.
- A singer with an instrument (a guest: Lemmy, Kurt Cobain) has the song's `rhythm` loops loaded too.
- A moment camera whose animation is on no file of the disc is not cut to.
- A clip that is only a camera plays (`imported_clip_from_old`, `src/imported_scripts.cpp`). It is given to the game without
  `characters`, which its scripts and functions check for.
- A clip is told from Warriors of Rock's by its `anims` or its `startnodes`: some have only one of the two.
- The guitarist, the bassist and the singer go back to their idle and their start node when a clip that does not name them
  starts (`imported_others`, `imported_clip_others_idle` and `_move`). One named with `none` goes on as he was, as in those
  games, and the drummer is left at his capture. No new import either.
- A clip camera the venue lacks is Warriors of Rock's default one (`imported_camera_request`, `default_imported_moments`).
  This one needs no new import.
- The singer's instrument is the venue's own shot of the guitarist's (`Solo_Guitar_Body`, `Solo_Guitar_Neck`: GH Metallica's
  two are the same, on the singer), locked to the singer (`imported_camera_request`, `imported_singer_solo_lock`). A singer
  with no instrument gets a close-up. In every venue; no song of Warriors of Rock's asks for it. No new import either.
- GH Metallica's poses are read from the player's disc and added to the fingers of the 162 captures its singers play so, each
  from its note on (`FingerChanges` in the launcher's `song_import.cpp`, `AddFingerPoses` in `venue_wt_anims.cpp`): James's from the
  song's third guitar track, Lemmy's from the bass's, with the table of poses and the 0.05 s blend the disc has. Those clips
  have `chord` off for the singer, which leaves the fingers to the capture. The guitarists' and bassists' clips keep Warriors of
  Rock's chords, which follow the notes too. A stretch of a capture that a song plays twice, at two places of the notes, has
  the first one's: 31 seconds in the 28 songs, 23 of them in Battery.
- A drummer's hands have a key at every time his hands or his sticks have one (`DrumToWor` in the launcher's `song_import.cpp`,
  `WithTracks` in `venue_wt_anims.cpp`). Hands and sticks are within 0.6 cm of the disc's in World Tour's 71 captures (they were
  up to 89 cm off) and, but for four of GH Metallica's 248, within 3 cm there.
- The cut to a clip's camera is at the clip's own time, as on the disc. The importer rounded it to a frame, up to 33 ms
  early, and the cut began with a flash of where the camera was before.
- GH Metallica's songs in the round cut to that stage's own cameras: the importer gives them the notes 128 to 147, which no
  game has, and `imported_round_camera` plays the venue's camera (The Forum, Meadowlands). In a venue without a round stage it
  is a shot of the whole stage. A member's close-up would not do: every venue places it from where the member starts, and in
  these songs the capture moves the band from the drums, so the camera ends on the member.

The imports take 40 to 126 MB more on disk each.

**Not brought:** the screen effects of a cut (GH Metallica's camera notes 81-88, 101-108 and 110-127); the finger, strum, face
and crowd animations, which are Warriors of Rock's.

**Turning it off.** There is no setting: a song plays what its import has.
