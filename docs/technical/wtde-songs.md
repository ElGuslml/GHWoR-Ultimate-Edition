# Songs made for GHWT: Definitive Edition

**What it does.** The launcher's Custom > Songs also reads the songs made for Guitar Hero World Tour: Definitive
Edition in the folders chosen there. They are in Quickplay+ under "WT:DE", with guitar, bass, drums and vocals as the
song has them, and with their own animations.

A song is a folder with a `song.ini` (`[SongInfo]`), `Content\a<checksum>_song.pak.xen` and
`Content\Music\<checksum>_1/_2/_3/_preview.fsb.xen`. A `category.ini` near them names the playlist of the songs whose
`GameCategory` is its checksum; else the playlist is the folder, as for Clone Hero's songs.

**The notes.** The pak is a World Tour chart, so the converter is the disc import's (`song_import.h`,
`WtSongConverter`). What the community's compilers write otherwise is read too (`wtde_song.cpp`): texts in place
instead of by key, narrow or wide, stand-ins for what the song lacks (a "NO LYRICS" vocal, a star phrase of nothing),
difficulties without notes (they play Expert's) and more than 8,191 notes a part. A section whose name nothing gives
is left out: one without a text crashes the game as the song loads.

**The show.** These songs' animations are in the pak, but the events that play them are in the chart's `_performance`
list, which Warriors of Rock does not run: it runs `_scriptevents`. The converter moves them there (clips, loops,
idles, faces), as the disc's songs have them, with each clip's speed, and lists the loops in the `.perf`'s
`gh6_actor_loops`, or the game does not load them. A loop only World Tour has is played as one of the game's. An
animation that cannot be read is left out with what names it, not the song. Scripts of a song's own are not run. A
song without animations, loops or lights gets the show made for Clone Hero's songs (`stage_show.cpp`) and the singer's
face from its lyrics.

**The music.** The banks are already the game's kind (FSB4, MP3 at 48 kHz). Nothing is copied: the game reads them
from the player's folder and encrypts them as it reads, with the key of the name the song has here (`BankFileReader`,
`src/clonehero_songs.cpp`). A bank that comes encrypted is read with its own name's key first. The launcher measures
each song's loudness (24 places of a second) and sets its volume to match the game's songs; the `Volume` of its
`song.ini` is not used.

**Checked by code, not yet in the game.** Four songs, two of each compiler (Addy's Song Compiler and GHSDK): every
animation, clip, face, loop and section name that a pak's events name is there, and the times are in order. The banks
go byte for byte through the game's reader and back. Damaged paks (2,400, and 249 more under the address sanitizer)
are converted or refused, without a crash. Not known: what the game does with a song that has no preview bank.

**Turning it off.** Custom > Songs > the folders' button, and stop reading the folder; or `ghwor.clonehero_songs =
false`.
