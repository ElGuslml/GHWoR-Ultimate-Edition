# The game's memory: more room than the console had

- **Symptom:** a large song pak or a busy imported venue could run the game out of memory. GH Metallica's songs, with
  their motion capture, are 19-27 MB, and the song heap is 9 MB, so a pak that did not fit was loaded into the
  bottom-up heap (26.5 MiB free in a song). Battery stuttered in one part.
- **Cause:** the game still sizes its memory for the Xbox 360. At startup it takes one block of 360 MiB and cuts every
  heap out of it, and the song heap keeps the console's 9 MB. On the console the 512 MiB also held the system and the
  executable. Here the executable lives elsewhere, and the guest's virtual memory has about 1 GiB that the game never
  uses.
- **Fix** (`src/game_memory.cpp`, `hooks/game_memory.toml`):
  - The block is 32 MiB larger (392 MiB). The bottom-up heap gets it.
  - The heaps that only the CPU reads take their memory from that unused virtual memory, outside the block: the song
    heap, the musicians' animations, the anim nodes and the skeletons. The song heap is 64 MiB there, so a song pak
    no longer reaches the bottom-up heap.
  - A heap of ours there too: the players' own copies of the notes' materials ([gem-colors.md](gem-colors.md)), 2 MiB, made only
    when a player's first copy is.
  - The zone heap's 4 MiB more for imported venues ([mods.md](mods.md), "the zone heap") is set here too.

  In the bot's songs: the bottom-up heap 77.9 MiB free (was 26.5), the song heap 38-42 MiB free with the largest
  songs. The physical memory left for the GPU in a song: about 32 MiB.
- **Not changed:** the memory the GPU or the audio decoder reads must stay in the 512 MiB physical space, which is a
  hard limit. The engine's fixed pools (object counts) are another topic.
- **Turn off** (in `ghwor.toml`):
  - `ghwor_memory_region_extra_mb = 0` (0-48);
  - `ghwor_memory_virtual_heaps = false`;
  - `ghwor_song_heap_mb` sets the song heap's size (9-256, default 64; only with the virtual heaps).
