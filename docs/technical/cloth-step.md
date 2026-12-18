# Hair and clothes above 60 FPS

**Symptom.** Above 60 FPS the characters' hair and clothes (the game's cloth) moved faster than real time: at 160
FPS more nervous than at 60, where they look natural.

**Cause.** Each cloth piece steps when its character's animation updates, and every step advances a fixed 1/30 s
(the constant at `0x820039F4` for the integration, `sub_825F5CB8`; 30.0 at `0x8200363C` as 1/dt for the forces,
`sub_825F60A0`). On the console the band members animate every other frame of 60: 30 steps a second, real time. At
160 FPS they animate every other frame of 160: a piece stepped every 12.3 ms and advanced 33.3 ms each time, 2.7
times too fast.

**Fix.** `src/cloth_step.cpp`, `hooks/cloth_step.toml`: each piece's step (the job `sub_82674D48`) gets the real time
since that piece's last step, at most 1/30 s (after a pause or a load) and at least 1/500 s, in f1 for the
integration and as 1/dt for the forces (a float of the job's thread). At 60 FPS that is the game's own 1/30 s. The log
says how often a piece steps: `[cloth] a piece steps every 12.33 ms ...` at 160 FPS, 31.7 ms at 60.

**Turn it off.** `ghwor_cloth_real_time = false` in `ghwor.toml`: the game's own fixed step.
