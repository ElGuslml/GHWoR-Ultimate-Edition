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

**Where things are.** Everything is in the folder that holds `GHWoRRecomp.app`, and nothing in `~/Library`: moving, copying
or deleting that folder takes the whole game with it. Nothing goes into the .app, which is signed and which an update replaces.

| What | In that folder |
|---|---|
| Options | `ghwor_options.toml`, `ghwor.toml` |
| DLC, mod packs, imports, the shader cache | `userdata` |
| Profiles and saves (this game's own; on Windows, a store all the games share) | `profile_store` |
| Logs | `logs` |
| The disc's files | `assets` |

One function decides it, for the launcher and the game (`recomp_launcher/include/install_folder.h`; the game gives it to
the SDK as `app.root`):

- **A downloaded .app may run from a read-only copy** that macOS makes under another path (App Translocation). The folder
  is the real one, which the Security framework knows.
- **The .app alone in Applications, Downloads, Desktop, Documents, the home folder or a drive's root:** a folder
  `GHWoRRecomp` beside it, so that the game's files are not loose there.
- **A folder that cannot be written** (or that the player did not let the game use): a notice says so and the launcher
  closes. It never writes somewhere else.
- Started by RecompLauncher, its data folder takes all but `assets` ([recomplauncher.md](recomplauncher.md)).

A development build, not in an .app, keeps its files in its folder as on Windows, and its profiles in
`~/Library/Application Support/ElGuslml Recomps`: deleting `out/` does not delete saves.

**The defaults** (the launcher's `settings.h`, the game's `src/startup.cpp`): the game in fullscreen at the panel's own
pixels, 16:9 with bars, the keyboard playing; the launcher in full screen, as on Windows (F11 or Ctrl+Cmd+F for a window).
Its full screen is a window over the whole display and not a Space of its own: macOS slides between Spaces, and the
launcher has to leave for the game's window and come back at once.
Its settings inside the game open with Return and Space held for a second, or Fn+F1.

**Not on macOS:** the launcher updating the game, online play (no Steam helper), DLSS and FSR 3.1, GameInput (Xbox One
guitars as SDL gives them), electronic (MIDI) drum kits (read with WinMM: the Controls page lists none). Drums heard by the AI need `libonnxruntime.dylib` and the model, not shipped.
