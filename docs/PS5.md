# GHWoR Ultimate Edition on a jailbroken PS5

**Status (22 December 2026): build 3 runs on a PS5 Slim (firmware 13.42) at 60 frames per second, at normal speed and with sound.** A full song is not confirmed yet.

Faults found on the console:

- Build 1 crashed at start-up. ReXGlue's allocator returned blocks that were not aligned to the 32 bytes clang assumes on the PS5.
- Build 2 ran too fast. The host clock counts nanoseconds, but its frequency came from `clock_getres`, which is 81 ns on the PS5: the guest clock ran 81 times too fast. Fixed in build 3.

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

## Guitar: CRKD Gibson Les Paul

Plug in the wireless adapter, set the guitar to **PC** and the dial to **9 (KEYJAM)**. The guitar is then a USB
keyboard, which `src/ps5/ps5_keyboard.cpp` reads through `libSceKeyboard`. The keys are set in `src/startup.cpp`.

| Control | Key it sends | In the game |
|---|---|---|
| Frets | 1 to 5 | Green, red, yellow, blue, orange |
| Strum bar | Up and Down arrow (set in the CRKD CTRL app, the default is Shift and Ctrl) | Strum, up and down in the menus |
| Whammy bar | / | Whammy, on or off |
| Tilt, CTRL button, D-pad up | Page Down | Star Power in a song |
| D-pad left and right | Space | Star Power in a song, Back in the menus |
| Knob pressed in | Escape | Start |
| D-pad down | B | Start |
| Knob left and right | Left and Right arrow | Left and right in the menus (build 7, not tested yet) |

## Not known or not done yet

- Picture quality, note timing through a full song, and saves are not confirmed on a console.
- The controller layer reports every pad as a DualSense: only a guitar that plays as a USB keyboard works.
- NativeXRenderer and online play are not ported.

## Licences

The PS5 files that come from re:Blue keep their BSD-3-Clause notice (`ps5/licenses/`). The PS5 toolkits are GPL-3.0.
