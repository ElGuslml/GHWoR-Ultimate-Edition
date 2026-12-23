# The in-game highway menu

**What it is.** In a song's pause, BACK (a guitar's Star Power button, the keyboard's Backspace) opens a panel at the
window's right edge with the note highway's options: picture and its darkening, scale, width, length, perspective,
notes at the console's speed, style, opacity and the lyrics' size. The pause menu hides behind it, so the frozen
highway is seen while it changes. A card in the bottom right corner of the pause says so ("BACK · Highway").

**How it works** (`src/ingame_menu.cpp`, `local_docs/155`):
- The panel is the SDK's game menu (`rex::ui::GameMenuConfig`), drawn in the launcher's (GXNova's) look.
- Our script `ghwor_menu_pause_watch`, started by the pause (`ui_create_pausemenu`), hides the pause's menu, its black
  curtain (`pause_curtain`) and the buttons' helpers while the panel is open, and runs what the panel asks for on the
  game's thread.
- Shape (scale, width, length, perspective, the notes' speed): the script globals are made again from the settings
  (`mods::ReapplyHighway`, the group "highway" of `src/script_globals.cpp`) on the game's main thread, once a frame
  (`OnMainFrame` from `GHWoRMainFrameHook`; steps 40 ms apart join). Every highway is then reshaped in place
  (`ghwor_menu_reshape_highways`) with the game's own pieces, as when Party Play's highways change: `generate_pos_table`,
  `init_morph_targets`, `update_highway_scale`, then what `setup_highway` sets only when it makes an element (the
  sprite's width, the fade, the sidebars' sprites, the buttons with their strings and glows, the prepass) and the times
  (`morph_scroll_speed`), and the C's copies of the lanes made again: `SetGemConstants`, `ButtonCheckerInit` (the
  buttons it animates every frame), and the gems already on the highway, which keep the lane they were made on
  (`GHWoRMenuGemLanesHook` at UpdateGemPositions: each gem's ends and sizes by the ratios of the widths and heights,
  then its element placed at once through the game's own per-gem placement (the highway object's slot 16,
  `sub_82184E18`, as its per-frame update calls it), since the pause runs no game frame).
  Nothing is destroyed: the gems on the highway, the HUD and its meters stay.
- Style and opacity: the values, and each highway's color set again (action 3). The game's C keeps the highway's
  colors once a session (`sub_821E8880`, its byte `0x828B9A90`); the byte is cleared so its next call reads them again.
- Picture and darkening: NativeXRenderer's texture replacement chosen again (`highway::Reconfigure`). With
  [the players on the main menu](player-slots.md) on, the picture is that of the player who opened the panel, and a
  row has their [notes' colours](gem-colors.md); both are kept with their choices, or in the launcher's options for a player
  alone; the panel is at the left for a player whose highway is at the right.
- Lyrics' size: the lyrics highway's position and scale set (action 2).
- Each change is written into `ghwor_options.toml` at once (each key's line in place); the launcher reads its rows
  again when the game ends (`ReloadGameRows`).

**Not offered** in a song online (the song does not stop there), nor outside a song's pause.

**Earlier tries (2026-12-14):** destroying and making the highway again as Party Play does when a player changes
instrument lost the gems (a second stepper cannot make them again once the input array has dropped the notes played),
left the HUD's widgets on destroyed elements (a crash) or, detached, froze the score; and the style came back at the
next Star Power change (the C's copy of the colors). `local_docs/155`.

**How to turn it off.** `ui.game_menu = false` in `ghwor.toml`.
