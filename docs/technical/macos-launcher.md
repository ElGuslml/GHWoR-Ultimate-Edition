# The launcher on macOS

GXNova Launcher runs on macOS (Apple silicon) with the same pages, options and texts as on Windows.

**How it is built.** `libgxnova.dylib`, beside the game's executable. `GHWoRRecomp` opens it, and Play starts the same
program again with `--gxnova_play`; the launcher hides, leaves the Dock and is back when the game ends. A program that
starts the game itself has to pass `--gxnova_play` too, or it opens another launcher (`src/startup.cpp`'s preparation of
the shaders did). `-DGHWOR_LAUNCHER_IN_GAME=OFF`: the game alone.

**The code.** The shared files are one for both systems: `recomp_launcher/include/platform.h` is `<windows.h>` on Windows and, on
macOS, the few of its calls they use, with the same names and results. What is only macOS' has its own file
(`*_mac.*` and `gfx_metal.mm`, `net_curl.cpp`, `platform_posix.cpp`, in the folders of the files they stand for). The
highway's preview is Direct3D 11 on Windows and Metal here (`highway_render_mac.mm`): a change to one goes to the other.

**Where things are.** A development build keeps everything in its folder, as on Windows. For the .app, which is signed:

| What | Where |
|---|---|
| Options, userdata, logs | `~/Library/Application Support/ghwor` |
| Profiles and saves | `~/Library/Application Support/ElGuslml Recomps` |
| The disc's files | `assets` beside the .app; when that cannot be written, in the first folder |

**The defaults** (the launcher's `settings.h`, the game's `src/startup.cpp`): the game in fullscreen at the panel's own
pixels, 16:9 with bars, the keyboard playing; the launcher in a window (F11 or Ctrl+Cmd+F fills the screen).
Its settings inside the game open with Return and Space held for a second, or Fn+F1.

**Not on macOS:** the launcher updating the game, online play (no Steam helper), DLSS and FSR 3.1, GameInput (Xbox One
guitars as SDL gives them), electronic (MIDI) drum kits (read with WinMM: the Controls page lists none). Drums heard by the AI need `libonnxruntime.dylib` and the model, not shipped.
