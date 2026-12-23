# Players join on the main menu

**On the console.** The main menu is one player's. The others join in each mode's own screen: the band lobby
(Quickplay+, the Quest, Competitive), or during a song in Party Play.

**The option, on by default:** the launcher's Settings > General > "Players on the main menu";
`ghwor_player_slots = false` leaves it as on the console. Four places show at the bottom of the main menu:
- The first is the profile's: the controller that pressed first at the start.
- START on another controller takes the next free place. BACK held for a second opens that player's own panel, where the
  player leaves. Several panels can be open at once.
- The first player leaves too, for when someone else should have the profile. The first place then asks for START and the
  next to press it takes it, from another place as well (that player moves, and their old place is free). Until then
  nobody moves through the menu. The controller that left can join again as any other.
- In the first player's panel, the keyboard plays with that player (as always: "Controller + Keyboard") or as another
  player. Then whichever of the two was last used stays with the first player, and the other joins with its own Start.
- Everyone with a place is already in the band lobby when it opens, each in their column, and in Party Play when its song
  shows. Who joins or leaves in the lobby is in the places on the way back.
- **Each player's own hit window, notes' colours and highway picture**, in their panel. All start "as in the launcher"; X on
  a row puts it back. The hit window's row is for guitar and bass (not shown to a drum kit); Custom's values are the launcher's.
- **A player alone has none of their own:** the same rows are then the launcher's settings, saved in `ghwor_options.toml`, so
  that a later change in the launcher shows. What that player chose with others is kept for the next time there are more.
  How many play: the places on the main menu, and the game's players in a song (`in_game` and `is_local_client`), for who
  joined in the lobby (`player_choices::SetPlayers`).
- **Who plays,** a guest's first row: "Guest", or one of the launcher's other profiles. The name then shows on the card
  and in the game, and the profile keeps these choices; a guest's last until they leave. Only the name and the choices:
  saves, scores and achievements stay the first player's profile's.
- The highway menu of a song's pause (BACK) changes the picture and the notes' colours of whoever opened it; its other rows are everyone's. It opens at
  the left when that player's highway is in the right half of the screen, so as not to cover it.
- Only the first place's controller moves through the main menu and its Play menu: the game makes whoever chooses there
  its primary controller, and a guest cannot lead a band.

**How it works.**
- The SDK keeps the places (`IInputSystem::OfferPlayers`): a place is one of the console's four users, so a controller
  that joins changes users with whatever was there, and the game's own numbers follow the bar. It also draws the bar and
  the panels (`rex::ui::PlayerBarConfig`), in the look of its other dialogs.
- `src/player_slots.cpp` offers them each frame of the main menu (`src/quit_prompt.cpp` sees which screen shows) and
  writes who plays into three script globals.
- The main menu goes to Party Play by itself when nobody moves in it (`mainmenu_freeplay_timer`), and the game does not see what is
  done in the bar. So its time starts again after a panel was open or a player joined or left: never with a panel open.
- Three more of the game's scripts get a line (`src/imported_scripts.cpp`, `kPlayerSlotScripts`): `ui_init_band_lobby` joins the
  others right after the controller that opened the lobby, `create_freeplay_jump_in_event_handler` sends Party Play their
  button, and `ui_deinit_band_lobby` notes who was in the lobby before it forgets them.

**Each player's choices** (`src/player_choices.cpp`): the panel's rows are the game's (`PlayerBarConfig::rows`). A profile's
are kept in `<profile>\41560883\player_choices.toml`, written when the panel closes. The guests' names go to the SDK's
`kernel.guest_names`.
- *The hit window.* `src/hit_engine.cpp` has a config for each user and picks it as each player's frame begins
  ([hit-engine.md](hit-engine.md)), with that player's own values of the frame.
- *Whose choices a player has:* those of the controller in their player info, or with the debug menu's bot the one it replaced
  (`bot_original_controller`, as the game's `get_actual_controller`).
- *The notes' colours.* Copies of the notes' materials for each player: [gem-colors.md](gem-colors.md), "Each player's own".
- *The picture.* The game makes each highway a material of its own, all four with the same texture, and NativeXRenderer
  replaces a texture by its content. So each player's material is given a copy of the texture (`hooks/player_slots.toml`,
  `0x8250E660`) with one byte of its last block changed: four copies of the base level, 2 MB, made at the first song from
  the player's own game. Each then has a hash of its own to replace, and without a picture looks as the game's. If the
  texture is not the one we know, the log says so and every player has the launcher's picture.

**Limits.** The others are guests of the first player's profile: no saves of their own. The highway's length and shape are
everyone's. The pictures need NativeXRenderer (their row is not shown on the Xenos path) and at least one picture in the
folder. The keyboard goes back to the first player at the next start.

**How to turn it off.** The same switch: without it nothing is offered and the lines in the scripts do nothing.
