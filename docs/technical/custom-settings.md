# Custom Settings in the song list

**What.** A song chosen in the song list (green) offers **Custom Settings >** second, after Play Song, in place of
"Download Similar Songs" (which opened the store). It opens two pages:
- **Modifiers**: the game's own cheats, with the game's texts (All HOPOs, All Taps, Mirror Mode, Note Shuffle, No
  Fail, Hyperspeed, Auto Kick, Freedrum, Performance Mode, Focus Mode, HUD Free Mode, Air Instruments, Invisible
  Rockers, Color Shuffle), plus All Strums, and "Turn All Off". All HOPOs, All Taps and All Strums exclude each other.
- **Song Speed**: 50 % to 150 %, by 5.

The choices last until the game closes. Online with another player the item is hidden. **In progress:** the menus
are built; the modifiers and the speed do not change the song yet.

**How.** The panel is the game's own song-options panel; its pages are types of our own, drawn by our scripts
(`src/imported_scripts.cpp`: `ghwor_cs_*`, and the game's `songlist_options_create_menu_options` and
`ui_create_songlist_options`, whose first four items' flags are read by position). Their data and texts are globals
made at the start (`src/custom_settings.cpp`).

**Turn it off.** `ghwor.custom_settings = false` in `ghwor.toml`: the game's own song options.
