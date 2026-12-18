# Rock Band's songs

**What it does.** The launcher's Custom > Songs also reads Rock Band's Xbox 360 packages (LIVE, PIRS or CON files) in
the folders chosen there. Their songs are in Quickplay+ under "Rock Band", guitar, bass and drums. The same files out of a
package are read too, laid out as in it: `songs\songs.dta`, and `songs\<name>\<name>.mid` and `.mogg` (or the plain
`.ogg`) beside it, or all in one folder.

**How.** As Clone Hero's songs: only the notes are converted.
- The launcher (`rockband_import.cpp`) reads a package's `songs\songs.dta`, converts each song's `.mid`, and writes in
  `clonehero\library.txt` where the song's audio is inside the package and which of its channels each instrument plays.
- The singer's face is the song's own: Rock Band's packages hold the face animation in `<name>.milo_xbox`, and the launcher
  (`rb_face.cpp`) turns its mouth, brows and blinks into the game's. Without that file, or when it does not go with the
  singing, the face is made from the lyrics, as for Clone Hero's songs (`lip_sync.cpp`: the words'
  sounds, and the shapes and timing learned from Rock Band's own faces).
- The others who sing (`backing_voices.cpp`): the guitarist, the bassist and the drummer where the song marks them singing
  along (`VENUE`'s notes 87, 85 and 86), with the harmonies' words (`HARM2`, `HARM3`) when it has them, else the singer's. The
  Beatles' songs have a face for each of them. In Clone Hero's songs, the lyrics in parentheses, or some lines of the
  choruses. The game blends into and out of each of these animations (`play_special_facial_anim`, patched in
  `src/imported_scripts.cpp`).
- The show is the song's own too (`rb_performance.cpp`, from the `.mid`): the cameras' cuts, the lights, spots and pyro of its
  `VENUE` track as the game's nearest ones, what each member does (`[idle]`, `[mellow]`, `[intense]`, `[play_solo]`), the left
  hands (notes 40 to 59) and the drummer's strokes (24 to 51). What a song lacks is made from its chart
  (`stage_show.cpp`), as for Clone Hero's songs.
- The game (`src/clonehero_audio.cpp`, the launcher's `audio_file.h`) decodes the audio from inside the package while it
  plays: the Ogg Vorbis of a `.mogg` with up to 16 channels, mixed into the game's own places (guitar, bass, vocals,
  drums, the rest, the crowd) with the package's volumes and sides.

**Not read.** A song whose audio is encrypted: the launcher lists it under "Can't be used". Nothing here decrypts
it.

**Turning it off.** Custom > Songs > the folders' button, and stop reading the folder; or `ghwor.clonehero_songs = false`.

Drummer generation keeps the separated audio in memory and saves only hit times. Any future separated audio must
live under the launcher's user data, outside every song folder, with basenames absent from the game's and importer's
stem lists. The game plays the full song mix unless the player chose to generate the complete set of stems.
