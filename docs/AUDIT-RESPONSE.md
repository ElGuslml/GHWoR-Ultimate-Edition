# Answer to the full audit

The audit: `docs/FULL-AUDIT.md` on branch `codex/full-audit` (`09b1557`). Started on 25 December 2026, branch
`claude/audit-fixes` in this repository and in `rexglue-sdk`. Rollback point: build 53 (`d49da20`, SDK `58fb0d1a`).
States: *host-tested* (on the Mac), *linked* (in a build), *console* (seen running there).

| Finding | Verdict | What was done | State |
|---|---|---|---|
| 1 Completion poll | **Right.** The driver's own code, stopped between its reads, reports a future submission as finished. Never seen on the console: no log can show it | Marker read first, then the submitted count, which is stored before a submission and only grows. No retry needed. A lag above 4,096 (the most records in flight) is refused | host-tested |
| 2 Hidden submit error | **Right, milder than said.** Every wait ends with an error after 10 s without progress | The submit thread tells the driver at once (`radv_ps5_device_lost`), waits end with `VK_ERROR_DEVICE_LOST` | host-tested |
| 3 Flip after a failed wait | **Right.** The part about refused flips already did what is asked: not counted as flipped, its buffer free | An unfinished frame is not shown. No lasting stop: a wait can also fail once after rest mode | host-tested |
| 4 Scores, playlists | **Right** | `src/safe_file.h`: next to the file, synced, size checked, then renamed. Scores and playlists keep a `.bak` that is read when the file is gone. Also for removed songs, imported edits, settings | host-tested |
| 4 Native saves | **Does not apply.** The title never imports `XamContentFlush`. It calls `NtFlushBuffersFile` (3 places), which syncs and returns the real result | Nothing | read |
| 5 Controllers | **Right**, both orders | `event_inbox.h` in the SDK: revision after the event, events taken under the state's lock. No heartbeat: a poller stuck in SDL holds SDL's own lock, a fallback would wait for it too | host-tested |
| 6 Refused protection | Possible in the code, **never happened**: the warning is in none of 64 logs | Nothing now | read |
| 7 Build inputs | **Right, and it happened**: build 55's first try left out files edited during build 54 (older than its objects). The build now marks changed files as new and looks for their texts in the eboot | Driver archive reproducible, its checksum in the link's output | linked |
| 12, 13 Traces | The zero song in `[stage]`: right | The line no longer names a song. `[translate]` tells an upload's copy, marking and protecting apart | host-tested |
| Speed 1: skip repeated vertex checks | **Already there**: a hot page's lines are compared once per round (`hot_check_epoch_`, `verified`) | Nothing | read |

## The driver archive is known now

`ps5/driver/` holds the patch and the build script. The archive that the title links was built on the NAS from
`47e9eb61ee7` with clang 18.1.3 (image `ghwor-ps5-build:1`). An unpatched build there is the same byte for byte (sha256
`62946eb5…`), so the audited source is the shipped driver. The patched archive differs in 5 of 703 objects (sha256
`c7be74ba…`, NAS `/share/SSD_Downloads/ghwor-ps5/driver/archive-b054-clang18/`). `archive-b054/` beside it was made with
the wrong compiler and is not used. `link-title.sh` takes the archive from `RADV_ARCHIVE` and prints its checksum.

## Tests

`sh ps5/tests/<name>-test.sh`: `driver-completion` (the original driver must fail), `submit-queue`, `safe-file`,
`event-inbox` (the old order must fail), and the five trace tests.

## Builds

| Build | Change | On the console |
|---|---|---|
| 54 (eboot CRC32 1136095958, param.json 1857398072) | Driver patch, submit error told at once. Nothing else | 25 December 2026, 19:29. Clean start, "our patched driver", 163 songs, no new kinds of warnings, 3 display windows of 3,600 frames without a held one. Log `ghwor_066.log`. **No song yet** |
| 55 (3634580382, 3514444955) | Player files, controllers, finer `[translate]`, `[stage]` line, phone job list. Driver as in 54 | 25 December 2026, 20:08, log `ghwor_067.log`. Checksums equal, clean start, "our patched driver", 163 songs, 10 score records read. The warning "pool 416BE688 ran out" is not new (builds 45 to 48 have it) |

## First reading of an upload's parts (build 55, first minute of a song, 1440p)

Protecting the pages again (`upload-watch`) is the largest step of the slow frames: 4.17 ms of 8.89 ms in one window, 1.16 ms
of 4.66 ms in the frames in time. Copying the bytes takes 0.52 and 0.20 ms, the vertex checks 0.10 and 0.20 ms. About 70 to
100 runs of pages are protected in a frame. Only 7 slow frames so far: to be confirmed with the whole song.

### The whole session (build 55, `ghwor_067.log`, 20:08 to 21:27)

- **Corrected at 21:35: most likely the stages, not a fault of build 55.** Stage 7787338E (New York City) took 14.5 ms (longest
  17.3) of the graphics chip already on build 44 at 60 FPS, 13.6 (18.4) now. DE9F55F8 (Fjord of Swords) took 14.5 (22.3) on
  build 47. The three late songs were on 7787338E and 7C888DC2. The menus from 20:26 were on a stage picked at random
  (not named in the log). After a restart, The Stage of Kings: 923 of 14,741 late (6.3 %), graphics chip 8.1 ms (longest
  9.5), renderer 9.0 ms (longest 13.6). `[steps]` leaves out frames with more steps than it has queries for, so its
  6 ms may miss the heavy frames: the "gaps" below are not proven. Still to do: a light stage on build 55 after a long
  session.
- First reading, before that: late frames from 20:26:2x to the end. The first song had 0 of 15,391 frames late. The two later songs that were
  counted had 2,135 of 6,341 (33.7 %) and 3,881 of 10,089 (38.5 %). The menus are late too.
- It began within seconds of a new song and stage pick (20:26:20) and never went away, on any stage.
- The chip's work is unchanged (5.96 and 6.90 ms a frame in `[steps]`, 6.18 in the clean song), but its time from a
  submission's begin to its end went from 6.4 to 13.6 to 21.5 ms: gaps inside the submissions. Suspend points went from
  about 1.5 to 5 to 10 ms. The renderer's thread is not the cause (4.9 ms before, 5.5 ms after).
- Not seen in build 53's session (1 h 50 min, 1440p, 120). Build 54 had only menus. So the driver patch, build 55's changes and
  the console itself are all still possible. No streaming, no Remote Play. Next: restart the same build, then the same
  session on build 53.
- `upload-watch` over all windows with a stage: 2.04 of 9.12 ms in the slow frames, 1.02 of 5.27 ms in the others. It is
  the largest step of the slow frames, but a fifth of them, not half as the first minute said.

### Where the heavy stages' time goes (read on 25 December 2026, no new measurement)

- Song at 21:27 on 7C888DC2 (Guitarhenge, encore): 106 frames timed, 16.60 ms: **texture load 10.45**, draw 2.69, target
  transfer 2.30, resolve 0.85, upload 0.31. The two songs before it gave 5.96 and 6.90 ms with 2.07 and 2.32 of texture load.
- Without `trace_swap` one frame in 60 is timed, always the same half of the scene (`docs/PS5.md`). That can explain the low
  numbers of the two other songs, and the "gaps" above.
- The label also holds the barriers after a load and the swap's gamma and FXAA passes.
- So drawing the stage smaller would save little of the draws themselves. Next: which textures are loaded, why again in
  each frame, and whether the resolved image can be used without the load.

Build 56 (eboot CRC32 3451004289, param.json 3395006527), installed on 25 December 2026 at 21:41 on the user's yes (checksums equal, log `ghwor_069.log`): only a measurement. `[steps]`
names each texture load (address, format, size, conversion and copy apart, drawn by the game or not) and each resolve, and
times one frame in 61, so both halves of the scene. `TryLoadTextureDataFromResolveCache` is a hook without an
implementation: every resolve that is read goes through the scaled buffer, a conversion and a copy.

### Build 56 on Guitarhenge (`load_z_carhenge`, 25 December 2026, 21:45-21:50)

38 % of the song's first 9,000 frames were late, almost all by the graphics chip (20.7 ms on the late frames). Of 11.9-12.5 ms a sampled
frame, the texture loads are 7.0-7.4 ms, and one texture is 5.1-5.5 ms of that: 1536x1536, format 6, drawn by the game (0630B000). It is most likely
the 2D crowd's base (`src/imported_scripts.cpp`, `kCrowdConfig`: 8 people in a 1536 base in Guitar Hero 5's layout). The
user saw the crowd drawn wrongly on this stage; the cause is not known. The log has no new kind of warning. First target of
the resolve-to-image shortcut.

### Build 57 (eboot CRC32 1414734097, param.json 1972648348), installed on 25 December 2026 at 22:30 on the user's yes (checksums equal, log `ghwor_070.log`)

Only the web page's settings (`docs/PS5.md`): note colors, stages, artists, guitars and more. Page tested on the Mac with a
stand-in server. On the console the page is served and asks for the PIN; its new settings were not tried there yet.

### Build 58 (eboot CRC32 938093490, param.json 36951976): the crowd's picture is loaded in parts

Installed on 25 December 2026 at 22:50 on the user's yes (checksums equal, log `ghwor_071.log`). Rollback: `b057`.

The same 1536x1536 texture was measured on three stages, all slow: Metalfest encore (035E8000, 4.1 ms), Guitarhenge (0630B000,
5.1-5.5 ms) and Angel's Crypt encore (0630B000, 4.2 ms of 11.4 ms a sampled frame; 36 % of the frames late, 347 frames timed). A
1280x720 copy takes 0.13 ms, so one copy of 1536x1536 should take about 0.33 ms and not 2.0-2.6 ms: it is probably loaded about six to eight
times a frame. That number was not counted (the report said "0.0 a frame" for each load; since build 58 it counts).

Any write to a texture's memory made the renderer load the whole of it again. Since build 58 a big texture (1024x1024 texels or more,
2D, tiled, 4 bytes a texel, no mips, drawn by the game at the host's scale) remembers which of its 32x32 tiles were written
(`src/gpu/xenos/pipeline/texture/changed_tiles.h`): such a tile is one 4 KB page. Every write already passes
`ScaledResolveGlobalWatchCallback` with its range, and a resolve now names its exact tiles. Only those are converted and copied. The image is
the same as before. Off: `REX_GPU_XENOS_RELOAD_CHANGED_TILES=false` in `/app0/ps5-env.txt`.

- Test: `ps5/tests/changed-tiles-test.sh` runs the console's own load shader (its SPIR-V turned into C++) for the whole and for the
  parts and compares every texel, at 256x192, 192x256 with a wider pitch, and 1536x1536.
- After a song `[steps]` has a line "the big pictures the game draws: ... loads whole, ... in part, ... left out, ... % of their tiles loaded".
- Not proven: the gain on the console, and what the wrong crowd on Guitarhenge comes from. This change does not repair that picture.
- Known limit: when the game writes all of the picture before each load, nothing is saved.

**Measured on Guitarhenge (22:52 and 22:53, about 1,850 frames each): too little gain.** 45 % and 43 % of the frames late, 12.5 ms a sampled
frame, texture loads 7.4 ms, the 1536x1536 texture 5.5 ms of it: as in build 56. The loads in parts were 1.7 a frame, half of
them whole, 95 % of the tiles. The report counts 7.4 copies a frame of that size at 0630B000, so most of the loads are of a texture that
is not loaded in parts. It is most likely the same picture with mips, which the change leaves out (the conversions are counted more often than the
copies, as one load of several mips would do). The 1536x1536 picture itself is resolved in strips (384x1536 at 0632F000).

### Build 59 (eboot CRC32 2241844795, param.json 3187432971): the order of the resolves and the loads

Installed on 26 December 2026 at 00:17 on the user's yes (checksums equal, log `ghwor_073.log`, 163 songs, patched driver, no crash). No song measured yet. Rollback: `b058`.

Measures only. For two sampled frames of a song, one of each half of the scene, `[steps] order ...` lists each resolve and each load of 512x512
texels or more, with its memory, its mips and the draws before it.

Measured on 26 December 2026 (Guitarhenge, 132.7 s): 3,965 of 10,983 frames late (36 %), against 33 of 10,841 (0.3 %) on Paramourn
Manor. The crowd's picture is drawn in one frame of two: four strips of 384x1536, and after each strip the levels 1 to 4 are drawn
one from another. The renderer had an image of its own for each version (0, 1, 2, 3 and 4 mips) and loaded each whole: 17 loads.
The mips' memory (0678B000) lies inside of the base's (0630B000-06C0B000): they are 0x480000 apart, and 1536x1536 needs 0x900000. The
levels overwrite the base's lower half. That is a lead for the wrong crowd, not proven.

### Build 60 (eboot CRC32 2884003098, param.json 767086362): one image for the versions of a picture

Installed on 26 December 2026 at 00:37 on the user's yes (checksums equal, log `ghwor_074.log`). Rollback: `b058`.

**Passed.** The same song on Guitarhenge, 1440p at 120 Hz, build 59 against build 60: late frames 36.1 % (3,966 of 10,986, 1,312 of them three
blanks or more) against 3.3 % (421 of 12,797, none of three or more). The crowd's picture 4.37 ms a sampled frame against 0.80. The
graphics chip 14.2 and 20.8 ms (in time, late) against 9.2 and 10.3. 10.4 % of the picture's tiles loaded. Not locked: the average is still
above 8.34 ms, and one song on one stage is measured.

One image serves the versions with 0 to n mips (a view shows only the version's levels), and each level loads its changed tiles only.
Off with the same setting as before, `REX_GPU_XENOS_RELOAD_CHANGED_TILES=false`. `ps5/tests/changed-tiles-test.sh` replays the measured
order: 5,205 tiles instead of 48,141, and each version holds what the memory holds. Passes if the picture's cost falls from 4.4 ms a
frame to about 1 ms on Guitarhenge. It does not touch the overlap.

**Correction, 26 December 2026 (the user still saw uneven pacing in this run).** The 3.3 % above counts the frames the *game* made late. It
does not count what reached the TV. The `[display]` lines of the same song say more:

| 30 s of the song | Pictures shown | Shown twice |
|---|---|---|
| Guitarhenge, build 60 (mean of 4) | 3,169 of 3,600 | 431 |
| The game's own stage before it (`ghwor_073.log`) | 3,583-3,593 | 7-17 |

About 280 finished frames in 30 s (9 a second) are never shown. The presenter keeps only the newest finished frame while it waits for a
free display picture. A pass must use the `[display]` line from now on, not only `[frames]`.

- **More display pictures do not help.** `ps5/tests/display-queue-sim.py`: 4 or 5 instead of 3 leave the losses and add delay when the
  graphics chip has too much work.
- **Less graphics work does.** The simulation fits the shown and lost counts at about 7.5 ms a frame in total (it gives fewer repeats
  than the TV: 176 against 431). At 6.5 ms it loses about 32 frames in 30 s instead of 279, with 1.7 ms less delay. This is a model.
- **Next candidate:** `texture load copy`, at least 1.06 ms a frame (14 %). A picture the game draws is unpacked into a buffer by a
  compute shader and then copied into the image. A shader that writes into the image would drop the copy. The gain is at most that
  1.06 ms, because writing an image can cost more than writing a buffer. Not written yet.
- **Not measured:** the presenter's own pass (1440p to 4K, sharpening). It is in none of the graphics times. The driver can also show
  2560x1440 directly, but the SDL patch always asks for the largest mode.

### Build 61 (eboot CRC32 591378899, param.json 2457290425): drawn textures without the copy

Installed on the console at 00:53 on 26 December 2026 (checksums equal, log `ghwor_075.log`, 163 songs, no new kind of warning).
Rollback: `b060`.

- **Change:** three load shaders (32 bits a texel, depth as unorm and as float) write into the image as a storage image. Before, they wrote
  into a buffer that was then copied. `rexglue-sdk/tools/texture-load-to-image.py` makes them from the console's own shaders and changes
  only the two stores. Used for scaled 2D textures without a packed mip tail and without rounded mip sizes. All others go over the buffer, as
  does a texture whose storage view or descriptor could not be made.
- **Off:** `REX_GPU_XENOS_LOAD_TEXTURES_DIRECT=false` in `/app0/ps5-env.txt`.
- **Test:** `ps5/tests/load-to-image-test.sh` runs old and new shaders on random data, whole and in parts, at scales 1 to 3: 29.5 million
  texels, 0 differ. It does not run Vulkan: barriers, image layouts and the driver are only tested on the console.
- **In the log:** at the start `load_textures_direct: 3 of 3 load shaders write into images themselves`. In a song's `[steps]` the count of
  loads without a copy and with one.
**Passed on its first play.** Same song (7DAF2431), Guitarhenge, 1440p, 120 Hz. The user: "that was alot better". The play was 60 s, against 107 s
on build 60 (Mac copy `console-logs/b061-1440p-game.log`):

| | Build 60 | Build 61 |
|---|---|---|
| Late frames in the song | 421 of 12,797 (3.3 %) | 0 of 7,164 |
| Pictures on the TV in 30 s | 3,028-3,250 | 3,597, 3,600 and 3,599 (the first and last also hold time outside the song) |
| Graphics, a sampled frame | 7.62 ms (210 frames) | 6.15 ms (117 frames) |
| Texture loads in it | 2.71 ms | 1.19 ms |

238,532 loads went without a copy and 6,226 with one. The gain (1.5 ms) is more than the 1.06 ms the copy steps showed: the barrier
between unpacking and copying went too, probably. One song of 60 s does not prove the other stages.
The hits' middle was -70 ms (90 notes) against -45 ms (187 notes) on build 60. The cause is not known: watch it in the next songs.

**Three more stages on 26 December 2026** (00:59-01:04, same session, log `ghwor_075.log`, 1440p, 120 Hz):

| Stage | Late frames | Pictures on the TV in 30 s | Graphics, a sampled frame | Hits' middle |
|---|---|---|---|---|
| New York City (7787338E) | 0 of 6,575 | 3,600 | 5.78 ms | -54 ms (80 notes) |
| Ozzfest, normal (EF35E460) | 0 of 6,614 | 3,599-3,600 | 5.81 ms | -63 ms (79 notes) |
| Angel's Crypt, normal (6D354508) | 0 of 10,042 | 3,600 | 5.80 ms | -54 ms (142 notes) |

With Guitarhenge: 0 late of 30,395. **Not tested on build 61:** the encore stages (Ozzfest 00D1E721, Angel's Crypt 2D985958, Guitarhenge
7C888DC2), a whole long song, two players. The translation still takes over 8.3 ms in 18 % of the frames on Angel's Crypt (1,808 of
10,039, longest 10.6): the queue between the threads hides it, but it is the smallest reserve.

- **Passes when**, on Guitarhenge at 1440p and 120 Hz: the steps `texture load copy` are gone or nearly, the graphics time falls from
  7.62 ms a sampled frame, and the `[display]` line shows clearly more than 3,169 pictures in 30 s.

### Build 62 (eboot CRC32 3534587743, param.json 2304170525): the wrong 2D crowd

Installed on the console at 01:17 on 26 December 2026 (checksums equal, log `ghwor_076.log`, 163 songs, 56 of 56 venues, no new kind of
warning). The log confirms the room of 1536x768, and that the 1536x1536 picture got its own memory. Rollback: `b061`.

- **Cause, from the game's code and the logs:** a viewport of the kind "crowd" does not allocate its picture. `sub_8255AA50` puts it at the
  addresses of the render target table's entry 32, `FrameBuffer_Crowd`. That entry has room for 1536x768: 0x480000 bytes for the base and
  0x2AB000 for the smaller levels (0630B000, 0678B000, and the next buffer at 06A36000). Guitar Hero 5's layout is 1536x1536: 0x900000 and
  0x54B000. The game draws a strip of the base, then its levels, so the levels overwrite the base's lower half.
- **Seen on** Guitarhenge (6F81349B) and Angel's Crypt (6D354508). New York City (7787338E) and Ozzfest (EF35E460) are not hit: there the
  game allocates the picture itself (`sub_8255AB08`, base 035E8000, levels 03094000).
- **Change:** `src/crowd_picture.cpp`. A crowd picture larger than the entry goes through `sub_8255AB08` too, with the same arguments. If it gets
  no memory, it goes to the entry as before. It takes 14.3 MiB, the same as New York City's. WoR's own crowd fits the entry and is not changed.
- **Off:** `REX_GHWOR_CROWD_OWN_PICTURE=false` in `/app0/ps5-env.txt`.
- **Not proven:** that this overlap is all of what the user saw. Only the console shows it.
- **Measured** in the first play (Guitarhenge, 50 s, 1440p, 120 Hz): 0 of 5,958 frames late, 3,600 of 3,600 pictures on the TV in 30 s, 6.01 ms a
  sampled frame. The base is at 035E8000-03EE8000 and the levels at 03098000-035E3000: no overlap. The user has not said yet how the crowd looks.
- **Passes when**, on Guitarhenge: the log has `[crowd] a picture of 1536x1536 ... it has its own memory`, the crowd picture's base and levels
  do not overlap in `[steps]`, the crowd looks right to the user, and the song still has 0 late frames.

### Which stages are slow (26 December 2026)

Read from the 56 installed stage packs (`<zone>_2D_crowd_models`) and from the songs measured at 1440p and 120 Hz (builds 51 to 59).
51 of the 56 imported stages have the 2D crowd in a 1536 base (13 of Guitar Hero 5 with 8 people, 38 with 6). 5 have none: Tool and
Sunna's Chariot (World Tour), The Ice Cave, Recording Studio and Backstage (Metallica).

| Stage | 2D crowd | Late frames |
|---|---|---|
| Guitarhenge, normal and encore | 8 | 35-45 % |
| Angel's Crypt encore | 8 | 37-39 % |
| Ozzfest encore | 6 | 42 % |
| New York City | 6 | 34 % |
| Sunna's Chariot | none | 0 % |
| The game's own: CBGB's, Wormhole, Paramourn Manor, Razorback Forest, The Stage of Kings | its own | 0-6 % |

Every measured stage with the 1536 crowd is slow, and the one without is not. The other 47 are not measured: that they are slow too is
an inference. Build 60 aims at this cost, so its result on Guitarhenge decides which stages stay on.
