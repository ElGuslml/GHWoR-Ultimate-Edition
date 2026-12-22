# The game's own venues switched off

**Status: played (2026-12-20, branch `feat/lobby-choices`).** All on by default.

## What it does

The launcher's **Customize > Stage** lists the game's thirteen venues under a **GH WoR** group that folds, a switch
each (`ghwor_venues_off`, their LevelZones keys, `|` between them). A venue switched off:
- is not in the band lobby's venue list, nor in Party Play's pause menu;
- is never picked by the game itself: its venue at the start, the lobby's default, Party Play's changes, the random
  venue of an online host.

The Quest is not changed, and a venue another player picks online is played.

## How

The game asks the script `is_venue_unlocked` (the venue's entry in `LevelZones`, the save's unlock tag) in every one of
those places: `band_lobby_build_select_venue_submenu`, `band_lobby_pick_default_venue`,
`freeplay_pause_generate_entries_venue`, `ui_create_freeplay` and `quickplay_choose_random_venue`. Our version
(`src/imported_scripts.cpp`, always loaded) answers false for a venue in the global `ghwor_venues_off`, which
`src/venues.cpp` makes at the start from the setting.

The thirteen venues are `LevelZoneArray`'s entries without `debug_only`. Their names are the same in every language.

If every venue of the game is switched off and no imported venue is on, the lobby would have no venue: the game then
keeps all of them, with a warning in the log.

An earlier try (branch `feat/quickplay-venues`, 2026-11-27) only took them out of the random venue.

## Turning it off

Switch the venues on again, or set `ghwor_venues_off = ""` in `ghwor_options.toml`.
