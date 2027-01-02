# Linux

**Status: played on one PC (2026-12-25): the game, NativeXRenderer, the launcher and the other games' imports. Not tried
on NVIDIA or Intel, nor on another desktop than Hyprland.**

The game, NativeXRenderer and GXNova Launcher build and run natively on Linux, without Wine or Proton. The releases are
still for Windows only: here one builds it.

## Building

Besides what [development.md](development.md) asks for (Git, CMake, Ninja, Clang, Python 3, the game's files in
`assets/`): libcurl's development files, and those SDL3 needs for the desktop (Wayland, X11, PipeWire or PulseAudio).
Tried with Clang 23.1.7 on CachyOS (Arch).

```sh
git clone --recursive https://github.com/ElGuslml/GHWoR-Ultimate-Edition
cd GHWoR-Ultimate-Edition
# copy your game files into assets/ first: the build recompiles assets/default.xex
cmake --preset linux-amd64-release
cmake --build --preset linux-amd64-release
```

- The preset asks for `clang-20`. Where Clang has another name, add it to the first command:
  `cmake --preset linux-amd64-release -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++`.
- Copy the game's files into `assets/`: the code generator refuses links that lead out of it. File names are
  case-sensitive: `assets/default.xex` in lower case.

## Running

```sh
cd out/build/linux-amd64-release
"./GH Warriors of Rock Launcher"   # the launcher, then Play
./GHWoRRecomp                      # the game alone, with the saved options
```

- The launcher is a program of its own on Linux (`GHWOR_LAUNCHER`, on by default); `GHWoRRecomp` never opens it.
- The profiles are in `$XDG_DATA_HOME/ElGuslml Recomps` (`~/.local/share` by default).
- `gh_import` imports the other Guitar Hero games and makes the DLC folder's index from the command line, with the
  launcher's importers: `./gh_import` alone lists its options.

## What differs from Windows

| | |
|---|---|
| Upscalers | No DLSS nor FSR 3.1: their libraries are Windows'. SMAA and the render scale were used; FSR 1 and CAS not tried |
| Renderer | Vulkan only; the Xenos path too (`--native_x_renderer=false`) |
| The launcher's updates | Not offered |
| The drum charts' AI | Not there: the songs get the charts made without it |
| Xbox One guitars through GameInput | Windows only |
| MIDI drum kits | Windows only: they are read with WinMM |

## What had to change in the game

- `src/thread_waits.cpp`: its events are the SDK's outside Windows, and the job wait uses the wait's own timeout, which
  is precise enough there to need no high resolution timer. Windows keeps its calls.
- `src/host_file.h`: files opened by path and read past 2 GB by each system's own names.
- `src/imported_edits.cpp`: `Value` holds pairs of its own type, which libstdc++ needs complete, so its constructors are
  defined after it.
- `src/project.h`: the programs' names without `.exe`.
- `src/discord.cpp`: Discord's pipe is a socket outside Windows, `discord-ipc-0` to `9` in `$XDG_RUNTIME_DIR`, or in the
  folder Flatpak's or Snap's Discord has under it.

NativeXRenderer's part is its D-next-12 to D-next-14, the SDK's its changes next-23 and next-24, the launcher's in its
changelog.

## Measured

Radeon RX 9070 XT (RADV, Mesa 26.3.3), CachyOS, Linux 7.3.9, Hyprland on Wayland, 1920x1080 at 165 Hz, the frame rate at
165, ambient occlusion at ultra, the shadows at 4x, the venue at the full frame rate:

- One session of 1 h 06 min, ten songs, among them imported ones: 654,000 frames; in the songs 165.0 FPS on average, 1 %
  low 144.9, 0.1 % low 129.9.
- A song started from the launcher: 165.0 FPS on average, 1 % low 140.8.

## Known

- In one start of a Warriors of Rock song in an imported Guitar Hero: Metallica venue, the band stood in its bind pose
  during the introduction, and played normally once the music began. Cause not found; not known whether Windows does it.
- A change of the game's language starts another save: the game names it in each language (`Progress`, `Progreso`).
