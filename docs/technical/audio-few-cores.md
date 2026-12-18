# Slow, distorted music on CPUs with few cores

**Status: fixed in the SDK (`runtime.time_critical_threads`, on by default), 2026-12-17.** Measured on the developer's
PC held to four efficiency cores at half their clock; the players' PCs are still to confirm it.

## Symptom

On a 4-core CPU without Hyper-Threading (an i5-2400, GitHub issue), from a song's start the music played slow and
stretched, the guitar like static, the sound falling behind the notes, with 60 FPS held. Also briefly on loading
screens. Nothing the player changed helped (the queue, Low latency audio, the record thread, the process priority).

## Cause

The game's music is mixed by FMOD inside XAudio2's processing thread, one 256-sample block per 5.3 ms frame, and the
SDK's audio worker waits for that pass before it hands the frame to the sound device. XAudio2 creates that thread with
`THREAD_PRIORITY_TIME_CRITICAL`, but the kernel receives it as a priority increment of 16, which the SDK mapped to
normal (and `ignore_thread_priorities`, on by default, ignores priorities anyway). So the worker, at a high priority,
waited each frame for a normal-priority thread that had to win its processor against the game's other threads.
Held to four efficiency cores at half their clock, the worker waited a median 9.7 ms per 5.3 ms frame (max 20 ms):
the sound came late frame after frame.

## Fix

A guest thread asking for `THREAD_PRIORITY_TIME_CRITICAL` gets it on the host, also while `ignore_thread_priorities`
is on. On the same hold the worker waits a median 3.3 ms (max 7.2), the thread wakes in 0.4 ms instead of 5, and no
`audio_keep_time` drop came in 75 s (6 before); the game's CPU use and frame rate are the same. On a full PC nothing
changes (the wait was already under 1 ms).

## Turning it off

`runtime.time_critical_threads = false` in `ghwor.toml`.
