# The player's own songs and online play

**What it does.** With someone else in the game, Clone Hero's and Rock Band's songs are offered when everyone has them
too, told by their notes: the same chart from another folder, with another title, list or audio file, is the same song;
two charts of one song with other notes are not. Each player sees them under their own names and lists. Alone, with
online play on too, they are all there.

**Cause.** A song crosses the network as a 32-bit key and each PC loads its own files. The game asks the other machine
only for the downloads' names (`dlcNNN`) and takes any other as there; a friend without the song, or with other notes
under the same key, crashed.

**How.** `src/clonehero_online.cpp`:
- at the start, with online play on, a hash of each converted chart's notes is made in the background (about 5 s for
  2,000 songs the first time; kept in `userdata\clonehero\note_prints.txt`);
- each game gives the others its list (12 bytes a song) through the SDK's title data
  (`IXAMOnline::SetTitleData`, `GetTitlePeers`);
- `issongavailable`, which every song list, the random songs and the saved setlists ask, says yes only to the songs that
  everyone in the session has;
- a song chosen on another PC is given by its key here (a hook where the game receives a script call,
  `hooks/clonehero.toml`). One that is not everyone's is left out; if it is in the host's final list, this game leaves the
  match to the lobby with the game's own notice.

Everyone needs a build with this: with an older one in the party none of them is offered. Not matched: a song as
`.chart` on one PC and as `.mid` on the other, and charts converted by launchers whose converters give other notes.

**Off.** `ghwor.own_songs_online = false`: none of them with someone else in the game, as before.
