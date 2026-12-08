# The song list's order: "The" counts

**Symptom.** In the song list, titles beginning with "The" were sorted as if it were not there: "The Unforgiven" under
U, "The Black River" between "Beautiful Mourning" and "Blood And Thunder".

**Cause.** The game's sort (`sub_820F97D8`) puts both texts in capitals, skips a leading `THE ` and then a leading `(`.
The alphabetical headers (`sub_82114C78`) and the jump to the next letter (`sub_82113960`) take a song's letter after
`The ` the same way.

**Change.** `src/song_sort.cpp`, `hooks/song_sort.toml`: each of the four compares with "The " is answered "not equal",
so a title or an artist is sorted and headed by its first letter, "The" included. A leading "(" is still skipped.

**Turn it off.** `ghwor_songlist_ignore_the = true` in `ghwor.toml` (the console's order).
