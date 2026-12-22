# macOS: frames shown a refresh late

**Symptom.** On a MacBook Air (M5) at 60 FPS, some stretches of a song dropped a frame now and then, more in venues with
a lot on stage (Serpent's Stronghold), although neither the processor nor the GPU was full. Turning settings down saved
power and left the late frames.

**Cause.** The game draws its 3D scene over two frames, so a heavy frame and a light one alternate: together about 30.5
ms of GPU in that venue, of the 33.3 ms two refreshes last. NativeXRenderer gave each frame to the GPU in one piece when
it was shown. With V-Sync, MoltenVK holds that piece until the display frees an image, so the GPU sat idle for about 9 ms
with the frame's whole work ready, and the heavy frame then ended after its refresh.

**Fix.** NativeXRenderer D-next-14 (`native_x_renderer.submit_before_present`, on on macOS, off elsewhere): the frame's
drawing goes to the GPU as soon as it is recorded, and only the last step, the picture into the window, waits for the
display.

**Status.** Measured on the MacBook Air M5 in the 13 venues, 3,000 frames of a song each: 31 late frames before, 4
after, 11 venues with none; a whole song in Serpent's Stronghold: none of 11,658. Gustavo played it: smooth. **Still
there:** a frame of 34 to 84 ms at the start of a song in The Monument, as before the fix. A long frame every ten
minutes was another program's: Microsoft Teams, open in the background, takes about eight cores for a quarter of a
second. The chip's power is the same: the work is not less, it starts sooner.

**To turn it off:** `submit_before_present = false` under `[native_x_renderer]` in `ghwor.toml`, or
`--native_x_renderer.submit_before_present=false`.
