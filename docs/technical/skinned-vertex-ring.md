# The picture stopping in the band's screen: no vertex memory left

**Status: fixed (2026-12-29), `ghwor_skinned_vertex_guard` and `ghwor_skinned_vertex_ring_extra_kb`, on by default.**
Reproduced and measured on Linux with a test build; what was not measured is at the end.

## Symptom

With four imported characters in the band, choosing "Play Quickplay+" in the band's screen can stop the picture while
the music goes on. The log has a job worker's crash: `[CRASH] guest thread ... lr=82546CC4`, a read of guest `0x18` in
`sub_82541AE8`, called by the skinning job `sub_82546B20`.

## Cause

A character's meshes are skinned on the CPU in every frame they are drawn in. The vertices go to memory taken from
rings:

| Ring | Size | What it holds | Memory |
|---|---|---|---|
| `0x829C3898` | 17,500 KB | the vertices of most objects | physical (`XPhysicalAlloc`) |
| `0x829C3894` | 7,500 KB | the vertices of the objects with `+156` set and in use | the game's block |
| `0x829C389C` | 80,000 bytes | the buffers' headers, 32 bytes each | the game's block |

The first ring is made for four frames, but the oldest is freed only at the end of the frame, so it holds **five**: this
one and the four before it. A steady scene has a fifth of it a frame, 3,584,000 bytes.

An object has a table with an entry for each of its meshes. `sub_82543078` fills it. When a ring is full its allocator
returns 0, and the fill **stops at that mesh**. That mesh and all the ones after it keep the entry they had:

- **null** in an object that had never been filled. The skinning reads its address plus 0x18, and the game ends;
- **a buffer of an earlier frame** in any other. The ring may have given that memory to another mesh, so both write
  to it.

A band of four imported characters asked for 3.1 to 3.7 MB a frame, differently in each start of the game. In some
starts the ring was full all the time, in others never. Leaving the band's screen adds an object with one mesh (48,480
bytes): with the ring full, it is the one that gets nothing.

## Fix

`src/skinned_vertex_ring.cpp`, `hooks/skinned_vertex_ring.toml`.

**A larger ring.** `ghwor_skinned_vertex_ring_extra_kb` (0-16384, 4096 by default) adds to the first ring, for 4.4 MB a
frame.

**No crash without room.** `ghwor_skinned_vertex_guard`:

1. At the fill's end, the entries it did not reach are made null.
2. The three skinning jobs and two other readers of a buffer go on to the next mesh when there is none. In four of the
   five, this is at the game's own branch for a mesh without skinned vertices. A few instructions later, at the
   buffer's first use, the loop's counter is no longer in its register, and the next mesh would be read from a wrong
   address.
3. No draw item is made for such a mesh. Every draw item is made in `sub_82558E50`, so this is one hook.

A mesh without room is missing from that frame and is back in the first one with room. The log says so, at the first
time and then at each power of two: `[skinned vertices] no memory left in a frame for ...`.

**When it applies.** `sub_82543078` has one way in: it sets the object, the first mesh and the end before its first
branch, and an object with no meshes leaves with the first mesh equal to the end. The hook does nothing then, so it
never works on registers that are not set.

**Until the next frame.** The fill does not look at the frame an entry was filled in; its callers do, at the object's
own stamp (`+108`), which is set when the object's skinning is queued, whether the fill was whole or not. So the meshes
before the stop are skinned and drawn, and the others wait for the next frame. `sub_8240C340` fills an object without
looking at the stamp: a second fill starts again from the first mesh, with new memory for each.

**Threads.** `sub_82549E28` waits for the object's last skinning job to end (bit 2 of `+125`, which each job clears at
its end) before the fill, and queues the next job after it, so no job reads the table while the hook writes to it. The
direct fill in `sub_8240C340` skins on the same thread, right after. The frame's fill and draw found by following the
calls are both under `sub_823DC808`, on the main thread. Some of their callers are reached only through pointers and
were not followed.

## What the larger ring costs

The GPU reads the first ring, so it must be in the 512 MiB physical space, not in the unused virtual memory the song's
heap is in ([game-memory.md](game-memory.md)). Each KB added is a KB less for everything else there. The ring keeps the
game's size when it and 32 MiB more are not free at the boot.

The least left in 14 songs of one venue, with four imported characters and 4,096 KB more, was 24 MiB. Other venues may
leave less.

## Measured

| Run | Failed requests | Crashes |
|---|---|---|
| The band's screen to the song list, the game's size, guard off | in the 2 runs that crashed | 2 of 3 runs |
| The same, guard on | 4, in 2 of the 3 runs | 0 of 3 |
| The same, 4,096 KB more | 0 | 0 of 2 |
| 14 songs in one venue, 4,096 KB more | 0; at most 19,224,704 of 22,114,304 bytes held | 0 |
| A song, a ring of 4,000 KB, guard off | the first one ends the game | 1 of 1 |
| A song, rings of 4,000 and 2,000 KB, guard on | more than 8,000 fills cut in each | 0 of 2 |

`ghwor_scene_every_frame` does not change what the rings take: an object is filled once a frame.

**Not measured:** the frame time. Two runs with the same settings gave 1.8 and 4.7 ms a frame, so the comparison says
nothing. Windows was not tried.

## How to turn it off

`ghwor_skinned_vertex_guard = false` and `ghwor_skinned_vertex_ring_extra_kb = 0` in `ghwor.toml`: the game's own
behaviour.
