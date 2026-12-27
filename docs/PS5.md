# GHWoR Ultimate Edition on a jailbroken PS5

**Status (23 December 2026): build 21 runs on a PS5 Slim (firmware 13.42). Build 15 played two Clone Hero songs to the end.** Build 13 played a busy song (630 to 690 draws a frame) at 2560x1440: 6,000 frames at 60 Hz, none late. Build 14 adds a thread fix. The user confirmed the guitar in a song. The user also played an imported song in build 14, without a late frame.

Faults found on the console:

- Build 19 crashed at its start (a jump to address 0): `libSceMouse` is null until `sceSysmoduleLoadModule(0x00A9)`. The number comes from the table in the console's `libSceSysmodule.sprx`. Build 20 loads it first.
- Measured in build 20: `ch_51383f196de5fd25` takes 5.6 s from its song pak to its music (58 s in build 16), and a preview bank is read in 6 to 9 ms.
- Clone Hero songs took 25 to 58 s to load, and their previews began late (builds 15 and 16). The audio reader turns its file's buffer off, and the console's C library then seems to read a byte a call. Build 17 gives it a 64 KB buffer (`src/ps5/msvc_stdio.h`), keeps the frames decoded last, plays a song's own `preview.*` file (or all its stems) as the preview, and logs each bank's reading time. Tests: `ps5/tests/bank-reader-test.sh`, `preview-time-test.sh`. Measured with the bot on 27 December 2026,
two songs each: items in use grew by 3,763 and 2,205 with it off, by 148 and 10 with it on. A session of an hour is not
tested yet.
- Clone Hero songs never finished loading (builds 13 and 14): the converter writes `charts\<id>_song.pak.z` in `library.txt`, and the PS5 takes the backslash as part of the file name. Build 15 changes it to a slash when it reads the library. For build 14 the two `file=` lines on the T7 were corrected by hand (old file: `library.txt.bak-backslash-20261223`).
- Build 1 crashed at start-up. ReXGlue's allocator returned blocks that were not aligned to the 32 bytes clang assumes on the PS5.
- Build 2 ran too fast. The host clock counts nanoseconds, but its frequency came from `clock_getres`, which is 81 ns on the PS5: the guest clock ran 81 times too fast. Fixed in build 3.
- Build 13 could not create five threads. Each guest thread had a 16 MiB host stack, which the console holds whole, from the title's 1 GiB of flexible memory. Build 14 uses 4 MiB: 201 MiB of the pool stay free. `[profile] pools:` in klog shows it.

This is a private, unofficial port. It contains no game code and no game files. You supply them from your own copy.

## What is different from the Windows version

| Part | Windows | PS5 |
|---|---|---|
| Renderer | NativeXRenderer (DiligentCore) | ReXGlue's Xenos renderer on Vulkan (RADV, linked into the title). `src/ps5/native_x_renderer_stub.cpp` stands in for NativeXRenderer. |
| Launcher | RecompLauncher | None. Only its audio reader is built, for the player's own songs. |
| Thread waits | Win32 events and timers | ReXGlue's portable events (`src/thread_waits.cpp`) |
| Program | `.exe` | Title `PPSA99883`, linked by `ps5/link-title.sh` |

## Build

The build runs on x86-64 Linux. It needs:

- ReXGlue SDK, branch `ps5-ghwor`, beside this folder as `rexglue-sdk`.
- PS5_VulkanTemplate and its payload SDK, and PS5_Vulkan with its RADV driver built.
- LLVM 20 to compile and LLD 18 to link. LLD 20 imports the driver's 6,746 absent weak functions, and the PS5 converter then fails.
- The game files in `assets/` (`default.xex` with CRC32 `62201F03`).

`ps5/build.sh` builds the code generator, generates the game code, compiles everything and links the title. The title folder is `out/build/ps5/dist/PPSA99883`.

- `BUILD_JOBS` sets the number of parallel jobs (default 4).
- `REX_HOST_BUILD` names an existing host build of the SDK.

`contentVersion` in `ps5/sce_sys/param.json` must match `res/version.h` and `ps5/build-number.txt`. The link step stops if it does not.

## Files on the console

- `/app0/assets/`: the game files.
- `/app0/boot.txt`: each start-up step and any early crash.
- `/app0/ps5-env.txt`: optional settings (see `ps5-env.example.txt`).

- `/app0/userdata/`: saves, and the imported content (next section).
- `/app0/dlc/`, `/app0/songs/`: Xbox 360 packages and Clone Hero songs, read where they are.

## Imported content

The console has no launcher. `ps5/import/` builds the launcher's importers as a Linux and macOS program, `ghwor-import`,
that writes the same `userdata` folder. Copy the result into the title's folder, with the game closed.

1. `recomp_launcher` is a submodule, so its few changes are a patch: `git -C recomp_launcher apply ../ps5/import/recomp_launcher.patch`.
   Then `gh5-characters.patch` the same way (GXNovaLauncher's pull request 10: 22 more characters of Guitar Hero 5).
2. Build it: `ps5/import/build.sh <out>` (clang 19 or newer, in the container `CXX=clang++-20 CC=clang-20`). `compat/` replaces the
   few Windows functions that the importers call.
3. Convert each game: `ghwor-import game <id> <disc image> <assets> <out>`. The ids are `gh3`, `gha`, `ghwt`, `ghm`, `ghsh`,
   `ghvh`, `gh5` and `bh`. A folder of GHWT: Definitive Edition character mods is `ghwtde` (not tried).
4. Songs: `ghwor-import songs /app0/songs -- <out>`. The library keeps the full path of each audio file, so run it where
   the folder has the console's own path (a container with the songs mounted at `/app0/songs`).
5. Packages: `ghwor-import dlc /app0/dlc <assets> <out> /app0/dlc`, after the games. It writes `content_packages.txt` and
   the merged song index. World Tour's and Guitar Hero 5's packages work as well: the game names both as related titles.
6. Guitar Hero III's songs: the launcher's importer takes only that disc's characters. `ps5/import/gh3_disc.py <image> <files>`
   and `ps5/import/gh3_songs.py <files> <out> --ini <folders for genre, album, cover>` (needs ffmpeg) make song folders: the
   notes from the disc's charts, the sound decoded to WAV (9.2 GB). Then `ghwor-import songs`, and `ps5/import/merge_songs.py`
   adds them to the console's `library.txt`. `ghwor_game = gh3` in song.ini puts a song under its own "Guitar Hero III" in the
   song list. 73 songs and 2 co-op versions. Checked against the Clone Hero charts used before (rips of the same disc): 414,605 notes
   in 600 parts, all within 2 ms, 61 other frets, 21 other HOPOs.

Results on 22 December 2026 (seconds on a 2 CPU limit):

| Game | Characters | Stages | Highways | Songs | Time |
|---|---|---|---|---|---|
| Guitar Hero III | 75 | - | - | - | 30 s |
| Aerosmith | 154 | - | 4 | - | 112 s |
| World Tour | 9 | 17 | 16 | 86 | 140 s |
| Metallica | 16 | 10 | 28 | 49 | 78 s |
| Smash Hits | 1 | 8 | 23 | 48 | 32 s |
| Van Halen | 8 | 8 | 21 | 47 | 65 s |
| Guitar Hero 5 | 21 | 13 | - | 85 | 45 s |

Not possible or not done: Band Hero (no disc image at hand), songs of the Rock Band discs (their audio is encrypted), the
drum charts that the launcher makes with its AI, and the microphone.

Packages are read with `pread` on the PS5 (`src/filesystem/container.cpp` in the SDK). A mapped file there costs the time of
reading all of it: 14 packages of 3 GB took 12.7 s to list. `ps5/tests/package-reader-test.sh` compares both ways.

A song's pause, BACK (the guitar's D-pad left or right, a click of the DualSense's touch pad): the menu that picks an
imported highway. From build 21 the pause's card names both.

## Picture and shaders (build 13)

Drawn at 2560x1440, smoothed (FXAA), then enlarged to 4K with contrast adaptive sharpening. Shaders seen in earlier
starts are compiled before the game draws. Keep `userdata/cache` and `radv-shader-cache`: an empty cache has nothing to
prepare. A new object's shader compiles in the background, and the object shows a few frames later.

To turn a part off, add its line to `/app0/ps5-env.txt` and restart the game:

| Line | Effect |
|---|---|
| `REX_GPU_RESOLUTION_SCALE_X=1` and `REX_GPU_RESOLUTION_SCALE_Y=1` | Draws at 1280x720 |
| `REX_GPU_XENOS_SWAP_POST_EFFECT=none` | No edge smoothing |
| `REX_GPU_XENOS_PRESENT_SHARPNESS=0` | No sharpening |
| `REX_GPU_VULKAN_ASYNC_NO_WAIT=false` | Waits for each new shader |

## Easier levels made for charts that lack them (build 43, installed 2026-12-24)

Many Clone Hero charts have only Expert, and the converter copied it to the other levels. `easier_levels.h` (in the
launcher's patch) now makes a missing level from the next harder one, for guitar, bass and drums. An author's own level
is never changed.

| Level | Notes at least | Frets | Chords |
|---|---|---|---|
| Hard | 160 ms apart | all five and the open note | two notes |
| Medium | 300 ms apart | the first four | two notes |
| Easy | 560 ms apart | the first three | none |

The notes on the strong beats and the long ones stay first. Hammer-ons stay on Hard only. Star power without a note left
is dropped. `ps5/tests/easier-levels-test.sh <notes.chart>...` checks this and prints the levels beside the author's own:
"Unshaken" has 448 Medium and 213 Easy notes by its author, 401 and 219 made. Played on the console: "Dirty Diana" on
Medium, 299 of 321 notes hit. The converter's version stays 13, so songs
converted before are not converted again. Six of the user's songs were converted again on the Mac
(`content/b043-easier-levels` beside the builds, with the files from before).

`ps5/import/build.sh` with an older launcher fails at `game.h` (`HighwayScene`), as its tree has old launcher files. On the Mac it builds.

## 120 frames a second, tested on build 42 (24 December 2026)

`REX_GHWOR_FRAME_RATE=120` in `/app0/ps5-env.txt` sets it, without a new build. The blank then follows each refresh.

| Drawn at | Song and stage | Frames a second | Late frames |
|---|---|---|---|
| 2560x1440 | 956A87F6 on 08B048F7 (imported) | 78 to 92 | 33.5 % of 18,000 |
| 1280x720 | C49445C2 on 629B86F2 (imported) | 103 to 106 | 14.8 % of 9,000 |

The scenes differ, so the two do not compare exactly. The resolution counts for much, and is probably not the only limit.
The user saw no difference from 60 in the first run. The default stays 60.

## Which part makes a frame late (build 44, installed 2026-12-25)

`[parts]` in the game's log, after each `[frames]` line of a song: the average and the longest work of each part, for the
frames in time and for the late ones, and in how many frames a part alone took longer than a frame may.

- `main`: the main thread's processor time (from build 45). The jobs that other threads do for it are not in it.
- `render`: the render thread's processor time.
- `translate`: the renderer's thread, its time less its waits (the game's commands, the graphics chip, the TV).
- `graphics`: the graphics chip, from two timestamps a submission. The presenter's own pass (the sharpening) is not in it.
  A tick's length is measured against the processor's clock, so the first two seconds have no value.

The parts work on different frames at the same time, so a part's time for a frame is its longest from a frame before to
two after. "no part alone too long" in the late frames: these are the ones that a second frame in flight could help. The
game itself allows one (`sub_825840F0` waits for the swap counter), the renderer three.

The code: `rexglue-sdk/include/rex/frame_parts.h`, `src/framerate.cpp` and the SDK's Vulkan command
processor. Test: `ps5/tests/frame-parts-test.sh`. Off: `REX_GPU_XENOS_TIME_FRAME_PARTS=false` in `/app0/ps5-env.txt` (not
tried on the console).

First songs measured, 25 December 2026, log `ghwor_052.log` (averages in ms, a frame may take 16.7):

| Song | Stage | Late frames | render | translate | graphics (longest) |
|---|---|---|---|---|---|
| "Burn" | F3314E55 Rush - 2112 | 0 of 21,991 | 4.0 | 7.3 | 7.1 (8.6) |
| "A-Punk" | B866B9A7 The Stage of Kings | 1 of 8,523 | 3.4 | 8.3 | 7.1 (9.1) |
| "Ain't Got Nothin'" | 7787338E (imported) | 0 of 8,254 | 3.9 | 8.4 | 14.5 (17.3) |

- The graphics chip works twice as long on that imported stage, and was over 16.7 ms in 90 windows of frames.
- The one late frame: the renderer's thread took 28.2 ms. Why is not known.
- **`main` is wrong in build 44:** 16.6 to 17.6 ms, about the whole frame, with no frame late. The main thread waits
  somewhere that the two wait hooks do not see. Builds 14 and 18 measured 13 to 24 % of a core for it (2 to 4 ms a frame).
  So "no part alone too long" is wrong too. Build 45 (installed on 25 December 2026)
  uses its processor time, as for `render`.
- The stages known as slow (EE2AA4B7, 6A52338F) are not measured yet.

Build 45, the same day, log `ghwor_053.log` (`main` is right now, about 5 ms). The log does not
name the stages. The first song's was an imported one (World Tour's bloom), the second's is not known:

| Song | Frames | Late | main | render | translate | graphics (longest) | Late with graphics too long |
|---|---|---|---|---|---|---|---|
| "Cowboys From Hell (Live)" | in time | | 5.1 | 3.5 | 7.3 | 15.5 (18.3) | |
| | late | 24 of 13,811 | 5.4 | 8.6 | 8.9 | 17.3 (18.0) | 21 of 24 |
| "Savor The Kill" | in time | | 5.1 | 3.6 | 7.1 | 15.9 (18.3) | |
| | late | 14 of 10,668 | 5.7 | 8.6 | 7.6 | 16.5 (17.8) | 12 of 14 |

- **The graphics chip is the limit**: too long in 33 of the 38 late frames, no other part in any. No single part in 5.
- A graphics time over 16.7 ms does not always make a frame late: the renderer keeps up to three frames.
- A second frame in flight in the game would not lower the graphics chip's work. Next: which passes of these stages cost it.

## Which drawing steps cost the graphics chip its time (build 46, installed 2026-12-25)

- `[steps]` in the game's log at a song's end: the time of a frame by kind (draw, resolve, target transfer, texture load,
  upload, finish), then the 24 longest steps. A draw step is a pixel shader with its target's size, samples, number of
  textures, blending and depth writes.
- One frame in 60 is timed, while a song plays. A timestamp stands at each change of step: a step's time runs from the end
  of all work before it to the end of its own.
- `[stage]` names the song and its stage at each start, also from the game's own list.
- The code: `rexglue-sdk/include/rex/frame_steps.h`, `MarkStep` in the SDK's Vulkan command processor. Test:
  `ps5/tests/frame-steps-test.sh`. The setting that turns `[parts]` off turns this off too.
- Not in it: the presenter's own pass (the sharpening).

First songs measured, 25 December 2026, log `ghwor_054.log` (Mac copy `console-logs/b046-game.log`), 60 FPS, 2560x1440.
Average ms of a sampled frame:

| Stage (imported) | Late frames | All steps | texture load | target transfer | draw | resolve | upload |
|---|---|---|---|---|---|---|---|
| DE9F55F8 | 112 of 6,057 | 11.82 | 7.36 | 1.43 | 2.13 | 0.67 | 0.23 |
| 0916724F | 0 of 1,943 | 8.07 | 4.28 | 1.29 | 1.82 | 0.52 | 0.16 |
| 0916724F | 13 of 7,843 | 10.20 | 5.26 | 1.85 | 2.24 | 0.64 | 0.21 |

- **Texture loads take 52 to 62 % of the timed work**, the draws about 20 %. Which textures, and why, is not known. An
  idea, not checked: what the game draws and then reads as a texture is copied into the scaled resolve buffer and loaded
  from there by a compute shader, at four times the pixels.
- A step also holds the barriers and image transitions after it, up to the next mark, so "texture load" may be more than
  the load shaders. `finish` never appeared: the swap's own draw is not marked, or it takes another way.
- `[parts]` gives more for the graphics chip than `[steps]`: it takes the longest of four frames, this the average.
- A target's height (4096 to 16384) is the framebuffer's limit, not what is drawn.
- `[stage]` gives the song as 00000000: `current_song` is not where it is read from. The stage is right.

### The swap apart, and both halves of the scene (build A1 = build 47)

Codex's review of 25 December 2026 found two faults in the numbers above. The source agrees with both:

- **The swap's gamma and FXAA passes had no mark.** Their time went to the label before them. `IssueSwap` asks for its
  source image just before (`RequestSwapTexture`, which can load it), so that label is probably "texture load". How much
  it is, is not known. The table above gives texture loads too much by that amount.
- **One frame in 60 is always the same parity.** The game draws its 3D scene in two halves, one a frame
  (`src/split_render.cpp`), so all samples of a song probably show the same half.

Also seen: the last song of `ghwor_054.log` ran 240 s, about 14,400 frames. `[steps]` has 240 samples, which fits.
`[frames]` and `[parts]` counted only 7,843. The cause is below.

`REX_GPU_XENOS_TRACE_SWAP=true` in `/app0/ps5-env.txt` (default false, read at the game's start, needs
`time_frame_parts`): one frame in 61, and marks of their own for gamma, FXAA, the fallback draw, transitions and the
swap's tail. The song's `[steps]` get lines that begin with `swap trace`: valid samples by parity, faults, the old and the
corrected texture load, the unmarked time, and the three longest frames. A frame with a lost mark or a failed read is
counted as a fault, never as zero. "Even" and "odd" are the renderer's frame numbers: which half of the scene each is,
is not known (A2).

The old grouping is made again from the same intervals, so "old and split sums differ" is 0 by construction. It finds a
mistake in the sums, not a cost of the measurement. Only off/on/off on the console shows that cost.

Tests: `ps5/tests/frame-steps-test.sh`, `ps5/tests/frame-parts-test.sh`. Build 47 (eboot CRC32 1306271630) is on the console
since 25 December 2026 and starts normally with the trace on (60 FPS, log `ghwor_055.log`).

First results, 25 December 2026, 60 FPS, 2560x1440, trace on, three plays, all on imported stage E8CF2347 (Mac copy
`console-logs/b047-game.log`). Mean ms of a sampled frame:

| Play, frames counted | Parity | Samples | Total | texture load old | corrected | swap in it | gamma | FXAA |
|---|---|---|---|---|---|---|---|---|
| 08:38, 13,093 (11 late) | even | 139 | 11.268 | 5.928 | 5.631 | 0.297 | 0.127 | 0.168 |
| | odd | 140 | 10.822 | 5.572 | 5.281 | 0.291 | 0.127 | 0.162 |
| 08:47, 3,877 (3 late) | even | 32 | 8.736 | 4.032 | 3.755 | 0.277 | 0.123 | 0.152 |
| | odd | 32 | 13.622 | 7.652 | 7.353 | 0.299 | 0.138 | 0.155 |
| 08:48, 14,338 (12 late) | even | 191 | 8.879 | 4.087 | 3.804 | 0.283 | 0.124 | 0.155 |
| | odd | 190 | 13.990 | 7.829 | 7.537 | 0.291 | 0.127 | 0.159 |

- No sample was lost: 0 failed reads, 0 lost marks, 0 skipped, 0.002-0.003 ms unmarked.
- **The swap in the old label is small:** 0.28-0.30 ms, about 5 % of it. Texture loads are still about half of the time.
- **The parity matters much more:** in two plays the odd frames cost 57 % more than the even ones, and nearly all of that
  is not the swap. So one frame in 60 can give a number for one half only. In the first play the two are nearly equal.
  A change of which half is odd during the play would do that. Not checked (A2).
- **Both halves are over 8.34 ms**, before the presenter's own pass. Without any texture load the dear one would have
  about 6.4 ms.
- **Fault in `[steps]`, build 46 too:** it samples until the song unloads, so pauses and the time after the play count.
  `[frames]` and `[parts]` stop. That explains 7,843 frames against 240 samples above, and 14,338 against 381 here
  (paused until 08:53:32). Only the play at 08:47 is free of it (64 samples, 3,877 frames).

**120 FPS**, 2560x1440, trace on, "Children Of The Grave" (3E44B0BD) on imported stage DE9F55F8, no pause (log
`ghwor_056.log`, Mac copy `console-logs/b047-120-game.log`): 19,343 frames in 280 s, about 69 a second. 5,102 took two
blanks and 3,795 three or more: 45.996 % late. The TV got 62 to 78 pictures a second, held for one, two or three refreshes.

- Longest of four frames, mean, frames in time / late: main 5.4 / 5.6 ms, render 8.7 / 8.8, translate 16.0 / 18.6, graphics
  14.5 / 17.5. Only 349 of 8,896 late frames had no part over 8.3 ms.
- 322 samples, 161 of each parity, none lost. Mean 10.50 ms: texture load 6.04 (corrected: even 5.330, odd 6.265), draw 2.15,
  target transfer 1.41, resolve 0.67. The whole swap is about 0.28 ms. The longest sample: 22.110 ms, 14.102 of it loads.
- So the graphics chip is over 8.34 ms on average, but its 10.5 ms do not explain a frame every 14.5 ms alone. The renderer's
  thread is a second suspect. Its number is time on the clock less the known waits, so it can hold waits nobody
  marked (`vkQueuePresentKHR` and the submits have no mark). What it is made of is not known.

**120 FPS at 1280x720**, trace on, "Until The End" (0817D9FD) on imported stage 5BB2A563, no pause (log `ghwor_057.log`, Mac
copy `console-logs/b047-120-720p-game.log`). Another song and stage than the run before, so not an exact comparison.
24,510 frames in 252 s, about 97 a second: 5,602 took two blanks, none three: 22.856 % late.

- Longest of four frames, mean, in time / late: main 4.6 / 4.6 ms, render 8.3 / 8.7, translate 5.5 / 6.0, graphics 2.7 / 3.7
  (never over 7.1). Render was over 8.3 ms in 2,629 of 5,601 late frames, and in 2,959 no part was.
- 404 samples, 202 of each parity, none lost. Mean 2.34 ms: draw 1.00, texture load 0.72, target transfer 0.34. Both
  parities are nearly equal. The swap in the load label is 0.05 ms.
- **The graphics chip was not the limit here, and nearly one frame in four was still late.** What is left is the
  processor side: the game's render thread, and the waits between the threads (one frame of the game in flight).
- Render's processor time was 3.4 to 5.0 ms a frame at 60 FPS on other stages. Why it is 8.3 ms and more at 120 is not known. The waits
  in `src/thread_waits.cpp` spin for 0.1 ms and then sleep, so they do not seem to explain it.

Not done: off/on/off for the trace's own cost, the same song at both resolutions, a built-in stage.

### Where each thread spends a frame (build A2 = build 48)

Question: why do frames miss 8.34 ms at 1280x720, where the graphics chip has time to spare? `[parts]` cannot tell: its
render value is all of the thread's processor time, with the checks of its waits in it.

`REX_GPU_XENOS_TRACE_FRAMES=true` in `/app0/ps5-env.txt` (default false, read at the game's start, needs
`time_frame_parts`). `rexglue-sdk/include/rex/frame_trace.h` records each frame of the game's main thread, its render
thread and the renderer: time on the clock, work, and each wait by name. At the song's end the log gets `[trace]` lines:

- in time and late frames apart, plain means by frame (not the longest of four, as in `[parts]`);
- for the late ones, whether the render thread was ready before the blank, and its longest part;
- the two halves of the scene, by the game's own number for them (0x829BBABC, the render thread's copy);
- the 7 frames before the song's first late one (from frame 600), it, and the 4 after.

The render thread's waits: `gpu` (the D3D library's fences, sub_822D5D60), `swap` (0x8298C1F0), `blank` (0x8298C1E0),
`kernel`, `lock`, `sleep`. "Other" is time off the processor in a place without a name, or taken by another thread. A wait
under 0.05 ms counts its checks as work. The three threads' frames stand side by side as each one's last: they can be one
off, and the log counts how often a number did not go up by one.

**Pause fault fixed, with all switches off too:** `[steps]` now samples only while a song is played. Averages from build 47
and before can hold pauses.

**Result, 25 December 2026** (build 48, 120 FPS, 1280x720, "Across 5 Oceans" `51080BC6`, stage 7787338E, log
`ghwor_058.log`; 12,255 frames = 128.7 s of the song's 203 s, the highway was not running in the rest):

- 25.9 % of the frames took two blanks, about 95 frames a second.
- **The game itself updates only about 62 times a second.** The main thread's round lasts 16.2 ms: 4.4 ms of work and
  11.1 ms off the processor in a place without a name. Its frame number did not go up in 4,263 of 12,255 frames (35 %).
  The song clock's updates, a separate count, agree: 60.9 a second in build 47's song at 1280x720, 56.6 at 2560x1440,
  60 at 60 FPS (game's own demo songs at 120: 72 to 75).
- The render thread has two kinds of frame: about 8.2 ms of work with a new update and about 1.6 ms without one. The
  1.6 ms frames are probably the last update drawn again. Seen in the 3 of the 12 printed frames, and the shares fit:
  0.65 x 8.2 + 0.35 x 1.6 = 5.9 ms, the measured mean. Not proven that such a picture equals the one before.
- The render thread's 8 ms are work, not checks of its waits (0.04 ms). The idea in `thread_waits.cpp`'s old note does
  not hold here: its wait for the graphics chip is 0.00 ms.
- Its wait for the swap (3.1 ms in frames in time) while the renderer waits for commands (5.9 to 7.3 ms): the two
  threads partly take turns instead of working at the same time.

**Fault in the trace:** "ready in time" compares with a frame that begins at a blank. A frame after a long swap wait begins
later, so "300 not ready, 2876 ready in time" says nothing. The label of the scene's half does not alternate as expected
either. Do not use these two lines.

**The main thread's wait, found with build 50 (25 December 2026):** the controller. Each read of a pad by the game
(XamInputGetState, XamInputGetKeystrokeEx) ended in `SDL3InputDriver::State::Pump`, which gave `SDL_PumpEvents` to the UI
thread and waited until it had run, several times a frame. At the title screen (log `ghwor_060.log`) 56 % of the main
thread's samples stood in those calls (return addresses 826C3564, 823D0320, 823CF99C), 4.7 of 8.3 ms, near the 5.7 ms
without a name in `[trace]`. In a song it is not measured with `[places]` yet: that the 11 ms are the same is likely, not
proven.

Build 51 (eboot CRC32 3441448326, on the console since 25 December 2026, 15:43): `Pump` returns at once while the poll thread
runs (`hid.sdl.poll_rate_hz`, 1000 by default). That thread reads the controllers itself and the UI thread's own loop pumps
the other events.

**Result of build 51** ("Until The End" `0817D9FD`, 120 FPS, 1280x720, the whole song, log `ghwor_061.log`):

| | build 47, same song | build 51 |
|---|---|---|
| Frames | 24,510, 22.856 % late | 30,894, **0 late** |
| Song clock's updates a second | 60.9 | 119.9 |
| Main thread, time without a name | not measured (11 ms in another song, build 48) | 0.02 ms |
| Render thread, processor time | 8.3 ms | 2.5 ms |

The stage was another one (Metallic Lab 033F4D5B, before 5BB2A563), so the render thread's and the graphics chip's times do
not compare directly. The updates a second and the wait that is gone do not depend on it.

**120 FPS at 2560x1440, build 51** (log `ghwor_062.log`, traces on, two whole songs):

| Song, stage | Frames | Late | Graphics chip | Renderer thread |
|---|---|---|---|---|
| "Until The End", CBGB's F78350B7 | 30,886 | 9 | 6.5 ms (longest 7.6) | 6.5 ms (longest 13.6) |
| `B35727BD`, imported 35FC3023 | 23,406 | 0 | 4.8 ms (longest 5.6) | 5.1 ms (longest 12.7) |

The game updates 119.8 and 119.9 times a second. All 9 late frames waited for the renderer thread, not for the graphics
chip. (These two columns are the longest of four frames in a row, as all of `[parts]`.) The stage of build 47's slow run at
this size ("Children Of The Grave", DE9F55F8: graphics chip 14.5 to 17.5 ms) was not among them: it may still be too slow.
The player on 1280x720: "that felt really smooth".
**Stutters on Razorback Forest** (CA07E598, song `638FF1F6`, 2560x1440, log `ghwor_063.log`): the player saw them when the
camera moved back and showed the audience at a distance. 455 of 40,056 frames late (1.1 %), in groups. In all 455 the
renderer thread was over 8.3 ms (mean 10.8, longest 13.1). The graphics chip stayed under (mean 7.4, longest 8.1), as did
the main thread (4.4) and the render thread (3.2). A smaller picture would not help the renderer thread much. That the wide
shots of the audience are these groups is the player's word: the log does not hold the camera.

**The renderer thread's steps** (`rex/translate_trace.h`, `gpu.xenos.trace_translate`, off by default, in `ps5-env.txt`
`REX_GPU_XENOS_TRACE_TRANSLATE=true`): in build 52 (eboot CRC32 2536014520), on the console since 25 December 2026, 16:15. It starts cleanly and writes its lines. Each moment of the
thread counts for one step: packets, draw, primitives, textures, targets, pipeline, state, bindings, vertices, upload,
resolve, swap, record, submit, present. Every 3,600 frames (30 s at 120) it writes four `[translate]` lines: the frames
counted, the means of the frames in time, those of the frames over one vertical blank, and the longest frame, with draws,
indices, pipeline changes, resolves, submits and uploaded bytes. It reads the clock about ten times a draw, so its own cost
has to be measured (compare `[parts]` with it on and off). It works without the other traces.
Test: `ps5/tests/translate-trace-test.sh`.

**First song with it** (`7DAF2431`, Razorback Forest, 120 FPS, 2560x1440, log `ghwor_064.log`): 788 of 17,652 frames late
(4.5 %), in 786 of them the renderer thread was over 8.3 ms. The song before on this stage, without the measurement, had 1.1 %:
another song, so the measurement's own cost is still not known.

| Mean a frame, 10,800 frames in the song | In time (8,857) | Over 8.34 ms (1,943) |
|---|---|---|
| Work | 5.5 ms | 10.0 ms |
| `vkQueueSubmit` | 0.4 ms | 2.3 ms (5.8 to 7.5 in each half minute's longest frame) |
| Upload | 1.3 ms | 2.0 ms |
| Command buffers recorded | 0.9 ms | 1.4 ms |
| Draws | 573 | 772 |

Two causes add up: about a third more draws, which make every step longer, and a submit that sometimes blocks. In the
menus `vkQueueSubmit` takes longer still (longest frames 20 ms). Where in it: RADV's own line in the kernel log
(`radv/ps5 submissions`, every 10 s) gave for builds 13 to 18, for each submission, 0.32 ms in `sceAgcDriverSubmitDcb`,
under 0.01 ms for ring space, copy and flush together, and 0.87 ms in `sceAgcSuspendPoint` on the driver's own thread. So
the time is likely in the console's submit call. Not known: why it blocks (the suspend point on the other thread, or the graphics
chip still busy), and the figures for build 52 (the kernel log was not reachable).
**The submit thread** (`src/ps5/ps5_submit.cpp`, `src/ps5/submit_queue.h`), written on 25 December 2026, in build 53
(eboot CRC32 1955293910, on the console since 25 December 2026,
16:48). It starts cleanly. First song: 0.030 % late, see below. The linker sends the driver's `sceAgcDriverSubmitDcb` and `sceAgcSuspendPoint` to the title (`--wrap`), so the driver
stays as it is. The submissions go through a queue of 64 in their order. A suspend point waits for all submissions before it. An
error reaches the next submission, and the driver loses the device as before. Fences and pictures do not depend on it: the driver
waits for the marker the graphics chip writes, and flips a picture after its fence. Off: `GHWOR_SUBMIT_THREAD=false` in
`ps5-env.txt`. Both ways it writes a `[submit]` line about every 30 s: the call's mean and longest time, how many took over
1 ms, and how many of those began in a suspend point, which tells whether the two calls block each other.
In the first minute (start and menus, log `ghwor_065.log`)
1,410 of 18,417 submissions took over 1 ms (longest 2.48), and **all 1,410 began while a suspend point ran**. So the two calls
very likely block each other. The queue was never full, and the renderer's own submit step was 0.04 ms a frame.
Test: `ps5/tests/submit-queue-test.sh` (also with the check for data races).

**First song with build 53** (25 December 2026, 18:28 to 18:32, log `ghwor_065.log`, 120 FPS, 2560x1440, Razorback Forest `CA07E598`,
song `3E44B0BD`, another song than build 52's `7DAF2431`): **10 of 33,791 frames late (0.030 %)**, against 788 of 17,652 (4.464 %)
with build 52. No frame took three refreshes. Whole half minutes inside the song only:

| | Build 52, in time | Build 52, over 8.34 ms | Build 53, in time | Build 53, over 8.34 ms |
|---|---:|---:|---:|---:|
| Frames | 11,718 | 2,682 (18.6 %) | 26,907 | 1,893 (6.6 %) |
| Work | 5.69 ms | 9.94 ms | 5.48 ms | 8.78 ms |
| Submit | 0.50 ms | 2.26 ms | 0.08 ms | 0.09 ms |
| Upload | 1.28 ms | 1.97 ms | 1.29 ms | 1.95 ms |
| Record | 0.89 ms | 1.36 ms | 0.95 ms | 1.36 ms |
| Vertices | 0.43 ms | 0.75 ms | 0.52 ms | 1.47 ms |

The renderer did not begin to wait elsewhere: its waits in the slow frames are 0.01 ms. In the song
21,404 of 105,010 submissions took over 1 ms (longest 7.16 ms), all of them begun while a suspend point ran; the queue was full 0 times.
All 10 late frames had the translate thread over the limit (mean 9.3 ms). What is left there is upload, vertices and record.
The songs differ, so the late frames are not a strict like-for-like comparison. The submit step is.

Since 25 December 2026, 16:00, the console's `ps5-env.txt` holds `REX_GHWOR_FRAME_RATE=120` only: 120 FPS, 2560x1440, traces
off. The player: "pretty happy with this build".
The player on the guitar with build 51: whammy, star power and note timing "all felt good".
Still to check: a controller connected and removed while the game runs, and the on-screen keyboard.

Build 50's caller chains hold one address only: the stack's top was read 1,344 bytes (the hooks' red zone) too low.
Corrected in build 51. "Without a new one" also counts frames whose update came a moment late (1,015 of 7,200 at the title at
119.7 updates a second): use the updates a second.

**Addition in build 49 (eboot CRC32 1770429910, starts cleanly, no song measured yet), same setting:**

- `[places]` lines (`src/thread_places.h`): while a song is played, a thread reads once a millisecond where the main and the
  render thread are: the return address in the thread's context and its callers' on the game's stack, six at most. The
  log gets each thread's most frequent places as addresses of the game. They also show where a thread stands while it
  waits, whatever for. A few places with most of the samples: a wait there. Samples spread over the thread's working
  code: the thread is held up by others. A single sample can be wrong (the reads race with the thread).
- `[trace]` counts the main thread's frames and splits the render thread's by "with a new one" and "without", in place of
  the scene's halves. The late line says "longer than 8.34 ms themselves" and "shorter but begun after a blank".
- Build 50: the same two summaries "outside a song" (the menus, the game's own songs), each 7,200 frames.

Limits: calls to functions the compiler of the game built in have no address, the samples do not say if a thread is on a
core, and the looking thread itself takes a little time. Test: `ps5/tests/thread-places-test.sh`.

Not in A2: which half of the scene a sampled graphics frame is, the display counters of Codex's plan, and the song's id in
`[stage]`. Tests: `ps5/tests/frame-trace-test.sh`. Build 48
(eboot CRC32 978152735) is on the console and starts cleanly with the trace on (log `ghwor_058.log`). Not done: a measured song, and the cost of the
trace itself.

## Frames in step with the TV (build 37)

Small stutters were reported on 24 December 2026 (build 36). The game was late for its own vertical blank on only 6 of
19,074 frames. Up to build 36 that blank ran on a timer at 59.94 Hz that did not know the TV: the two drift apart, and a
frame can stay on the TV for one or three refreshes of 119.88 Hz instead of two. The log did not count this.

- The blank now waits for the TV (`sceVideoOutWaitVblank`): every second refresh at 119.88 Hz, each one at 59.94 Hz. A
  late thread counts the refreshes by the time, so the blank stays on the same half.
- The driver shows each frame for at least two refreshes (`wsi_videoout_set_flip_rate(1)`).
- The display's handle comes from the driver's own call (`--wrap=sceVideoOutOpen`, `src/ps5/ps5_video_out.cpp`). The rest
  is in the SDK: `src/gpu/xenos/display_vblank.cpp` and `display_refreshes.h`.
- `[display] 30 s:` in the game's log says for how many refreshes the frames stayed on the TV.
- A simulation (0.8 ms of jitter): 7 to 13 % uneven frames with the timer, 0.01 % or less now.
- On the console, the first 30 s with the loading and no song: a refresh every 8.344 ms, 1,783 frames, 1,764 of them for
  two refreshes, none for one, 2 for three, 17 for four or more. No song measured yet.
- Not solved by this: a song of build 36 on an imported stage (18:24, stage EE2AA4B7) where the game itself was late on 417
  of 14,149 frames (2.9 %). The cause is not known.
- Songs measured on build 37: three plays on stages 515A974A and 00D1E721, 6 of about 32,400 frames uneven. One on stage
  6A52338F: the game itself late on 162 of 14,736 frames (1.1 %), and 206 of 14,259 frames uneven on the TV (1.4 %).
- Off: `REX_GPU_VBLANK_FOLLOWS_DISPLAY=false` in `/app0/ps5-env.txt`.

## Guitar: CRKD Gibson Les Paul

Plug in the wireless adapter, set the guitar to **PC** and the dial to **9 (KEYJAM)**. The guitar is then a USB
keyboard, which `src/ps5/ps5_keyboard.cpp` reads through `libSceKeyboard`. The keys are set in `src/startup.cpp`.

| Control | Key it sends | In the game |
|---|---|---|
| Frets | 1 to 5 | Green, red, yellow, blue, orange |
| Strum bar | Up and Down arrow (set in the CRKD CTRL app, the default is Shift and Ctrl) | Strum, up and down in the menus |
| Whammy bar | / | Whammy, on or off |
| Tilt, CTRL button, D-pad up | Page Down | Star Power in a song. Build 16 also made it Back in the menus: a tilt in a song's pause then opened the highway's menu, so build 18 does not |
| D-pad left and right | Space | Star Power in a song, Back in the menus |
| Knob pressed in | A left mouse click (KEYJAM is a keyboard and a mouse) | Start, from build 20 (paused a song on the console, 23 December) |
| Not known | Escape | Start |
| D-pad down | B | Start |
| Knob left and right | Left and Right arrow | Left and right in the menus (build 7, not tested yet) |

The search's on-screen keyboard (build 16, not tested yet): the strum bar and the knob move, green types, red cancels,
yellow is a space, blue erases, orange moves the caret back, Star Power is the shift, the knob pressed in accepts. Before
build 16 it ignored the guitar, and the knob (Escape) cancelled it. Each key pressed is in the game's log as
`[guitar keys]`. The guitar also sends R, M, E, L and Return from controls that are not known yet. Tilt, CTRL and D-pad up send one key, so
the game cannot tell them apart: other keys can be set in the CRKD CTRL app.

## Not known or not done yet

- Picture quality, note timing through a full song, and saves are not confirmed on a console.
- The controller layer reports every pad as a DualSense: only a guitar that plays as a USB keyboard works.
- NativeXRenderer and online play are not ported.

## Licences

The PS5 files that come from re:Blue keep their BSD-3-Clause notice (`ps5/licenses/`). The PS5 toolkits are GPL-3.0.

## A PS5's buttons and words

`ps5/ui/ps5_ui.py <data/compressed> <out>` makes changed copies of three packs and of `compress.toc.xen` (build 21):

- `ui_shared`: the button font `buttons_x360.fnt`, which every prompt of the game draws from. A prompt names a use (`\\m0` green, `\\ma` back) and
  `scripts/guitar/metachars.qb` gives its glyph for a pad, a guitar or drums. From build 22 the pad's glyph and the guitar's are one picture with
  both controls: a symbol and its fret, L1 and orange, OPTIONS and KNOB, TOUCH PAD and D-PAD, the D-pad and the strum bar. KNOB and D-PAD are the
  CRKD Les Paul's on dial 9. (Build 21 had them the wrong way round: `o` and `p` are the pad's BACK and START, `9` and `a` the guitar's.)
- `qs`: 104 English texts ("Xbox LIVE", "Xbox 360 Headset", "gamer profile", "achievements"). The other languages are as on the disc.
- `tutorial_vocals`: the three pictures of an Xbox 360 controller.

The drawings are ours (`ps5/ui/art.py`). The packs hold the game's data and are not in git. The originals are in
`content/ui-original` of the staged builds. Pack facts: a chunk's "next size" and the pack's length are rounded up to 2048; the table's size
is that length plus 128 a chunk. The table has no checksum of a pack.
The runtime's own menus use the same names (`rexglue-sdk/src/ui/overlay/pad_symbol.h`); a disc there has the fret's color.

The boot's intro movie is off on a PS5 from build 22 (`ghwor.skip_intro`), and the logos end when the game has loaded. From build 70
the logo video is not played either: `create_loading_screen` is patched to show the still loading picture
(`ingame_loading`) for `logo_intro`. With `ghwor.skip_intro` off, both videos play as on the console.

## The phone page

`ghwor.phone_page` (on for a PS5, off elsewhere) serves a page for a phone on the home network, on port 8085
(`ghwor.phone_page_port`), while the game runs. Build 24: search the songs, see the one playing, start one
(started from a phone on 23 December). Build 25: the launcher's look, filters, playlists and the live queue.

- `ps5/phone/`: the page (`index.html`), its fonts and, not in this repository, a picture
  `art.jpg` for the top (without it the page shows its colours only). `ps5/build.sh` copies the folder into the title folder. A change of the page needs no new eboot, only a restart.
- `src/phone_server.cpp`: the web server. It knows nothing of the game, so it runs on a Mac for tests. A PS5 title may bind and
  listen, but `fcntl` answers "Permission denied" (build 23 had no page for that reason), so no socket is made non-blocking: one
  thread waits in `accept`, one answers with `MSG_DONTWAIT`. Plain HTTP, so the PIN is readable on the network: for a home
  network only.
- `src/web_settings.cpp`: Customize, Controls and Settings. A chosen list of the registry's settings, each checked and saved to
  `ghwor_options.toml` as the in-game menu does. The page has their names. The highway changes at once, most others at the
  next start.
- `src/song_manager.cpp`: the Songs page (DLC until build 28): one table of every song, sorted by any heading, with the lists on
  the left. Its playlists are in `userdata/clonehero/phone-playlists.txt`, a line each (name, tab, the songs' checksums), the
  version before beside it as `.bak`. The phone itself asks Chorus Encore (`https://api.enchor.us/v1/search`, open to any
  page). The PS5 downloads the chart (`http://files.enchor.us/<md5>.sng`, plain HTTP: no TLS library here; no other host is ever
  asked) to `/app0/songs/Downloads/`, or takes a `.sng` file that the phone sends. Between songs, the launcher's importer
  converts it (`src/song_import.h`, a library of its own in `CMakeLists.txt`). Since build 28 it converts only the songs that
  the page added: the importer compares dates and paths, which differ for songs converted on a PC. The first change copies
  `library.txt` to `library.txt.bak-before-phone`. In build 28 no download was converted on the console: the importer's search
  did not see the new file. A title may not call `lstat` (error 1, EPERM, in build 29's log), while `stat` and folder lists
  work. Build 29 hands the files to the importer itself (`CloneHeroScan::files`) and logs what `stat`, `lstat` and the
  folder's list answer. The game reads its library only at its start, so a
  new song shows after the next one. A song taken out is moved to `/app0/songs-removed/` at the next start, never deleted.
- `src/phone_page.cpp`: the game's side. The PIN is random, in `phone-pin.txt` in the user data. Deleting the file changes it.
  Five wrong PINs lock the page for a minute, for every phone. The log never has the PIN.
- The filters are the fields that the game sorts by (`$g_songlist_sort_array`): source, genre, year, length, difficulty, stars.
  `song_search::SongsIfChanged` reads them from the song list, again each time that the list opens.
- `ghwor_phone_watch` (`src/imported_scripts.cpp`): runs while the song list exists. It shows the address and the PIN, and starts
  a song or a playlist as the game's `songlist_play_song_shortcut` does. Only in Quickplay's song list, not online.
- The song list's details (build 75): `ghwor_song_details` and `ghwor_song_stars` fill texts and a picture that only a mod's
  layout has (`ghwor_rating_1_text`, `ghwor_stars_1_text`, `ghwor_song_picture_texture` ...). Their texts are the global
  `$ghwor_song_detail_texts`: a `qs"..."` that the game's own table does not have stops the game in `FormatText` (build 74).
- The panel on the TV (build 72): `ghwor_phone_panel_make` draws a phone, the address, the PIN and a QR code of the address in the
  place of the tips box, which is hidden while the panel shows. `src/qr_code.cpp` makes the code as at most 150 rectangles
  (`ps5/tests/qr-code-test.sh`). The PIN is not in the code.
- The live queue (build 25): while a song plays, the phone changes the songs after it. The server keeps them, and
  `ghwor_phone_queue_sync` makes the game's playlist again (the song playing, then the queue) as the first line of
  `GuitarEvent_SongWon_Spawned`, `GuitarEvent_SongFailed_Spawned` and `quickplay_skip_song`, before the game asks for the next.
  `ghwor_phone_song_started` tells the page what plays and what follows: in `quickplay_song_started` for the first song, and in
  `quickplay_set_new_song_in_gig_list` for each next one (missing in build 25, which showed the first song's queue again).
  Songs added on the phone before Play, or while a song loads, join the queue when the song starts (build 26: build 25 lost them
  from view). Each change has a number,
  so that two phones cannot undo each other's.

One mistake in a script there stops all the song list's scripts, and the build does not find it: compile them on the Mac first
with `qb::CompileFile` (`src/qb_script.cpp`).

Build 27: the launcher's pages (DLC, Customize, Controls, Settings) and a search for charts.

Build 57: the settings that only the game's menus or the options file had. Note colors (`@colors`, at once), the stages, their
encore versions, the imported artists and guitars (`@list`: a switch each, the names told by `web_settings::SetItems` as the
game reads its definitions, changed at the next start), the imported stages' brightness, Custom's kind of hit window and its
smallest size, the centered window, and the strength of the depth of field and the motion blur. Not on the page:
`frame_rate` (`ps5-env.txt` sets it, and it wins over the options file), `dolby_timing` (it moves the notes' timing), the
streamer's text file, favorite pictures, imported songs one by one, and the settings for tests.

**Build 30 (installed 2026-12-23):** Find new songs shows a Difficulty column (the chart's own level, and the most notes in one second)
and hides overcharts: "overchart" in the title, album, genre or charter, or level 8 and above, or 30 notes a second and above in the part
shown. Build 29 deleted charts: a conversion on the console removed the 77 older files of `userdata/clonehero/charts/`, because `library.txt`
names them `charts/<id>_song.pak.z` and the clean-up only knew `charts\`. Their songs then loaded for ever ("could not be read from" in the log).
Build 30 knows both, deletes no chart when it converts chosen songs, and leaves a song without its chart out of the list. The files came back
from a backup.

**Build 35 (installed 2026-12-23):** the page "Timing" (`src/timing_report.cpp`, `GET /api/timing`, kept in
`userdata/timing.txt`, the last 200 songs). `hit_engine::OnHit` gives how late each hit was: the reference time less the
window's early side less the note's time. Only a person's strummed notes at full speed count: a held fret hits a hammer-on
by itself. Grades as in Stage Tour's Judgements (35, 50, 65 ms, from fan guides), points 100/75/50/25 %, a miss 0.
- The advice: the note-weighted middle of the last 5 songs with the same calibration (at least 2 songs and 150 notes, no
  more than 25 ms between them). Both lags move by it. `gem_scroller` takes the audio lag from the judging and the
  drawing, and the video lag from the drawing only, so equal steps move only the judging.
- To check in the game: the log line `[timing] player ...` holds the misses counted by the hook and by the notes' numbers
  (the game drops notes before a later hit without the hook), and the two lags as read. Compare the lags with the
  calibration screen.
- First songs in the game (2026-12-23, `console-logs/b035-game.log`): Black Magic Woman 409 strums, middle -56 ms, misses 45
  by the hook and 44 by the notes' numbers. La Grange 509 strums, middle -26 ms, misses 18 and 18. Both lags read as 0 (not
  yet compared with the calibration screen). 30 ms between the two songs, so the page gives no advice yet. A possible cause
  of the early hits: the game's own base offsets (-75 ms drawing, -91 ms judging) were made for the Xbox 360's delay.

**Build 34 (installed 2026-12-23):** every stage of the game open in Quickplay and Party Play (`ghwor.all_stages`,
Customize > Venues, on). This was the cause of the many "Wormhole" songs, not the random numbers: `is_venue_unlocked` reads
the save, which had opened only two stages, so build 33 went between CBGB's and Wormhole (`console-logs/b033-game.log`).
Our script answers yes for the 13 stages. The save is not written and the Quest does not ask this script. Seen in the
game (build 35): "Rush - 2112", then "Beast Dethroned".

**Build 33 (installed 2026-12-23):** a new stage for every start from the Quickplay song list (`ghwor.stage_each_song`,
Customize > Venues on the page, on). The game picks one of its 13 stages at its start and keeps it for the session. On
the PS5 "Wormhole" (`load_z_visualizer`, a visualiser without a band) was seen in session after session, in the log of
build 32 too. (The cause: see build 34.) `ghwor_stage_shuffle` (in `songlist_continue`) picks another one and changes only the lobby's venue, as the
lobby's own menu does. A stage chosen in the lobby is kept until the game closes. A playlist keeps one stage. Before each
pick a number of the game's random draws that the host picks is thrown away. Imported venues are not in the draw, as in
the original game. Not tested in the game.

**Build 42 (installed 2026-12-24, songs added while the game runs, fixed: "Dirty Diana" started without a restart):** build 41's list showed `SongAudioLoad` waiting in its
error path: `SAP_Load` had failed, and that path waits for the song's start to end, which waits for it. The game's
stream open (`sub_823A9BB8`) first searches the folder for the file's name (`sub_8256C870`, `FindFirstFile`), and a
search saw only the files known at the mount. Build 38 had made only an open by path find a new file, as the chart's
is. Now a search for one exact name asks the layers too (SDK, `NodeDirectory`). Test "A search by name finds a file that
a provider overlay gained": fails with the old code, passes with the new. A search with `*` still lists only the files
known so far.

**Build 41 (installed 2026-12-24, only more log lines):** build 40 showed that the suspicion below was wrong. The notes of a new song
(`B35727BD`) were read and taken into the table, no look-up failed, and the start stopped at the same place. The mark
"the audio is ready" has two `Yield`s and the start of `SongAudioLoad` between it and `cache_song_end_time`, so the stop
can be at any of them. A start that has not ended after 10 seconds now has all its running scripts written to the log
(`[song scripts]`, two times): the list at `0x8298C240`, each one's place in its code and what it waits for.

**Build 40 (installed 2026-12-24, only more log lines):** "Dangerous Woman", added while build 39 ran, stopped after `SongAudioInit`, at
`cache_song_end_time` (`SongFileManager func = get_song_end_time`). That look-up (`sub_821AE590`) has no answer for a song
whose notes are not in its table, and goes on with any address. The likely state is that a new song's notes are not in
the table. Why is not known. The build logs whether the notes file is read (`0x8242FE7C`), whether it is taken into the
table (`0x8242FEA0`, four at most), a look-up that finds nothing (`0x821AE5F8`), and how much of the pak was read.

**Build 39 (installed 2026-12-24; the user confirmed the headings, one entry a song, and the Clone Hero songs
that stay):** at the start the log has "3 games' downloads
under their own game's name" and "1043 songs read in 1 ms: 92 have a better version".

- Downloadable songs stand under the game they were sold for (`ghwor.dlc_with_its_game`). The disc has three download
  sources (`gh6_dlc`, `gh5_dlc`, `gh4_dlc`), all with the text "Downloadable Content", and the list makes a heading only
  where that text changes. `song_sources::NameDownloads` gives each its game's text.
- One entry a song (`ghwor.hide_duplicate_songs`, `src/song_duplicates.cpp`, `src/song_match.h`). `issongavailable`
  answers no for a song when a better version was answered yes, so a song that is not installed never hides another. The
  best first: the sources in `gh_songlist`'s order, the Guitar Hero III disc, Clone Hero. Live versions, remixes and
  overcharts stay. Two songs of one of the game's own sources stay ("Z_???" is its placeholder). Nothing is deleted.
  With the song texts of 24 December 2026, on the Mac: 93 left out (74 Clone Hero, 14 Guitar Hero III, 5 others).
- **Open:** a song added while the game runs still does not start. With build 38 its chart opens ("Unshaken",
  `ch_0fcf0e2f30c82da0`, 19:00:27) but its music never does. The same song played after a restart (19:02:47). The cause is
  not known. Not the cause: the chart's parts, the file entry's size, `get_song_encryption_type`. Build 39 writes each step
  of a song's start to the log (`[song start]`, `$ghwor_start_1` to `_6`).

**Build 38:** builds 32 to 37 added a downloaded song to the running game's lists, but the song never loaded: the screen
stayed at the loading picture (24 December 2026, `NtCreateFile failed ... ch_ed0ea7b99500895a_song.pak.xen`). The SDK lists
a mount's files once. For a file that is not in the list it asked only the write layer and the lowest layer, and the
library lies between them. It now asks every layer that gains files (`Layer::GainsFiles`, `Provider::LookupMissing`), also
in a folder that the library did not have. SDK test: "A file that a provider overlay gains after the mount is found".
This was not enough: see build 39.

**Build 32 (installed 2026-12-23):** a song downloaded from the web page plays without a restart. The worker reads the
library again after a conversion and lays the new song's files over `game:` (`clonehero_songs::Prepare`). With the song
list open, the game's thread makes the song's props and links them (`AddPrepared`), up to 64 songs a session. The game's
own song list is made at the start, so the song shows there after the next start. A song needs tags before it plays (its
end crashes without them): `ghwor_phone_watch` sets them from `$ghwor_song_tags`, the values that `SetupSongtags` gives
every song, and leaves the song out if they are still missing. Not covered: Rock Band packages, four-lane drum marks, and
a start without any custom song. The log line "song ... plays" now names the stage. The memory part is **not tested in the
game** (the Mac tests cover the conversion, the page and the scripts' compilation).

**Build 31 (installed 2026-12-23, running):** the "Guitar Hero III" source, and 12,000 more items in each of the game's small pools (25 MB). They
ran out one after another in long sessions ("[script pools] ... ran out"), last before the crash of build 28. Not proven as its cause.

## Upstream 2.2.0 (build 36, installed 2026-12-24)

Branches `ps5-v2.2.0` (game) and `ps5-ghwor-v2.2.0` (SDK) hold a merge of upstream's tag v2.2.0 and its SDK (31c6649f). The
content version is 02.002.0NN from here on, as `ps5/link-title.sh` takes it from the game's version.

- `quickplay_choose_random_venue` takes one patch: `PatchVenueDraw` (upstream's fair draw) calls our `PatchRandomVenue`.
- `src/hit_engine.cpp` keeps its times for each player now (`g_frame`); the Timing page's code reads them there.
- `src/clonehero_songs.cpp`: upstream's `kSources` with our Guitar Hero III row; `AddSongFiles` adds WT:DE's banks too.
- The launcher's files moved (`modules/guitar_hero`, `src/services`, `src/core`, `include`). An old copy beside the new one breaks
  the build, as its headers are found first: move `recomp_launcher` aside on the build machine before a new version is copied.
- `ghwor_launcher_texts` gives the settings menu its tables (`src/ps5/launcher_env.h` stands in for `_wdupenv_s`).
- The new menus name OPTIONS and TOUCH PAD.
- Not on a PS5: a highway picture for each player and the renderer's own graphics rows (NativeXRenderer), the launcher's pages
  (Setlist Manager, the colour profiles' editor), and the import of WT:DE songs from the phone page (not tried).
- On the console it loads (`ghwor_038.log`). The user confirmed: the player panel, the settings
  menu, the note colours in the highway menu, a song with whammy and star power, a start from the phone page, and the guitar.
  Not tried: two players.
- Licence: from 2.2.0 GPL-3.0 with additional terms (`LICENSE`, `ADDITIONAL-TERMS.md`). Who gets the port must get its source.

## Build 63: the chart guard

`src/chart_guard.cpp`, 27 December 2026. `sub_82180BA0` (a player's update) read the note lookup's answer with no test,
and the lookup answers 0 for a note older than the oldest one the chart keeps. The hook at its entry now asks first. A
note that is there changes nothing. A note that is gone moves the player to the oldest one kept, and the notes between
are neither hit nor counted as missed. With neither, that player's update waits a frame. The log says `[chart guard]`
when it acts. Test: `ps5/tests/chart-guard-test.sh`. The fault itself was never seen in this port's logs.

On the console (27 December 2026, the game's bot, 1440p at 120 Hz): Neon Oasis, "Get Free", 100 % of the notes, 21 of
15,744 frames late, no crash. The guard did not act, so its repair has run only in the test on the Mac.

## Build 64: the deferred deletions

`src/deferred_deletions.cpp`, 27 December 2026. With own songs the small pools lie outside the game's block, and the
queue that deletes the materials retired while playing (`sub_824335C0`) dropped every entry, because `sub_823914D8` did
not know the pools' region. It does now (upstream's pull request 63). The session of 55 minutes that crashed, for which
`kSmallPoolSpare` was added, fits this cause. `REX_GHWOR_DEFERRED_DELETIONS=false` in `ps5-env.txt` gives the old way.
The log's `[deletions]` line, every 30 s, tells how many entries were deleted (or dropped) and how much of the small
pools is in use. Measured with the bot on 27 December 2026,
two songs each: items in use grew by 3,763 and 2,205 with it off, by 148 and 10 with it on. A session of an hour is not
tested yet.

## Build 65: backups of the saves

`src/save_backups.cpp`, 27 December 2026. Before the guest runs, the saves (`00000001` and its headers) and the own songs'
scores are copied to `userdata/save-backups/<time>/`, unless a copy kept has the same. The last ten stay
(`ghwor_save_backups`, 0 = none). Settings on the phone page lists them: Restore writes `restore.txt`, and the next start
copies the saves as they are, checks the backup's hashes and puts it in place. Each rename can be the last before a power
cut: the next start goes on from there. `ps5/tests/save-backups-test.sh`: 293 checks, 35 power cuts. On the console: backup in 0.13 s,
restore in 0.52 s, the song list shows the stars of before again.

Guitar Hero 5's characters imported again with `gh5-characters.patch`: 43 instead of 21, the 21 the same but Casey's
Flying Trapeze (`diff_anim`), which floated. Only `cas_imported_gh5.*` changes. Seen in the
Rocker Creator: the new ones have whole bodies.

The Setlist Manager (GXNova Launcher) moves songs out of the game's own downloads (`gh6_dlc_songlist`) to headings of other
games. The game's side is here (`src/song_sources.cpp`), the choices go into the merged index that `ghwor-import dlc`
makes. Asked with its own survey: 83 of this library's songs can be moved, all from 14 official Warriors of Rock packs, so
there is nothing to sort. It gets useful with community packs that bring other games' songs as downloads.

## Builds 66 and 67: no menu entries for the closed online services

The game's servers and its store on Xbox LIVE are closed, so what only leads there leaves the menus. Build 66 did the main
menu's Shop. Build 67 does all of them with one setting, `ghwor_online_menus` (default false; Settings, Menus on the phone
page; read at the start; it replaces build 66's `ghwor_main_menu_shop`, which was never installed):

| Menu | Script | Without the setting |
|---|---|---|
| Main menu | `create_main_menu_elements` | no Shop |
| Options | `ui_create_options` | no Share (Facebook, Twitter, VIP passcode) |
| My Stuff | `ui_create_hall_of_records` | no My Rock Record, Star Leaderboard, Achievements |
| Studio | `create_jam_menu` | no GHTracks |
| A studio song | `create_jam_song_select_popup` | no Publish Song |
| Band lobby | `band_lobby_update_button_helpers`, `band_lobby_update_submenu_pad_handlers` | no friends list, no search for players online |

The patches (`src/imported_scripts.cpp`, `SetOnlineMenus`) erase the lines, so the menus cost nothing extra. Tested on the
game's own scripts: with the setting on, no line of the game's goes. The lobby's list of players here and its join stay.

## Build 68: Options in a new order, and our own menus

**Options** (`PatchOptions`, `PatchControls`, `PatchSavesMenu` in `src/imported_scripts.cpp`). The phone page has the same
groups: Settings, Sound, Controls, Saves.

| Entry | Opens |
|---|---|
| Settings | our settings menu (START + BACK too) |
| Sound | the game's Audio Mixer |
| Controls | Calibrate Lag, Guitar Lefty, Drum Lefty (the game's Game Settings screen: the lefty screens go back to that state) |
| Saves | Save, Load, Quest Progressions, and Backups |
| Cheats | the game's Input Cheats (it goes back to Options by name, so it stays there) |

Update Library is gone (build 69): the songs of the phone page need no scan, and the scan ran the PS5 short of memory for
threads. The calibration's list has Back as its Cancel (`PatchCalibrationList`): a controller's D-pad does not move that list
while the highway runs, on our way in and on the game's (the pause menu). With a guitar's strum bar it is not tested.
Our dialogs hold five lines of text at most: the button covers the sixth.

**My Stuff** has Statistics (where My Rock Record was) and Get Songs. **Saves** has Backups: the newest five of
`src/save_backups.cpp`; a choice writes the same `restore.txt` as the phone page, and the next start puts the backup back.
**The Hero Feed's tips**: ten of the game's name closed services. Ours stand in for them, and every second time.

How it works: the scripts are `kOwnMenuScripts`. They read globals of ours, and `src/own_menus.cpp` (`OnResolve`) answers at
that moment: the next song of the lists, a text, the backups. Texts must be globals: a text as `qs"..."` in our scripts is
only a key, and shows nothing if the game has no such text. Statistics counts `num_times_played` and
`qp_performance_stars` of every song in the save, so it covers all your play, and adds the notes hit from the Timing page's
file (a song needs 20 strummed notes to be in it; the log now names each one left out). Get Songs shows the phone page's
address and never its PIN. Tests: `ps5/tests/own-menus-test.sh`.
