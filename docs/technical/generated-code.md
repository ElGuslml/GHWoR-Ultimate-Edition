# A quarter less generated code: registers as local variables

**Symptom.** On a MacBook Air (M5, no fan) the game's own code, translated from the console's, was still a good part of
the processor's power in a song after [the wait for the vertical blank](macos-power.md) was fixed.

**Cause.** The code generator kept some of the console's registers in memory, in the structure every function shares,
although no other function reads them there: r0, r11, r12, f0 and the vectors v14-v127. So each use was a load and a
store that the compiler could not remove. Each vector conversion also did its arithmetic twice, the second time for a
flag that this game never reads, and on the Mac each memory access added 4 KiB for a range of addresses that this game
does not need.

**Fix.**
- `ghwor_functions.toml`: `non_argument_as_local` and `non_volatile_vectors_as_local` on. The registers are variables of
  each function, which the compiler keeps in the processor's registers. This is in every system's code, Windows' too.
- 22 functions share their registers instead (`share_registers`, same file): `__chkstk` takes the frame's size in r12,
  two functions pass v31 between them, and the rest read a vector they have not set on some path (a variable the
  original left unset). They read what they read before.
- The SDK: a caller takes back r0, r11 and r12 from such a function (next-21; the C runtime's `_lock_fhandle` needs it),
  the flag is kept only where a game reads it (next-22), ARM's own instructions for four vector helpers (next-23).
- macOS only, in `CMakeLists.txt`: no 0xE0000000 range (`REX_PHYSICAL_OFFSET_IN_CODE` off, next-24; the game's 45 or so
  small allocations there come from 0xA0000000), and calls between the game's functions go straight to them, not through
  the dynamic linker's table.

- macOS only: vector code keeps numbers too small to be normal, which the console takes as zero (`REX_PPC_KEEP_DENORMALS`,
  next-25), so the processor's floating point mode is not switched back and forth: 7 % less CPU time. No difference seen in
  the picture; it was on in every macOS build since 2026-12-20.
- macOS only: a Release build is optimized with a profile of the game playing two songs
  (`tools/pgo/ghwor-macos.profdata`, out of git; `GHWOR_PGO` in `CMakeLists.txt`): the compiler knows which code runs.

**Making the profile again** (when much of the code has changed): configure a tree of its own with
`-DGHWOR_PGO=generate`, play two songs with it with `LLVM_PROFILE_FILE=<folder>/%m%c.profraw` set, then
`xcrun llvm-profdata merge -o tools/pgo/ghwor-macos.profdata <folder>/*.profraw`. An older profile still builds: only the
functions that changed go without it.

**The rule after a codegen.** A value passed in one of these registers outside the calling convention would be lost
without an error. recomp-tools' `tools/codegen/reg_conv.py generated/default` follows every call and lists such
functions. Two are listed here and are right as they are: `sub_8267B4E0` (reads v50 and v51 unset only for an argument
neither caller gives) and `sub_826B01A8` (never returns).

**Status.** Built and measured on the MacBook Air M5 at a steady 60 FPS. The game's code went from 25.3 to 18.6 MB. In the
13 venues, one run each, on average: the chip 4.74 -> 4.33 W, the game's own power 1.49 -> 1.18 W, one late frame in 39,000
(at a song's start, known from before). Two whole songs: none late. The profile is the smaller part: 8 % of the game's
power in a venue it was made with, 5 % in two it was not. To come: a player's test on macOS, and Windows, whose code
changes too and has not been built or run with this.

**To turn it off:** `non_argument_as_local = false` and `non_volatile_vectors_as_local = false` in
`ghwor_functions.toml`, then build. For the macOS part, `REX_PHYSICAL_OFFSET_IN_CODE` and
`REX_PPC_KEEP_DENORMALS` in `CMakeLists.txt`.
