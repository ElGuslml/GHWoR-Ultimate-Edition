# macOS: the wait for the vertical blank

**Symptom.** On a MacBook Air (M5, no fan) a song at a steady 60 FPS kept the chip at about 6.9 W, 4.3 W of it the
processor, whose performance cores ran at 4.1 GHz with little to do.

**Cause.** The game ends each frame by telling the graphics chip to wait for a word in memory that its vertical blank
interrupt sets. The SDK looked at that word about 100 times a frame, for about 11 of the frame's 16.7 ms, and every look
woke a thread: enough for macOS to keep the cores at a high clock.

**Fix.** `gpu.wait_reg_mem_on_vblank` (the SDK's change next-20), on in macOS's defaults (`src/startup.cpp`), off
elsewhere: once eight waits in a row on the same word have ended at a vertical blank, the thread sleeps until the next one.
A wait that ends at another time puts the word back to being looked at. The log says so: `wait_reg_mem_on_vblank: 1FCA3006
is set at the vertical blank, waited for on it`.

It was tried first on 2026-12-20 and left off: it lost frames in a song's busiest part. That was the fault described in
[macOS: frames shown a refresh late](macos-late-frames.md), which needed the cores fast to hide it.

**The controllers' own thread.** On Windows a thread reads the controllers 1000 times a second (`hid.sdl.poll_rate_hz`,
since 2.1.0), for now only to measure what reading once a frame loses. In macOS's defaults it is off: with a DualSense
connected it cost 0.2-0.3 W of about 4.5. The buttons' debounce and shortest press stay on.

**Status.** Measured on the MacBook Air M5 in the 13 venues, one run each, with everything else the same: the chip 6.9 ->
4.7 W on average, the processor 4.3 -> 2.3 W, no late frame in 39,000. Two whole songs
(Serpent's Stronghold and Metallic Lab, 23,315 frames): none late either, 5.6 and 4.7 W; with other programs filling the
efficiency cores, none of 3,000. A player's test is to come.

**To turn it off:** `wait_reg_mem_on_vblank = false` under `[gpu]` in `ghwor.toml`, or
`--gpu.wait_reg_mem_on_vblank=false`. The controllers' thread on: `--hid.sdl.poll_rate_hz=1000`.
