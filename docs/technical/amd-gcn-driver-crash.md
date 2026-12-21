# NativeXRenderer crashing AMD's last driver for older Radeons

**Status: fixed in NativeXRenderer (its D-next-7), on branch `fix/nxr-driver-crash`, 2026-12-21.** Checked with AMD's compiler
for that card, and confirmed by the player on it.

## Symptom

On a Radeon R9 290 (driver 22.6.1, Vulkan 1.2) "Compiling shaders" ended with "GHWoRRecomp crashed", and the game ended as
it started, `0xC0000005` in `amdvlk64.dll`. With the Xenos renderer (Direct3D 12) the game played.

## Cause

The driver's own optimizer crashes on valid shaders: those of the shadows of what has cut-out textures (hair, fences), the
first of the game's list that discard pixels. Reproduced without the card, with AMD's compiler for that GPU (the driver Radeon
GPU Analyzer 2.4.2 ships): the same pipelines crash, and compile when the driver is asked not to optimize them.

## Fix

On AMD's own driver older than Vulkan 1.3, the pipelines whose shader discards pixels (168 of 2,040) are compiled without the
driver's optimization. They draw the same. Other cards and newer drivers change nothing.

`native_x_renderer_unoptimized_kills` in `ghwor.toml`: `auto` (the default), `on`, `off`.

## If a driver crashes again

The game's log names the pipeline just before the crash report (`the graphics driver crashed ... compiling
NativeXRenderer draw pipeline ...`, with its shaders and its state), and the launcher's says how far "Compiling shaders"
got and which log to read. Until it is fixed: Settings > Graphics, the Xenos renderer.
