# The singer's voice crackling (a PC microphone)

- **Symptom:** with a PC microphone, the singer's voice comes out of the speakers broken up, as a buzz over it, from the
  first note to the last. The music is clean. Up to 2.2.0, on any PC.
- **Cause:** the game keeps two reads of the microphone going, 8 ms of sound each, and looks at them at every audio pass
  (5.3 ms), always the first one first (`sub_82438300`). On the console a read ends every 8 ms, so it never finds both.
  Windows hands over a microphone's sound 10 ms at a time: every 40 ms both reads ended together. The older one was then
  in the second place, and the game took the two the wrong way round. That is three cuts every 40 ms, 75 a second. The
  game's pitch detector heard the same.
- **How it was found:** a player's video. Above 6 kHz the sound pulses at 25, 100, 125, 150, 225 and 250 Hz while they sing
  and not while they are quiet; two pieces of 8 ms swapped every 40 ms give the same lines.
- **Fix:** a read ends only once the game has taken the one before it (`apu.usb_microphone_in_turn`, SDK change next-20; on
  in `src/startup.cpp`). The next read ends at once, on the game's own thread, as it asks for another, and the
  microphone's thread has the priority of the other sound threads (`apu.thread_priority`), so that a slow or busy PC
  loses nothing. Tried with a pretend microphone and the SDK's own code: from 61 to 93 cuts a second to none, with the
  processor idle or full. In the game: a song sung with a PC microphone, clean (2026-12-26).
- **Turn it off:** `apu.usb_microphone_in_turn = false` in `ghwor.toml`.
