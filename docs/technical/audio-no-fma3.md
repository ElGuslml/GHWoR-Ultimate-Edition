# The sound cutting in songs on processors without FMA3

**Status: fixed in the SDK (change `next-14`), on branch `fix/audio-fma`, 2026-12-21.** Measured on the developer's PC
with the C runtime's FMA3 switched off; the players' PCs are still to confirm it.

## Symptom

In songs the sound cuts many times a second, or plays slow and distorted, with 60 FPS held. Reported on an i5-2400, an
i7-2600 and two i7-3770. Low latency audio and headphones changed nothing. In the log, nothing during the
song, and `keep_time: 375 frames (2000 ms)` dropped a few seconds after it.

## Cause

The game multiplies and adds in one step (`fmadds`) all over its sound mix. The translated code called the C runtime's
`fma()` for each one. On a processor with FMA3 (Intel since Haswell, 2013; AMD since 2012) that is one instruction; on an
older one the runtime computes it in software, ten times slower. The thread that mixes the sound then took five times as
long: 45 % of a core instead of 9 % on an i7-13700K, more than a whole core on those processors. It could not make a
5.3 ms block in 5.3 ms, and the sound device played silence in between.

`[audio health]` said "0 holes" because it counts a hole only between stretches of sound, and here there were none.

## Fix

The product of two single-precision numbers is exact in double precision, so a multiplication and an addition round once
and give the same bits as `fma()`, on any processor. The translated code does that inline. The log's count every 30 s now
says how many periods had no frame and how much silence is still not made up.

Nothing to turn off: the results are the same.
