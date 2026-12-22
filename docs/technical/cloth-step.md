# Hair and clothes above 60 FPS

**Symptom.** Above 60 FPS the characters' hair and clothes (the game's cloth) moved faster than real time: at 160
FPS more nervous than at 60, where they look natural.

**Cause.** Each cloth piece steps when its character's animation updates, and every step advances a fixed 1/30 s
(the constant at `0x820039F4` for the integration, `sub_825F5CB8`; 30.0 at `0x8200363C` as 1/dt for the forces,
`sub_825F60A0`). On the console the band members animate every other frame of 60: 30 steps a second, real time. At
160 FPS they animate every other frame of 160: a piece stepped every 12.3 ms and advanced 33.3 ms each time, 2.7
times too fast. (With the venue at the full frame rate they now animate in [every frame](scene-every-frame.md).)

**Fix.** `src/cloth_step.cpp`, `hooks/cloth_step.toml`: each piece's step (the job `sub_82674D48`) gets the real time
since that piece's last step, at most 1/30 s (after a pause or a load) and at least 1/500 s, in f1 for the
integration and as 1/dt for the forces (a float of the job's thread). At 60 FPS that is the game's own 1/30 s. The log
says how often a piece steps: `[cloth] a piece steps every 12.33 ms ...` at 160 FPS, 31.7 ms at 60.

**Turn it off.** `ghwor_cloth_real_time = false` in `ghwor.toml`: the game's own fixed step.

## Hair that whips about at a clip's cut, or looks weightless

**Symptom.** When an animation clip started or ended, the hair stretched from the old pose to the new one and bounced.
The imported characters' hair also looked too light all the time, most of all Zakk Wylde's beard.

**Cause.**
- At a cut the character jumps to another pose, up to a metre away, from one step to the next. The game moves only the
  hair's pinned points there; the links then pulled the rest over in one step, and the pull became speed.
- The game keeps no speed for a strand, only the distance of its last step. Its steps are all 1/30 s. Here they differ, so
  a short step after a long one threw the hair on too fast.
- The imported characters' files have a gravity of -6, where most of WoR's own have -9.8, and nothing slows a swing down.
- Zakk's beard was not held at his chin: it hung by one 18 cm link from the back of his head.

**Fix.** `src/cloth_motion.h`, `src/cloth_step.cpp` (`GHWoRClothMotionHook`):
- at a cut the hair goes along with its pinned points, for every character;
- the last step's distances are made this step's;
- the imported characters' hair and clothes get 160 % of their files' weight, and their swings die out.

The launcher's importer pins a beard or a dreadlock where it touches the face (import the characters of GH World Tour
and GH Metallica again).

**Turn it off.** `ghwor_cloth_follows_cuts = false` in `ghwor.toml`. `ghwor_cloth_imported_weight` (percent, 160) and
`ghwor_cloth_imported_damping` (per second, 3.0) change how heavy the imported characters' hair is, with no new import.

**State.** Played in Crazy Train (2026-12-20), and simulated with the characters' own animations: the pull at a cut is 10
to 16 times slower.
