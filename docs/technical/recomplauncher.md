# RecompLauncher

[RecompLauncher](https://recomplauncher.com) installs, sets up, updates and backs up recompiled games. Its rules
(its `docs/DEVELOPERS.md`, "Not allowed") forbid a game that updates itself under it, needs an administrator, or writes
outside its own folder. GXNova Launcher did all three. The game is listed there as `ghworrecomp`.

## What changes

GXNova Launcher and the game read the same mode when they start (`recomp_launcher/include/gxnova_mode.h`):

| Mode | When | What changes |
|---|---|---|
| Standalone | The game from its releases, started by its own program | Nothing: everything as before |
| RecompLauncher without the file | `RECOMPLAUNCHER=1` without `RECOMPLAUNCHER_DATA` (a release from before `recomplauncher.json`) | GXNova's updates and the GameInput installer are off |
| RecompLauncher | `RECOMPLAUNCHER=1` and `RECOMPLAUNCHER_DATA` (the game's `recomplauncher.json`) | Also: the data in RecompLauncher's folder, no first run from the ISO, no save backups of GXNova's |

GXNova's modules and the modes they run in are the game's `launcher/game.h` `kModules` (usually
`gxnova::kDefaultModules`):

| Module | Standalone | Without the file | With the file |
|---|---|---|---|
| Updates (the check, Settings > Updates, Home's card) | on | off | off |
| The first run: the game's files from the ISO | on | on | off: Easy Setup and the `--prepare` step |
| "Compiling shaders" before Play | on | on | on (the step compiles them first; GXNova again after a new driver) |
| Save backups, Settings > Saves | on | on | off: RecompLauncher's own, with cloud saves |
| The Install button for Microsoft GameInput (an MSI, administrator) | on | off | off: the button opens the game's folder |
| The data of before, moved in | - | - | on |

A section that is off stays in Settings and says who does it now.

## Where the data goes

With the file, everything is in RecompLauncher's data folder (`{install}\recompdata`), in the standalone layout:
`userdata\` (DLC, mod packs, imports, caches), `logs\`, `ghwor.toml`, `ghwor_options.toml`, and `profile_store\`, the
profiles' store (saves, achievements, playtime) of this game alone. The game sets `app.user_root`, `app.log_root` and
`app.config_file` there (`src/startup.cpp`). The disc's files stay in `assets\` next to the program.

## The setup step

`GHWoRRecomp.exe --prepare --game=<ISO or folder>` runs with no window (`recomp_launcher/src/services/prepare.cpp`): it checks the
copy as the first run does (a wrong one: `wrong-input game <why>`, in the launcher's language), extracts or copies the
files into `assets\` (skipped when they are there), compiles the pipelines and writes `gxnova_prepared.toml` last. When
both are already there for this version it prints `progress 1 Already built`. RecompLauncher runs it again after each
release, without `--game` (`keeps_copy`).

## The data of before

A folder played standalone and then added to RecompLauncher starts with an empty data folder. GXNova offers once, at
the start, to bring its data in, and Settings > Saves offers it again while there is something (RecompLauncher forbids
doing it by itself): `userdata\` and the two settings files are moved in, and the shared profiles are copied (the other
games still use them; `recomp_launcher/src/services/data_import.cpp`). The answer is kept in `gxnova_data_import.toml`. The same
folder started by its own program (standalone) does not see `recompdata\`.

## Achievements (issue #24)

RecompLauncher finds a ReXGlue game's unlocks by name, `achievements\<TITLE ID>.toml`, two folders under `%APPDATA%`
and three under the game's folder. The game keeps them in the profile's folder, deeper than that in both modes, and an
installation migrated to the profiles kept its own stale copy in `userdata\achievements`, which RecompLauncher took.

- The game copies the current profile's unlock file to `<user data>\recomplauncher\achievements\41560883.toml`
  when the title launches and at each new unlock, which the SDK tells it (`IAchievementManager::RegisterUnlockCallback`,
  SDK change next-9): nothing is polled (`src/achievements_mirror.cpp`; the copy is removed when the profile has none).
  `ghwor.recomplauncher_achievements = false` turns it off.
- GXNova renames the stale copy `41560883.toml.migrated` after the migration, and at its start for an installation
  migrated before (`profiles::SetAsideOldUnlocks`).

Started by RecompLauncher (with or without the file) the SDK's own card at each unlock is off (`ui.achievement_toasts =
false`, SDK change next-10; the list, F7, stays): RecompLauncher shows its own card for every unlock it reads, and both
were shown. `ui.achievement_toasts = true` in `ghwor.toml` brings it back.

The Recomp Achievements library (instant toasts, Ranked unlocks) can use the same unlock callback: not done yet.

## `recomplauncher.json`

At the repository's root, at the top of every release zip (recomp-tools' `Package-Release`; on macOS
`installer/macos/make_app.sh`). It names the copy (title ID
`41560883`), the setup step, the saves (`{data}/profile_store`), the options file and six of its settings (window, frame
rate, V-Sync, internal resolution, antialiasing, the game's language), the Mods and logs folders. GXNova opens on Play
and writes the rest of the options from those.

**macOS.** The same file: `start` and `prepare` name `GHWoRRecomp.app` too, and RecompLauncher runs the one made for the
player's system. The file has no choices per system, so the Mac's package gets a copy without the ones that do nothing
there (DLAA, DLSS, FSR 3.1). The .app and the file are at the top of the zip, whose name says `macos-arm64`. Run with
RecompLauncher's variables on a Mac: `--prepare` with a real disc image (18 s), and the game, everything in `{data}` and
`{install}/assets`. Not run: RecompLauncher itself on a Mac.

## Turning it off

A module's modes in `launcher/game.h` `kModules`. Without `RECOMPLAUNCHER` in the environment nothing of this applies.
