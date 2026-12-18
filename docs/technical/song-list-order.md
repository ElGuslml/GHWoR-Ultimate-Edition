# The song list's order: "The" counts

**Symptom.** In the song list, titles beginning with "The" were sorted as if it were not there: "The Unforgiven" under
U, "The Black River" between "Beautiful Mourning" and "Blood And Thunder".

**Cause.** The game's sort (`sub_820F97D8`) puts both texts in capitals, skips a leading `THE ` and then a leading `(`.
The alphabetical headers (`sub_82114C78`) and the jump to the next letter (`sub_82113960`) take a song's letter after
`The ` the same way.

**Change.** `src/song_sort.cpp`, `hooks/song_sort.toml`: each of the four compares with "The " is answered "not equal",
so a title or an artist is sorted and headed by its first letter, "The" included. A leading "(" is still skipped.

**Turn it off.** `ghwor_songlist_ignore_the = true` in `ghwor.toml` (the console's order).

## Accented first letters: a crash sorting by title or artist

**Symptom.** Sorting the song list by title or artist crashed the game when a title or artist started with an accented
letter or an inverted mark ("Ángel", "¡Corre!"): the player's own songs, Rock Band's too.

**Cause.** The sort folds a text's first letters to plain ones first (`sub_823B8198`: "Á" to A, "¡" to !, ...), but the
jump to the next letter and the headers take a song's letter as it is, and step through their letter entries by the
distance between letters. "Á" is far past "Z", so they stepped past the end of the entries and read a missing one.

**Fix.** `GHWoRSongLetterHook` (`src/song_sort.cpp`, `hooks/song_sort.toml`, one hook in each): the song's letter is
folded as the sort folds it, so "Ángel" is headed under A where it is sorted; a letter the fold does not know (sorted
after Z) is held to the last entry. Titles and artists from A to Z are unchanged.
