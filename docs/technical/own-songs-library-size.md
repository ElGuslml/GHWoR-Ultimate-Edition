# The player's own songs: large libraries

**Symptom.** With about 2,800 or more songs of the player's own, the game crashed while starting.

**Cause.** The game keeps a results tag for every song, and each tag's packed values take one of the 6,400 slots of a
fixed pool. Its own songs use 3,597 of them, so 2,803 slots were left. The next tag after the last slot was one of the
game's own, which got no memory and was written through a null pointer.

**Fix.** A tag of the player's own songs keeps its packed values in memory of the port's own, in the same format. The
game still packs and reads them, its pool holds only its own songs' tags, and `clonehero\scores.txt` is as before
(`src/clonehero_scores.cpp`, hooks in `hooks/clonehero.toml`). Checked with 3,000 and 10,000 songs; the song list
with far larger libraries is not covered by this.

**The start with a large library.** Two lookups walked every song once a song, which made the start grow with the
square of the library:
- the files laid over the game's folders were found one by one (fixed in the SDK: each folder's files indexed by name);
- a song's facts were found by walking every song's: the game's four walks of a struct (a value by key, the scripts'
  `struct.key`, "holds this key", the unnamed components) answer the player's own songs from maps
  (`src/clonehero_songs.cpp`, hooks in `hooks/clonehero.toml`).

With 10,000 songs the start went from 20.6 s to 9.1 s (7.7 s with 2), and opening the song list from 3.8 s to 1.3 s
(3,000 songs: 0.5 to 0.3 s). What is left grows in line with the library.

**Memory with a large library.** While the song list is open the game builds about 25 script components, one script
struct and a few small blocks a song. Its pools for them hold 80,000 components, 60,000 structs and a few thousand
small blocks of each size; past them the blocks came from the game's main heap, which has ~80 MiB free and keeps its
free blocks in a sorted list walked at each free. Leaving a list of 10,000 songs took 1.5 s, one of 100,000 82 s, and
past ~50,000 songs the list would not fit. These pools now grow with the player's own songs and take their memory from
the guest's unused virtual memory, outside the game's block (`GHWoRScriptPoolSizeHook`, `GHWoRSmallPoolCountsHook`,
`GHWoRSmallPoolRegionHook`): with 100,000 songs about 85 MB there, and the main heap is not touched.

**The list slower at each return to it** (large libraries, until the game was restarted; checked with 2,000 songs: nothing lost from one
song to the next, no pool out). The game builds the
headers of the sorts by source and by genre in an array it never frees: some 450 small blocks with 2,000 songs were lost at each
opening, until its small pools were out and every block came from the main heap. The array is freed now where the game leaves
it (`GHWoRSongListHeadersFreeHook`, `src/song_lists.cpp`), and the pools are sized for real songs' texts.

**The deferred deletions, dropped.** The game retires materials while playing (about four a second with notes being
hit) through a queue that deletes them some frames later (`sub_824335C0`). Before each entry it asks whether the
entry's address is the memory manager's (`sub_823914D8`), which only knew the game's block. With the small pools outside
it the answer was no, and every entry was dropped without being run or freed: with any song of the player's own, the
materials and their blocks leaked until the small pools ran out (17 of them in one session), and the render thread's
small blocks came from `heap_engine`, which has ~64 KB free. A session froze that way, its music still playing, on such
an allocation (48 bytes, aligned to 32) 13 minutes in. `sub_823914D8` now answers yes for the pools' region too
(`src/clonehero_songs.cpp`). Measured with the debug menu's bot on Expert, 80 s: 975 entries stuck and four pools empty
before, 3 waiting their turn and none empty after.

**A random song past ~65,000 songs.** At each start a script asks for a song picked at random; with more than ~65,000
songs the index it computes can be negative, and the game read a missing list (a crash at the start about one time in
two). An index past every song is taken modulo their count (`GHWoRSongIndexHook`).

**With 100,000 songs** (measured with a generated library): the start 27.5 s, the song list opens in ~11 s, leaving it
for a song under 1 s, no crash in five starts. The launcher says when a library passes 25,000 songs that the game
takes longer to start and to open its list.

**Disk.** Each song's pak (its chart, cameras, lights and the singer's mouth) is written compressed by the launcher
(`clonehero\charts\<id>_song.pak.z`) and inflated by the game when it opens it (`src/clonehero_songs.cpp`): about
half the bytes, ~25 GB at 100,000 songs instead of ~50. The audio is never copied. Paks written before stay as they
are and are read as before.

**Turning it off.** With `ghwor.clonehero_songs = false` none of these songs are loaded.
