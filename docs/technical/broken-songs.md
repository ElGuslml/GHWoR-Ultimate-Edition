# The songs that do not load

**Status: working, tried with a missing imported song.** On by default (`ghwor_broken_songs`). Asked for in
[#50](https://github.com/ElGuslml/GHWoR-Ultimate-Edition/issues/50).

## Symptom

In Party Play left on its own, or any random pick, the game may choose a song whose files are damaged. It goes back to
the start with a message that names a package at most, or closes, and nothing says which song it was. The next random
pick may choose the same one.

## Cause

`load_songqpak` (the song's pak) and `SongAudioLoad` (its audio) throw the song away when a file does not load and call
`downloadcontentlost`, which knows nothing of the song. `get_random_song`, which Party Play's playlist asks too, only
looks at whether a song is available, not whether it loads.

A downloadable or imported song whose file cannot be opened does not even get to `load_songqpak`'s own failure: the engine
runs the script `file_media_lost_event` from its loader, whose `downloadcontentlost` ends whatever was loading the song.

## What it does now

- **The log** names each song before it loads: `[songs] loading 48775642 "The Unforgiven" by Metallica (downloadable
  content, dlc392)`.
- **`broken_songs.txt`**, in the user data folder, has a line for each song that did not load: the date, the song, the
  artist, where it is from, what happened and its key. What happened is one of:
  - its files, or its audio, did not load;
  - the game ended while loading it (seen at the next start, by `loading_song.txt`, which is there only while a song
    loads);
  - it was still loading after 90 seconds or more when the game was closed.
- **The game's message** has the song and the artist under its own text.
- **The random picks** leave out the songs of the list. With nothing else left, the game picks as it always did.
- A song of the list can still be chosen by hand. When its music starts it is taken off the list.

A song that loads but plays wrong (no notes, no sound, a crash later in the song) is not detected.

## How

`src/broken_songs.cpp`. Six of the game's scripts tell it of each song through our `ghwor_song_note`
(`src/imported_scripts.cpp`): `load_songqpak`, `unload_songqpak`, `SongAudioLoad`, `get_random_song`,
`create_downloadcontentlost_menu` and `downloadcontentlost`: when that one runs with a song still loading, that song is the
one that failed. The host answers when they read `$ghwor_song_note_done` and `$ghwor_song_broken`. The
music's start is `SAP_Play`'s hook (`src/song_sync.cpp`). The names are the streamer mode's (`src/song_texts.cpp`).

## Turning it off

`ghwor_broken_songs = false` in `ghwor.toml`. To let one song back in the random picks, delete its line, or the whole
file, with the game closed.
