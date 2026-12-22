# macOS: the job workers on the efficiency cores

**Symptom.** On a MacBook Air (M5, no fan) a song at 60 FPS kept the chip at about 7.6 W, of which the game's three job
workers (the characters' skinning, mostly) were 1 W, and the main thread spent part of every frame in a loop, asking
whether they had finished.

**Cause.** macOS places a thread on the performance cores while they are free. The same work takes twice as long on an
efficiency core and about a fifth of the energy, and a frame at 60 FPS has the time. Only the background quality of
service keeps a thread off the performance cores; "utility" does not.

**Fix** (`src/thread_waits.cpp`, macOS only for the cores, outside Windows for the waits):

- The three workers run at the background quality of service (`ghwor_job_workers_efficiency`, on in macOS's defaults).
- When a thread has waited for them for 2 ms (`ghwor_job_workers_rescue_us`), the workers are taken to the performance
  cores, in the middle of a job too, until they run out of jobs. The log says so, at most every ten seconds:
  `[job workers] taken to the performance cores after a wait of ...`. Many of those lines mean a busy machine.
- A thread that waits for jobs blocks until one ends (hooks `0x82646E30`, `0x8245D328` and the existing `0x825510C4`)
  instead of looping. Windows' waits are as before.

**Status.** Measured on a MacBook Air M5 in the 13 venues, one run each before and after (the 3D scene also went from
1440 to 960 lines in the second): the chip 7.3 -> 6.8 W on average, each worker about 80 mW; late frames as before (41
against 31 of 39,000), no cut in the sound. With the efficiency cores filled by other programs the workers were rescued
hundreds of times in 48 s, with no more late frames than before the change. A player's test is to come.

**To turn it off:** `job_workers_efficiency = false` under `[ghwor]` in `ghwor.toml`, or
`--ghwor.job_workers_efficiency=false`.

The sound's threads stay on the performance cores: moving them saved about 0.26 W more, but the sound was cut for 5 to
144 ms at a time, in the middle of a song too.
