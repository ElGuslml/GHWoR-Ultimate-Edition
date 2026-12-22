# The player's own songs at the game's loudness

**Symptom.** Some Clone Hero and Rock Band songs sounded quieter than the game's own songs (a player's report: Kadinja -
Falling Away From Me, Vildhjarta - Den Helige Anden).

**Cause.** The launcher measured a song as the plain RMS of 20 half-seconds of its audio and brought that to a fixed
level (-18 dBFS, at most +6 dB). Plain RMS counts the low frequencies in full, which the ear hears much less, so
bass-heavy masters (metal, djent) read loud and were turned down too far. The target level also sat below the game's
own songs.

**Fix** (`local_docs/155`):
- The launcher measures each song's integrated loudness by ITU-R BS.1770-4 (LUFS, the K-weighted and gated measure
  used for broadcast and streaming), over the whole song with every stem summed as the game plays them
  (`recomp_launcher/modules/guitar_hero/loudness.cpp`).
- The gain brings it to the loudness of WoR's disc songs as the game mixes them (`kTargetLufs`, measured in the game),
  from -30 to +12 dB.
- When the gain would take the song's true peak over -1 dBTP, a peak limiter keeps it under: its gain envelope is
  computed at the scan (10 ms steps, look-ahead, 120 ms release) and kept in the library (`limit=`). The game applies it
  to every stem's bank as it reads it, so the mix never clips.
- The library notes each song's loudness and true peak (`loudness=`). Converter version 8: the next scan measures every
  song again (about a second a song).

**How to turn it off.** Not a setting; a library scanned by an older launcher keeps its old gains.
