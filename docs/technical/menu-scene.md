# The 3D scene behind the menus

**Symptom.** On a MacBook Air (M5, no fan) the menus used more power than a song: the main menu 5.5 W of chip and
the lobby 5.8, against 4.4 in a song.

**Cause.** The game draws its 3D scene (the stage, the band, the lights) in every menu, also where the menu's own
art covers it whole, and in the pause, where it is frozen under a curtain that lets a tenth of it through.

**Fix.** `ghwor_menu_scene_off`, on in macOS's defaults (`src/startup.cpp`), off elsewhere until it is tried there.
Half a second after a menu opens, if it covers the scene, the game stops drawing it, with the switch the game itself
uses while it loads a venue (`SetViewportProperties`, `active`); the last picture stays where the scene was. Before
any change of menu the scene is drawn again. The lobby's four musicians are pictures of their own and go on moving.

It acts in the main menu and the menus with its art, the lobby, the song list and its options, the Rewards Tracker,
one player's results in Quickplay+, the rewards after them, and the pause. Not in the pause of an online game (the
song goes on), nor while the highway's panel is open over the pause (the highway changes behind it), nor in Party
Play or other results (not looked at).

The scripts are in `src/imported_scripts.cpp` (`ghwor_menu_scene_settle`, `ghwor_menu_scene_back`, the game's
`ui_event`) and the list of menus in `src/imported_scripts.h` (`kMenusOverScene`). To add one: look at it with the
scene hidden (`ui_clip_root : SE_SetProps struct{hide}` in `ghwor_menu_scene_settle`); nothing may turn black.

| The chip, W | Before | Now |
|---|---|---|
| Main menu | 5.5 | 2.6 |
| Its Play menu | 5.4 | 2.2 |
| Lobby | 5.8 | 3.1 |
| Song list | 4.8 | 2.0 |
| Pause | 4.9 | 1.2 |
| Results | not measured | 2.1 |

One run each on a MacBook Air M5, six to ten seconds a menu.

**Status.** Built and measured on macOS. Checked: the pause looks the same before and after the scene stops, opening
and closing the highway's panel over it, resuming, a whole song with its results, rewards and way back to the song
list (no late frame in 11,658), a list of two songs (the stage is back with the second one), and quick moves between
menus filmed at 60 FPS (no frame with the scene in view). A player's test is to come, and a first try on Windows,
whose menus draw the same hidden scene.

**To turn it off:** `menu_scene_off = false` under `[ghwor]` in `ghwor.toml`, or `--ghwor.menu_scene_off=false`.
