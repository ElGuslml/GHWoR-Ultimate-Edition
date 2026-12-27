# Streamer mode: the song playing in a file for OBS

**Status: built (2026-12-20, branch `feat/lobby-choices`), not yet played.** Off by default.

## What it does

With **Settings > General > Streamer mode** on, the game writes the song you
are playing to `<user data>\streamer\currentsong.txt` (UTF-8). An OBS **Text** source with "Read from file" shows it.
The file is written when a song's music starts and emptied when it stops, so nothing shows in the menus.

Its text is the **Text** row under the switch (`ghwor_streamer_format`), with its placeholders:
`%s` the song, `%a` the artist, `%b` the album, `%y` the year, `%g` the genre, `%p` the
playlist, `%c` the charter, `%n` a new line, `%i` the path of the song's cover picture. By default
`%s%n%a%n%c` (the song, the artist and the charter, a line each).

## Where the texts come from

- The player's own songs (Clone Hero, Rock Band): their library (title, artist, album, year, genre, playlist,
  charter). Their cover: `album.png` / `album.jpg` in the song's folder.
- The disc's songs and the downloaded content: their props in `gh_songlist_props` (title, artist, year, album and
  genre when they are texts). The disc's titles and artists are the game's localized texts: their text in the game's
  language comes from the game's own table (the one its `sub_823D7288` looks a text up in). They have no charter,
  playlist or cover. The downloaded content's (the songs imported from other games too) are a level further down, in a
  struct for each source that `download_songlist_props` refers to. 2.2.0 did not look there, and wrote nothing for them.

## How

`src/streamer.cpp`, called from the song player's hooks of `src/song_sync.cpp`: SAP_Play (the music starts:
Quickplay+, each song of a setlist, Party Play, practice, online) writes, SAP_Stop / SAP_Unload / SAP_DeInit empty it.
The song is the first player's own (`current_song_name`): WoR leaves `$current_song` at `none`, which is why the
first build wrote nothing. The calibration screen's song is left out. The file is written on a thread of its own,
through a temporary file renamed over it (tried again for half a second while OBS has it open).

## Turning it off

The switch, or `ghwor_streamer = false` in `ghwor_options.toml`.
