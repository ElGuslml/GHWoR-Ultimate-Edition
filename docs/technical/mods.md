# The Mods tab: the note highway, its pictures, the note effects, the crowd, two sounds, custom textures and mod packs

**Status (2026-11-17):**
- The highway, the crowd and the two sounds: played by Gustavo.
- The highway's pictures (one, or a random one at each song) and the see-through highway: built and checked in songs
  with the keyboard; his test to come.
- The launcher's **Mods** tab (launcher 3.30.0, Gustavo's "mods-galeria" mockup): sections **Highway**, **Stage**,
  **Sound** and **Tools**; the Highway section has the pictures' gallery and a preview drawn from the game's own
  textures. Checked in a scratch install (Spanish); his look to come.

Every option is off by default, which means the game is as on the console, and each one applies when the game starts.

| Row | cvar (`ghwor_options.toml`) | Values |
|---|---|---|
| Highway scale | `ghwor_highway_scale` | 40-120 % in steps of 5; 100 = the console's |
| Highway width | `ghwor_highway_width` | 50-120 % in steps of 5; 100 = the console's |
| Highway length | `ghwor_highway_length` | 100, 125, 150 or 170 %; 100 = the console's |
| Highway perspective | `ghwor_highway_perspective` | 25-150 % in steps of 25; 100 = the console's |
| Highway style | `ghwor_highway_style` | `"original"`, `"dark"` |
| Highway opacity | `ghwor_highway_opacity` | 30-100 % in steps of 10; 100 = the console's |
| Folder (pictures) | `ghwor_highway_folder` | a folder; the launcher's default is `Highways` in the game's user data folder |
| Image | `ghwor_highway_image` | `""` (the game's own), a file of the folder, `"<random>"` (one at each song) |
| Random among | `ghwor_highway_random_from` | `"all"`, `"favorites"` (`ghwor_highway_favorites`, names separated by `\|`) |
| Note colors ([gem-colors.md](gem-colors.md)) | `ghwor_gem_colors` | `""` (the game's), a profile's file in `GemColors`, or a set of the disc (`"<pink>"`) |
| Dim bright pictures | `ghwor_highway_dim` | `"off"`, `"auto"`, `"90"`-`"40"`; each picture's own in `ghwor_highway_image_dims` (`name:value`) |
| Infinite front-end (Hit window, Custom; [hit-engine.md](hit-engine.md)) | `ghwor_infinite_front_end` | `false`, the console's; `true` on |
| Center the window on the buttons (Hit window; [hit-engine.md](hit-engine.md)) | `ghwor_hit_window_centered` | `false`, the console's; `true` judges each note 16 ms earlier |
| Show the hit window (Hit window; [hit-engine.md](hit-engine.md)) | `ghwor_hit_window_band` | `false`; `true` draws the band |
| Sustain drop leniency (Gameplay) | `ghwor_sustain_leniency_ms` | 0-200 ms in steps of 5; 0 = the console's |
| Crowd | `ghwor_crowd` | `true`; `false` hides it |
| Note effects: hit burst, Star Power burst, sustain sparks, open note and kick wave | `ghwor_fx_hit_burst`, `ghwor_fx_star_power_burst`, `ghwor_fx_sustain`, `ghwor_fx_open_note` | `true`; `false` hides it |
| Whammy sound effect | `ghwor_whammy_sound` | `true`; `false` keeps the pitch |
| Lower the track on a miss | `ghwor_miss_lower` | `true`, the console's; `false` never lowers it |
| Instrument volume on a miss | `ghwor_miss_volume` | 0-100 % in steps of 10; 0 = muted, the console's |
| (no row) Custom textures | `native_x_renderer_texture_replacements` | a folder, `"textures"` next to the game (macOS: next to the .app) |

**How:** each option changes the game's own script data in memory when the game starts, before the game first reads
it (`src/mods.cpp`, through `src/script_globals.cpp`). The game then does the rest with its own code: the multiplayer
highways' scaling, the highway's geometry, and a cheat.

## Highway scale

- **What it does:** the whole highway is smaller or larger, all of it in proportion. It shrinks or grows toward the
  middle of the screen's bottom edge (the strike line moves down as it shrinks), and the gems, sustains, sidebars, rock
  meter, Star Power meter, the strike line's effects and how far a held button rises scale with it.
- **Who it affects:** every player. With two to four players the game's own shrinking comes on top.
- **How:** it multiplies the highway's sizes in `highway_guitar1` (height, top width, gem, sustain, beat line, sidebar,
  button, string and meter scales, fade and depth mask borders) and the three globals in pixels beside it
  (`neck_lip_add`, `neck_lip_base`, `nowbar_glow_pos`). The game builds the position table, and from it everything
  else, out of those values.
- **Why the bottom edge:** with the strike line kept at its height, a small highway showed more of its wide part below
  the line than the console does: it looked steeper than the chosen perspective, and higher up.
- **The effects** have sizes of their own, scaled one by one: the sprites and particle systems the scripts make (Star
  Power, band moments, revival, the Quest characters' flaming rails, the open note's wave: `src/highway_effects.cpp`),
  a hit's burst (`NoteFX`), a sustain's flash, and the sparks' particle definitions. The beams up the middle (Star
  Power, band moments, revival) are moved with the strike line too: the scripts place them from the screen's top, so on
  a small highway Star Power's stood in the air above it (seen at 65 %, fixed 2026-12-22).
- **The sparks at the screen's bottom with two to four players:** with a scale or a width other than 100 % a hit's sparks
  were below the frets (some 60 px at a width of 70 %). The game shrinks the buttons' container then and gives the
  sparks a place already multiplied by it; the correction measured it from the strike line's full height
  (`ScaleHitBurst`; played with two players).
- **The kick's wave floating up (issue #29):** at any scale but 100 % the drums' kick wave rose higher and higher
  through a song, at 60 FPS as at 144. A script can hand an effect the same params at every call (the wave's friction is
  a vector at one address of the game's image), and the scale was applied where the values were: 1.1 times again at
  each kick (its friction 10, 11, 12.1 ... 38 by the fifteenth). Each value changed is now remembered with what it was,
  and scaled from that once (`StoreOnce`); measured at 110 %: the friction stays 11 and the speed 0.275 over 350
  waves, and the wave stays on the strike line as at 100 %.
- **Why not the game's multiplayer scaling:** the first version changed the one-player row of `highway_scale_chart`. That
  cuts the far end off and narrows the highway again: at 40 % the strike line was 24 % of its width and the gems were
  stretched.
- **Small sizes:** a note takes the same time over a shorter highway, so it looks slower (0.4 of the console's speed
  on screen at 40 %); the game's Hyperspeed makes up for part of it. The meters shrink with the highway.
- **Not yet checked in the game** (2026-12-13): the effects at the scale, the bottom anchor, and two to four players.

## Highway width

- **What it does:** the highway is narrower or wider at the same height. The gems, buttons (and how far they rise on a
  long note), sustains, strings and the strike line's effects shrink or grow evenly with the lanes, so nothing is
  squashed. The rails keep their thickness and move with the edges; the rock meter and the Star Power meter keep their
  size.
- **Who it affects:** every player. It multiplies the scale's sizes of what sits in the lanes: `highway_top_width`
  (the bottom follows), the gem, button, sustain and string scales, the rails' length (their slope changes), the
  effects and the sparks' definitions.
- **Why:** the uniform scale leaves the strike line wider than the game's own multiplayer scaling did at the same
  percentage (at 50 %: half the width, against a third).
- **Not yet checked in the game** (2026-12-13).

## Highway length and perspective

**How the game draws the highway:** in 2D, from its far end at y = 305 to the strike line at 655 of the game's 720,
160 px wide at the top and 512 at the bottom. `GeneratePosTable` (`sub_82182EA8`) cuts it into rows:
- The rows are linear in time. A note crosses the 1024 visible rows in `scroll_time - destroy_time`: 1.5 s on Expert.
- Their heights follow h[i] = (h[i-1] · `perspectivefact`)^`perspectiveexp`, which is ln h[i] = A (e^i − 1).
- The near rows are 9.4 times the far ones, and the width shrinks with the square root of that, as a real camera's
  would.
- Everything at the far end follows the top width: the gems' scale, the beat lines, the sustains.

**Highway length:**
- **What it does:** each note shows up that much earlier. On Expert a note normally shows 1.5 s
  before it is played; at 150 %, 2.25 s.
- **How the extra time is drawn:** the console's highway continues beyond its far end in its own perspective. The
  console's part stays exactly where it was (the rows of the longer time are the console's rows extended), and every
  note reaches the strike line at the console's speed. So at 100 % perspective, 170 % only adds 61 px: the far end is
  at y = 244, 98 px wide, and the extra notes are small and come from far away.
- **What does not change:** the timing to hit the notes.
- **Who it affects:** every player. With two to four players each row of `highway_scale_chart` is changed the same
  way.
- **The time:** every difficulty's `scroll_time` and `destroy_time` are multiplied by the length. That is exact with the
  Hyperspeed cheat too.

**Highway perspective:**
- **What it does:** the projection's compression times p. Below 100 % it is flatter, as seen from higher: the far end
  is wider and its notes are larger. Above 100 % it is steeper.
- **What follows it:** the top width a camera gives with that compression, and the far end's sizes with it. The bottom
  stays the console's.
- **With the length:** a flatter perspective gives the longer part more of the screen. At 50 % with 170 %, the far end
  is at y = 176 and 195 px wide.
- **The notes' speed on screen:** a note takes the same time to cross the highway, but the rows near the strike line
  get shorter below 100 % and taller above it, so the notes arrive slower or faster in pixels:

  | Perspective | 25 % | 50 % | 75 % | 100 % | 125 % | 150 % |
  |---|---|---|---|---|---|---|
  | Speed at the strike line | 0.44 | 0.60 | 0.78 | 1 | 1.24 | 1.51 |

  The highway scale multiplies it too (0.9 at 90 %). The game's Hyperspeed (band lobby, the player's extras) makes up
  for it: on Expert its levels 1 to 5 are 1.25, 1.40, 1.58, 1.82 and 2.14 times the speed. With 75 % perspective and
  90 % scale, level 5 arrives at 1.51 times the console's speed, between the console's levels 2 and 3 (a player's
  report of 2026-11-19: "Hyperspeed does nothing").

**Notes at the console's speed** (`ghwor_highway_keep_speed`, off by default; the switch under the perspective in the
launcher, locked at 100 %):
- **What it does:** the times on the highway (every difficulty's `scroll_time` and `destroy_time`) are multiplied by
  the perspective's speed above, as the length multiplies them by its factor. The notes reach the strike line at the
  console's speed, and the Hyperspeed keeps its levels' ratios.
- **The cost:** below 100 % each note shows for less time. On Expert: 0.67 s at 25 %, 0.90 s at 50 %, 1.18 s at 75 %,
  1.86 s at 125 %, 2.26 s at 150 % (1.5 s on the console). The length gives it back: 75 % with 125 % length is 1.47 s.
- **What does not change:** the highway's picture keeps its look (its tiling follows the length only) and moves with
  the notes; the scale is left out (it shrinks the gems with the highway).
- **Two to four players:** one factor, the one-player highway's (the time is one per difficulty). Their highways' own
  perspectives make their notes 4-7 % faster than the console's at 75 %.
- **The log:** `[mods] highway perspective 75 %: the notes reach the strike line at the console's speed
  (ghwor_highway_keep_speed: the times on the highway x 0.784, 1.18 s on Expert instead of 1.50)`, or with the switch
  off `... at 0.78 of the console's speed`.
- **Checked** (2026-11-19, the bot in a Quickplay+ song on Expert): 75 % off and on, 25 % and 150 % on, 75 % on with
  150 % length; every note hit, 0 errors.

**Limits:**
- The far end stays below y = 50, also with the scale. A length that does not fit is shortened, in steps of 5 %, and the
  log says so: `[mods] highway length 170 % with perspective 25 % and scale 120 %: 155 %, the most that fits`.

**The first version (2026-11-17)** made the highway taller and multiplied only `scroll_time`. The highway looked as
seen from above, its far end too wide, and the notes came about 18 % slower at 150 %, because the crossing time is
`scroll_time - destroy_time`.

## Highway style

- **Dark** is the community's black highway. It changes `highway_normal` (the highway's color, a multiplier on its
  picture) from `[255 255 255 255]` to `[0 0 0 255]`, and `highway_starpower` (the color it returns to in Star Power
  after a miss) from `[64 255 255 255]` to `[64 0 0 255]`.
- **A see-through highway is its own option** (below), and combines with either style.

## Highway opacity

- **What it does:** below 100 %, the venue shows through the highway. The notes, the lines and the sidebars stay
  opaque.
- **How:** the alpha of `highway_normal`, `highway_starpower` and `highway_pulse` (a miss's flash) is set to the
  percentage.
- **The cut-out:** `create_highway_prepass` draws a highway-shaped sprite into the venue's viewport before the venue
  (its window has `viewportrenderpre`, the one script that names it), so nothing of the venue was drawn under the
  highway. A hook where a window element reads that property (`0x82581C7C`, the flag at +604) clears it for these
  windows, and the venue is drawn whole. Checked at 60 %: the floor and the band show through it.
- **Changed during a song** ([the in-game menu](ingame-menu.md)): the sprite's draw object has a copy of the window's flag,
  taken when the sprite is made (`sub_824BB3E8`: `[[sprite + 584] + 40] + 28`), and each draw goes by the copy
  (`sub_824D82F0`). `UpdateHighwayCutout` writes both; before it, the highway stayed black until the song was restarted.

## The highway's pictures

- **What it does:** your own picture on the note highway instead of the game's, from a folder (any size, stretched
  over the highway; PNG, JPEG, BMP or TGA). One picture, or **Random**: a different one at each song, from all of them
  or the favorites. **Dim bright pictures** darkens them toward black so that the notes stand out: for every picture,
  or each one its own (the gallery's Y). Automatic darkens a picture as much as it is bright (its average luminance
  brought down to 0.20, never below 35 % brightness). NativeXRenderer only.
- **How:** `src/highway_images.cpp` asks NativeXRenderer to draw the picture instead of the highway's texture
  (`38E266C86DB5FC0C`) through its D177 `ReplaceTexture`, decoded on a worker thread and darkened there. A song's
  start is `GeneratePosTable` (`sub_82182EA8`, a hook at its entry), which the game calls for each player's highway
  as a song starts: the first call after 3 seconds without one changes a random picture, and the next one is preloaded
  while the song plays.
- **The launcher:** Mods → Highway → Background. Folder (A: a list, open it in Explorer or change it), Image (A: the
  gallery), Random among. The
  gallery lists All (Original, Random, the pictures by name), Favorites and Recent (LB / RB); X marks a favorite, Y
  sets the picture's own darkening, A uses it. The preview at the right draws the highway animated with the game's
  own textures, read from the installed game (`data/compressed/ZONES/z_in_game.pak.xen`, its
  `pak\highway\basic_gems\basic_gems.tex`), with the length, perspective, scale, style, opacity and darkening
  chosen. No file of the game ships with the launcher.
- **What the preview draws** (`kHighwayScene` in `launcher/game.h`; the launcher's `highway_scene.cpp` and
  `highway_render.cpp`): the game's own sprites in its order, with its materials' math, from its scripts
  (`guitar_highway.qb`, `guitar_events.qb`, `guitar_starpower.qb`) and checked against captures of its frames. A loop of
  16 seconds whose notes are all hit; the Note effects rows hide their part. Left out: the HUD, the venue, the hit
  window's band and the stars that fly off as Star Power starts.
- **Moving the game:** the default folder is written whole; a launcher in another place that finds it gone uses its
  own default.

## Crowd

- **What it does:** off, the crowd is hidden during songs.
- **What stays:** the venue, the band and the lights, and the crowd's cheering.
- **How:** through the game's own Soundcheck cheat. At each song's start, `start_gem_scroller` passes
  `$cheat_soundcheckmode` to `options_cheats_set_soundcheck`, and that global is read as 1 in that script. That script
  then calls `hide_crowd_models`, which hides the 2D crowd and sets the 3D crowd's visibility mask to 1.
- **What else sees it:** the global itself keeps its value (-1), so no other script sees the cheat.
- **Why not `disable_crowd`:** that global, which practice mode uses, crashes the game here. The venues' crowd objects
  expect the 3D crowd system that it leaves out.

## Imported venues' brightness (Mods > Stage)

- **What it does:** each game's imported venues get a **Brightness** row, the first under the game's venues. It goes
  from 80 to 200 % in steps of 10; 100 % leaves them as converted. It was asked for GH Metallica's dark venues.
- **What it changes:** the venue's 3D picture: the stage, the band and the crowd. The highway and the HUD are drawn
  after it and do not change.
- **How:**
  - The launcher writes `imported_venue_brightness_<game>` (`ghm`, `gh5`, `bh`, `ghvh`).
  - `src/imported_venues.cpp` gives each of that game's zones a `brightness` in `imported_venue_colors`. A GH
    Metallica or GH Van Halen venue also gets its own game's screen saturation (0.6) there. Neither game has a tone map
    LUT, so their venues are drawn without WoR's (`tone_map=none` in the definitions).
  - `Venue_ScreenFX` (`src/imported_scripts.cpp`) puts WoR's `Brightness___Saturation` screen effect (`bright_sat`)
    on with them. That effect is off in WoR's own venues and is turned off again in the next WoR venue.
  - The effect multiplies the colors, so black stays black. The camera's white flashes and black fades use the same
    effect and give its values back afterwards.
- **Why the venues look darker than in their own games:** those games add a strong bloom. With Settings > Effects >
  Bloom off, a venue loses that glow. With WoR's bloom on, Meadowlands' average brightness was GH Metallica's (43 out
  of 255, against 13 with bloom off).
- **Turning it off:** 100 %.

## Imported venues' cameras

- **Symptom:** with WoR's songs, some shots in GH Metallica's venues were blocked by the venue's props or showed the
  outside of the venue.
- **Cause:** WoR's songs ask for camera arrays that GH Metallica's and GH Van Halen's venues lack: the across-stage
  shots, the vertical moves in front of and behind the stage, and the outro's `no_flyby`. For a missing array the game
  takes WoR's generic one (`default_cameras_*`). Those cameras are placed for WoR's stage: a telephoto 10.5 m from the
  guitarist or 8.2 m from the singer, and fixed spots of WoR's stage. Every WoR song uses them, about 17 s a song. The
  songs also ask by type for stage shots that the other games' venues name only; the game then took the array's first
  camera.
- **Fix** (`src/imported_scripts.cpp`, our `CameraCuts_SetArrayPrefix` and `imported_camera_request`): in an imported
  venue every request goes to the venue's own nearest camera:
  - a missing array becomes the member's stage shot (across stage) or the venue's long and stage shots (vertical
    moves, `no_flyby`);
  - a type the venue names only is taken by its name;
  - the rest goes to the next nearer shot.
  `Cameras_NonStandardCloseups` (a member at another instrument) stays WoR's, as in WoR's own venues.
- **Only the venue's cameras** (always on; not in GH5's and Band Hero's venues, below): each member's mocap cameras
  (the `_c01` / `_c02` of whatever the member plays) were made for their own game's stage. They become the venue's
  close-up or stage shot of the same member.
  This applies only to the song's own camera notes. A transition's cameras stay, for example the celebration after a
  song. An imported song's motion capture cameras stay too: GH Van Halen's and GH Metallica's songs with their own
  capture (those whose song list entry names a `mocap_anim_pak`, the community's GH Van Halen export among them) and
  every clip our importer converts from the old format. When such a clip plays, it marks the members it fills
  (`imported_mark_capture_clip`). Those cameras then go to the venue's own camera of the same name. The drummer's clips
  of GH Metallica's songs play his own capture cameras on his mocap cameras.
- **The band moments' cameras are never replaced** (2026-12-09). A moment camera is a clip's own camera, animated on
  the members' start nodes, and only a clip played in the song makes it valid. Replacing them took away every song's
  special shots in an imported venue, for example Kung Fu Fighting's.
- **GH5's and Band Hero's venues keep the members' mocap cameras** (`imported_venue_member_camera_zones`,
  `src/imported_venues.cpp`). Those games play them there with the same loops and cameras as WoR. Replacing them took
  away about a fifth of their songs' shots, a third of 7 Things'. Only one is still replaced: a capture member's
  camera that the clip has no animation for, as in WoR's own venues.
- **Turning it off:** there is no launcher row. `ghwor_imported_venue_own_cameras = false` in `ghwor.toml` brings the
  members' mocap cameras back in every imported venue. The missing-camera rule has no switch.

## Imported venues: black props

- **Symptom:** in venues from GH World Tour some encore props were black shapes: the octopus's arms at Ozzfest, the
  Ferris wheel at Strutter's Farm. The props of nine more World Tour venues, one of GH Metallica's (Hammersmith Apollo's
  hand) and one of GH Van Halen's (Holland's Frankenstrat) have the same cause.
- **Cause:** their textures were right, but no light reached them. An object is lit by the lights of its light group. The
  importer renames these games' group `none` to `imported_none`, because in WoR a light of the group `none` lights
  everything. The props take their group from their profile, and for World Tour's props that is one of WoR's own data
  (`Profile_Ven_*_Obj`), which still said `none`.
- **Fix** (`src/imported_venues.cpp`, `GHWoRPropLightGroupHook` and `GHWoRPropLightGroupAgainHook`): when the game reads
  the light groups of a venue prop (`object_type = stage`) while one of these venues is loaded, `none` becomes
  `imported_none`. WoR's own venues are left alone (two of them use the same cauldron as Will Heilm's Keep). No new
  import is needed.
- **Turning it off:** there is no launcher row. `ghwor_imported_venue_prop_lights = false` in `ghwor.toml`.
- **State:** seen in the game at Ozzfest and Strutter's Farm.

## Imported venues: the band moments that need room

- **Symptom:** some of WoR's songs lost their special scenes in an imported venue, though they played in WoR's own
  venues. Bohemian Rhapsody lost its opening (the band's four faces singing) and its operatic section.
- **Cause:** a clip can name venue flags; `Band_PlayClip` drops it when the venue does not enable one of them
  (`is_moment_flag_enabled`). WoR's zones enable them in a global of their own, `venue_moment_flags`: `OutsideNode`
  (the band gathered at one member's start node) in seven zones, `VenueInteraction` (the Final Battle's Ampzilla) in
  eight. No other game's zone has that global. 423 clips of 67 of WoR's songs name `OutsideNode`.
- **Fix** (`src/imported_scripts.cpp`, our `is_moment_flag_enabled`): an imported venue enables `OutsideNode`, as
  WoR's own stages do. `VenueInteraction` stays off.
- No switch.

## Imported songs: GH Metallica's tenth moment camera

- **Symptom:** in Seek & Destroy (GH Metallica) the camera that follows the bassist's spin stayed still on the floor by
  the drum riser.
- **Cause:** a clip's camera plays on a lock target named from its slot: `moment_cam_lock_target` plus `_0` and the
  slot + 1 (`Band_PlayClip_New_CFunc`). The tenth slot became `_010`, a target that does not exist (they go `_01` to
  `_10`). WoR's own clips never use the tenth slot; GH Metallica's `secondary_cameras` do.
- **Fix** (`GHWoRMomentSlotNameHook`, `hooks/imported_songs.toml`): the tenth slot's name is written `_10`.
- No switch.

## Imported venues: normal and encore stage

- **Symptom:** every imported venue played the stage it has after its career encore. GH Metallica's Tushino Airfield
  showed three video screens instead of the Soviet and American flags of its own Quickplay.
- **What it does now:** a venue whose encore changes the stage is listed twice in the lobby's venue menu, for example
  "Tushino Airfield" (the normal stage) and "Tushino Airfield (Encore)" (the stage after the encore, with the encore's
  animation at the first song when Mods > Stage's switch is on). These venues have both: 7 of GH Metallica's, GH Van
  Halen's London, all of GH5's and 7 of Band Hero's.
- **How:** the converter writes `encore=1` when nodes of the venue are made or killed on the encore's progress flags
  (`LS_ENCORE_PRE` / `POST` / `POST2`). `src/imported_venues.cpp` adds a second LevelZones entry, `<id>_encore`, that
  loads the same zone. The encore checks of `src/imported_scripts.cpp` follow the chosen entry (`$current_level`), not
  the zone. Going from one entry to the other loads the zone again: the encore's animation moves and breaks parts of
  the stage (Meadowlands' light arms fall). `start_gem_scroller` and `ensure_current_venue_is_loaded` reload the venue
  only for another zone, and our `Load_Venue` then unloads it and loads it again. The choice is not saved, and online
  play shows no imported venue.
- **Tushino's orchestra:** GH Metallica turns `LS_ENCORE_POST2` on, not `LS_ENCORE_POST`, for No Leaf Clover at
  Tushino, its career encore song. That flag makes the S&M orchestra and the second flags. `LS_ENCORE_POST`'s three
  screens never show in its career. WoR has no such flag:
  - our `Load_Venue` makes it before a zone loads;
  - the converter writes `encore_flag=LS_ENCORE_POST2` for a zone with nodes on it;
  - that zone's encore entry has POST2 in place of POST (`imported_venue_encore_post2`).

  The songs after the encore, and the first one with the encore's animation off, open the hangar doors in front of the
  orchestra through `z_tushino_imported_RestartEncore_TransitionSetup`. The converter writes that script into the
  zone's own QB file, and our `Transition_Play` runs any `<zone>_imported_<type>_TransitionSetup` after the zone's own.
- **GH Metallica's stage gear:** its venues make some nodes from flags GH Metallica sets at every song and WoR never
  makes: the opening act's amplifiers (`ls_perf_openingact`, eight venues) for a song that is not Metallica's, and
  Meadowlands' and The Forum's stage monitors (`ls_perf_standard`). Our `Load_Venue` makes the flags and our
  `Progression_SetProgressionNodeFlags` sets them; a Metallica song is one whose artist is "Metallica". The stage in
  the round (cables, eight mic stands and James's acoustic guitar on its stand) is for six songs (Battery, Creeping
  Death, For Whom the Bell Tolls, Master of Puppets, Seek & Destroy, The Unforgiven) and only in those two venues, as in
  GH Metallica. It never appeared up to 2.2.0: the importer did not write the venues' `in_the_round=1`
  ([#48](https://github.com/ElGuslml/GHWoR-Ultimate-Edition/issues/48)). The game now also knows the two by name, so
  nothing has to be imported again.

## Imported venues in Party Play

- **Symptom:** Party Play's pause menu (Options > Venue) listed only WoR's venues the profile's Quest had unlocked (two
  in a new save: CBGB's and Metallic Lab); the imported ones were missing, though the lobby had them.
- **Cause:** `freeplay_pause_generate_entries_venue` walks `LevelZoneArray`, which never holds an imported venue (they
  are kept out of it for the save's checksum).
- **Fix** (`src/imported_scripts.cpp`): with imported venues the menu opens a games level first, as the lobby's: "GH WoR"
  (the game's own list) and each game with venues switched on, each opening its list (encore entries too). Choosing one
  is the game's own change (`freeplay_change_venue`: the song again in that venue). Two menu states of ours are added
  to `freeplay_menu_states`; `create_freeplay_menu` scrolls them as its venue list. Each player's level is kept in
  their own menu stack.
- **Not changed:** WoR's venues still unlock through the Quest, in the lobby and here alike; Party Play's own venue
  changes every few songs still pick among WoR's.
- **Turning it off:** it is there only with imported venues (DLC > Import).

## DLC > Import: switching off a song, a venue's encore stage or a highway (GXNova)

- **What:** a game's page in the launcher's DLC > Import switches off each imported song, each imported venue's encore
  stage and each imported highway picture; its card switches off everything the game brought.
- **How:** the launcher writes three lists, read when the game starts.
  - `imported_songs_off` (song names: `dlc451|dlc468`): `src/imported_characters.cpp` makes the global
    `imported_songs_off`, and our `is_song_downloaded` (`src/imported_scripts.cpp`) answers "not downloaded" for them,
    so the song list, the setlists and online play leave them out. The files stay in the DLC folder.
  - `imported_venue_encores_off` (venue ids): `src/imported_venues.cpp` lists such a venue once, on its normal stage
    (no "(Encore)" entry).
  - `ghwor_highway_hidden` (picture names): `src/highway_images.cpp` leaves them out of a random choice; a hidden picture
    chosen gives the game's own highway. The launcher's gallery leaves them out too.
- **Turn it off:** switch the item on again, or empty the line in `ghwor_options.toml`.

## Imported venues: the zone heap

- **Symptom:** a venue whose zone file was larger than WoR's own largest (GH Metallica's The Ice Cave with WoR's crowd
  sounds, 33.9 MB) crashed the game at startup, so the converters left that venue's crowd silent.
- **Cause:** the game loads a venue into heap_zones (31.88 MiB), which holds one slot as large as the largest zone
  file and must keep 50 KB free.
- **Fix** (`src/game_memory.cpp`, `hooks/game_memory.toml`; see [game-memory.md](game-memory.md)): heap_zones gets 4 MiB more when the game creates
  it (35.88 MiB; the engine's own Windows build has 36 MB), taken from the game's other memory. The converters allow
  zone files up to 37,046,272 bytes. The game leaves out an imported venue whose file does not fit, with a warning in
  the log, instead of crashing.
- **Turn off:** `ghwor_zone_heap_extra_mb = 0` (0-16) in `ghwor.toml`. A venue converted for the larger heap is then
  left out.

## Infinite front-end (launcher 3.38; since GXNova a row of Customize > Hit window, set by its preset: [hit-engine.md](hit-engine.md))

- **What it does:** as in YARG, a hammer-on, pull-off or tap note fretted before it reaches the hit
  window counts as soon as it enters it. A HOPO still needs the note before it hit; a missed note or an overstrum
  clears it, so after a miss the fret is pressed again. Strummed notes are not changed.
- **How** (`src/gameplay.cpp`, `hooks/gameplay.toml`): a player's input in each frame (`sub_82180BA0`) makes a hammer
  candidate only when the frets held differ from the last frame's (player + `0x180D8`), and the notes take it only
  inside their window. Once the frets changed since the last hit or miss, each frame without a strum is made one with
  a change at `0x821814E4`; the game's own checks then build the candidate from what is held. A hit (`0x82181AB8`), a
  miss (`0x82180ED8`) and an overstrum (`0x82181DD8`) end it. Guitar Hero III's code (GH Aerosmith's `sub_821235E0`)
  has the same rule as Warriors of Rock: the players' "GH III infinite front-end" is not in it.

## Sustain drop leniency (launcher 3.38, Mods > Gameplay)

- **What it does:** a sustained note's fret let go is still held for that long.
  A sustain let go a moment early to reach the next note, or a fret lifted for an instant, is not dropped; pressed
  again within it, the sustain goes on; a sustain that ends within it counts as held to the end.
- **What it costs:** while a fret is forgiven the sustain scores as if held, at most the leniency's length each time.
- **How** (`src/gameplay.cpp`, `hooks/gameplay.toml`): a player's sustain in each frame (`sub_8218ED00`) reads the
  frets held and then ends each sustaining fret not held and, when what is held is not the note, the whole sustain.
  At `0x8218EFC8`, before both checks, the hook adds the sustaining frets let go less than the leniency ago. The open
  note needs no fret and is left out.

## Note effects (launcher 3.37)

- **What it does:** each switch hides one of the effects on the strike line; the notes, their points and the sound do
  not change.
  - **Hit burst:** the flames and sparks of each note hit.
  - **Star Power burst:** the blue burst of each hit while Star Power is on.
  - **Sustain sparks:** the sparks while a sustain is held, and a bass's open sustains' glow.
  - **Open note and kick wave:** the wave across the strike line on an open note or a kick.
- **How** (`src/note_effects.cpp`, `hooks/note_effects.toml`):
  - The bursts: `NoteFX` (`sub_821E63A8`) leaves right after reading `star`, before it emits, as it does after a reset.
  - The sparks: `WhammyFXOn` (`sub_821E6A20`) sees an empty pattern in its loop over the held frets, so no fret's
    effect starts.
  - The waves and the bass's open sustains: `Create2DParticleSystem` (`sub_822B78E0`) answers 0 for their materials
    (`mat_particle_kickhit_*`), as it does when its 44 systems are in use.

## Whammy sound effect

- **What it does:** off, the whammy bar no longer bends a held sustain's pitch.
- **What stays:** the bar still wobbles the note on the highway and still fills Star Power on Star Power notes.
- **How:** the whammy's work on a sustain (`sub_8218C8A8`, called only while a sustain is held) gives the audio manager
  the bend at `0x8218CB3C`. That is `sub_820D6CE0`, which sets the stream's pitch to the lowest of its players'
  values, starting from 1.0. Off, a hook gives it 1.0.
- **Not affected:** a remote online player's bend (`SongAudioSetWhammy`).

## Instrument volume on a miss

- **What it does:** when you miss a note or strum without one, the game mutes your instrument's track until your next
  hit. This keeps that much of it instead: 0 % mutes as on the console, 50 % halves it, 100 % keeps it as it was.
- **Which instruments:** guitar and bass. The drums mute through other code and are not changed.
- **How the game mutes:** the miss scripts (`GuitarEvent_MissedNote`, `GuitarEvent_UnnecessaryNote`) set the player's
  volume to 0 and call `UpdateGuitarVolume`. For each player that calls `sub_820D2A88`, which ramps the player's
  stream to its "on" or "off" target in 0 or 0.02 s.
- **How a miss is told from the game's other mutes** (a Freeplay player sitting out, practice, the first note's window,
  which use the same calls):
  - the last script to read a global on that thread is a miss's script (`src/script_globals.cpp`'s last reader);
  - and the player was on until then.
- **What the hook then does:** the function computes the "on" target, and the target is multiplied by the percentage
  with the console's 0.02 s ramp. The run showed 1.084 → 0.542 at 50 %. The game's scripts still see the volume at 0,
  so the next hit brings it back as on the console.
- **Limit:** with two players on the same part, which share its track through a crossfade table, only 100 % changes
  it.

## Custom textures (NativeXRenderer)

- **What it does:** an image named after one of the game's textures is drawn in its place. It works with NativeXRenderer only (its
  D176 and D-next-10).
- **Where the images go:** in the `textures` folder of a mod pack (below), or in the `textures` folder next to the game.
  Subfolders are searched too. For the same texture, a later pack's image wins over an earlier one's, the folder next to the game
  over every pack, and a picture of the highway gallery over all of them.
- **The name:** the texture's hash, 16 hexadecimal digits, then anything. For example `38E266C86DB5FC0C my
  highway.png`.
- **Formats:** `.dds`, `.png`, `.jpg`, `.jpeg`, `.bmp` and `.tga`. A DDS may be BC1 (DXT1), BC2 (DXT3), BC3 (DXT5), BC4,
  BC5, BC7 or 8-bit RGBA, with its mips. It is the best choice for a pack: it takes a quarter to an eighth of a PNG's
  video memory and loads at once. Images of any size work; the original's proportions keep the picture's.
- **The colors:** an image is what the screen shows, whatever order the game keeps the texture's channels in. Up to 2.2.0,
  textures stored as 8_8_8_8 or 1_5_5_5 (the fret bars, some guitars) showed red and blue swapped.
- **Which textures:** every flat one: colors, normal maps and one or two channel ones. A gray texture takes the image's red as its
  gray. A normal map is a BC5 file with X in red and Y in green, or any image with them there. Cube and 3D textures are
  drawn as the game's.
- **The alpha** means what it means in the original: opacity in most, a mask in others. The console's highway has an edge mask in
  it (0 inside, bright at the sides); an image without alpha draws as expected there.
- **The note highway's texture is `38E266C86DB5FC0C`:** 512x1024, the console's a dark pattern. The same 1:2 shape keeps its
  proportions. It repeats along the highway (`ghighwaytiling`, 1.5 times its height) and scrolls with the notes, so its
  top and bottom should join.
- **Each player's highway is a copy** of that texture with a hash of its own (`ghwor.player_slots`). `src/highway_images.cpp` tells
  NativeXRenderer so (`SetTextureCopy`), and the image goes on all of them. In 2.2.0 the image was not drawn in songs.
- **When they load:** each one when the game first draws its texture, in the background; the game's own is drawn until it is
  ready, a frame or two later. With 64 images or fewer, all of them at the start.
- **The memory they take:** at most a quarter of the graphics card's, up to 4 GB (an eighth, up to 1 GB, with integrated graphics);
  `native_x_renderer_texture_memory_mb` sets another limit. Images not drawn for a while make room for others; with no room
  left, the game's own textures are drawn.
- **Making images with the game open:** `native_x_renderer_texture_reload = true` reads the images again when they change, in about
  a second.
- **Finding other textures:**
  - `native_x_renderer_texture_log = true` logs each texture's hash, format and size as it loads.
  - `native_x_renderer_texture_dump = true` writes each one as a DDS file named by its hash in `texture_dump` next to
    the game (macOS: in `userdata`): DXT1, DXT3, DXT5 and 8_8_8_8 textures, 2D only. GIMP and Paint.NET open them.
- **The log** (`[native_x_renderer] texture images`): how many images each folder has, how many a later one covers, the
  memory in use, and each file that could not be used, with the reason.

## Mod packs (launcher 3.36.0)

**Status (2026-11-24):** built and tested. The launcher's Packs section checked in a scratch install with a test
pack made for this game (11 patches made into the 11 files of its modified copy, SHA-256 equal). The game with that
pack on: its saves byte-identical to those of the full modified copy of the game data; a pack listed without its
files and lines that are not a folder's name left out with warnings; the command line's cvar used as it is; no list,
nothing changed.

- **What it does:** a player's mod, a folder of files, is read by the game in place of the game's own files at the
  same paths. Mods → Packs lists the packs of the Mods folder, each with a switch; the game's own files are never
  changed, and a pack switched off leaves the game as it was. They apply when the game starts.
- **How:** the launcher writes the packs on to `Mods\enabled.txt`. The game reads it when it starts
  (`src/startup.cpp`, `ConfigureModPacks`, from `OnConfigurePaths`; not in the executable's tool modes) and gives
  their `files\` folders to the SDK's `game_data_overlays` (change 127), whose `HostPathDevice::MergeOverlay` mounts
  each over the game data, a later folder's file over an earlier one's. An overlay's file is read, checked and deleted
  at its own path, and never renamed; every other file of the mount (the saves' too) behaves as before. The log: one
  `[mods] pack <folder> on: its files over the game's (<path>)` line a pack, and a warning for a line left out (a pack
  listed without a `files` or a `textures` folder, a line that is not one folder's name).
- **A pack's `textures` folder** goes to NativeXRenderer (`SetTexturePacks`), in the same order: see "Custom textures".
- **Nothing to pay without packs:** without a Mods folder the launcher reads nothing and logs nothing about them, and
  without `enabled.txt` the game changes nothing and logs nothing.

### The Mods folder

`Mods` in the game's user data folder (`userdata\Mods` next to the game, or `Documents\ghwor\Mods` where that cannot
be written; the launcher's and the game's choice are the same, as for the DLC folder; a `--user_data_root` given to
the launcher reaches the game, not the launcher), made when a first pack is added. A pack is a folder of it. Folders
whose name starts with a `.` are the launcher's own (a pack being added or replaced) and are not listed; one whose
name starts with `#`, or starts or ends with a space or a dot, is listed as unusable (`enabled.txt` could not name it).

### mod.toml

UTF-8, one `key = value` a line (a string in double quotes with `\"` and `\\`, or a bare value); no tables:

```toml
format = 1
id = "example-pack"
name = "Example pack"
version = "1"
author = "Its author"
description = "What it changes, in a line."
description_es = "Lo que cambia, en una línea."
title_id = "41560883"
```

- `format`: 1. Another is "made for a newer launcher".
- `id`: the folder the launcher installs it as: letters, digits, `-`, `_` and `.`, 1 to 64 of them, not starting with
  a `.`, not ending with a dot, not a device's name (`CON`, `PRN`, `AUX`, `NUL`, `COM1`-`COM9`, `LPT1`-`LPT9`, with an
  extension too), not `enabled.txt`.
- `title_id`: the game's, in hexadecimal: `41560883`. Another is "made for another game", and cannot be switched on.
- `name_<language>` and `description_<language>` (optional): the name and description in the launcher's language, its
  keys `en`, `de`, `fr`, `es`, `it`; `name` and `description` otherwise.
- A folder without a readable `mod.toml` (or one without `format`, `id` or `title_id`) is listed as broken, with its
  folder's name. A `mod.toml` that is there but that another program holds open (an antivirus) is "cannot be read right
  now": the pack is left as it was in `enabled.txt` until the next reading.

### files, patches and textures

- `files\<path>`: a whole file, at the game data's relative path (`files\data\compressed\PAK\qb.pak.xen`).
- `patches\<path>.delta`: a patch that turns the player's own `<path>` into the pack's (below). The pack ships no copy
  of the game's files, only what it changes.
- `textures\<hash> <anything>.dds` (or another of the formats above, subfolders too): images over the game's textures. The game's
  files are not touched, so two packs only meet where both have the same texture's image. The launcher counts them by
  hash in the pack's panel.
- A pack has any of the three. One with patches is **prepared** when it is switched on: each patch is applied to the
  player's file (the game data the game reads: the launcher's `--game_data_root`, else its `assets`) and the result
  written to `files\<path>`. `prepared.txt` beside `files\` records each file made (the patch's size and time, the
  result's size and SHA-256) and the bases found to differ (with their size and time): a prepared file is known by
  its size and that record, without reading it, and a pack updated (another patch) is prepared again.
- A patch refused stops the preparation: the files made before it stay in `files\` (recorded, not made again at the
  next try), and the pack stays off. A pack can be on only once every one of its patches is prepared; one listed in
  `enabled.txt` that cannot be mounted as it is (to be prepared, made for other files or another game, broken, gone)
  is taken out of it when the launcher reads the folder.
- The launcher asks for the free space first (the results' sizes), works on a thread with the row's progress, and a
  press on the row cancels it (between files or within one). A preparation starts by deleting the temporaries an
  earlier one could not end left in `files\` (`*.part<digits>`, only those); such a file is never mounted.
- It never writes through a link: a `files` folder, a folder between it and a result, or a result that is a link (a
  symbolic link, a junction), or a result whose real path is not in the pack's folder, stops the preparation.
- A patch whose `result_size` is over 16 GiB (far above any file of the game) makes its pack broken; sums of sizes
  from the headers saturate.

### Adding a pack

Mods → Packs → Add mod… (a file dialog for a pack's `.zip`, or its `mod.toml` for a folder), or a `.zip` or a folder
dropped on the window. The `mod.toml` is at its top or one folder down; the pack is installed as `Mods\<id>` through
`Mods\.adding <id>`, so that a failure leaves no half pack. Every name in a zip is checked first: valid UTF-8, relative,
each part a name Windows takes (none of `<>:"|?*`, no control character, not a device's name, not ending with a dot or
a space). A folder of that id with another pack (or none) is left as it is; the same pack is replaced once the player
says so. A `.7z` or a `.rar` is refused with a line saying that a `.zip` or a folder is needed.

The zip reader is the updater's (`zip.cpp`): it reads the whole archive into memory and takes no ZIP64 (an archive under
4 GB with fewer than 65535 entries, each under 2 GB), nor encrypted entries. The test pack's zip is 170 MB. An entry
whose size no entry of its compressed size can have is refused before memory is taken, the zip's sizes are checked
against the free space first, and `\` in its names is read as `/` (PowerShell 5.1's Compress-Archive writes them).
Play pressed while a pack is added, or while the Mods folder is read, starts the game once they end.

### Deleting a pack

Delete on a pack's row (or X), asked first: the folder is renamed to `Mods\.removing <folder>` (Windows refuses while
a program has one of its files open, the game for one: nothing changes, and the line says to close it), taken out of
`enabled.txt`, then deleted without following a link inside it (a link is removed, never what it points to). A file
that cannot be deleted leaves the pack out of the list and its `.removing` folder behind; the next deletion tries it
again.

### The patch format (version 1)

All integers little-endian, nothing aligned:

| Offset | Size | Field |
|---|---|---|
| 0 | 8 | `RCMPDLT1` (ASCII) |
| 8 | 8 | `base_size` (u64) |
| 16 | 32 | `base_sha256` |
| 48 | 8 | `result_size` (u64) |
| 56 | 32 | `result_sha256` |
| 88 | ... | the operations, until the result is complete |

An operation is a byte `kind`, then:
- `0x00` COPY: u64 `base_offset`, u64 `length`: that range of the base is appended;
- `0x01` DATA: u64 `length`, then that many bytes, appended.

No count and no trailer: the lengths add up to exactly `result_size`, the file ends there, and no length is 0. The
launcher (`ApplyModPatch`) checks the base's size and SHA-256 before it writes anything, streams the result (the
largest here: a 642 MB base, an 803 MB result) to `<file>.part<process id>` in its folder, and renames it once its
SHA-256 is `result_sha256`. It refuses, leaving no file: another magic, a base of another size or SHA-256 ("made for
other game files", naming the file), a COPY outside the base, lengths beyond `result_size`, a length of 0, another
kind, a patch that ends early or has bytes after its last operation, a result with another SHA-256. Checked against a
reference applier's 20 cases (2 patches applied, 18 refused, each for its reason, no file left).

### enabled.txt

Written whole by the launcher (to `enabled.txt.tmp`, then put in place; a failed write puts the switch back and says
so): a comment line, then a pack's folder a line, in load order (by folder name; a later one's file wins over an
earlier one's). Two packs on with the same file: each row says "replaces files that <the other> also replaces".

```
# The mod packs on (the launcher's Mods > Packs): a folder of this one a line, in load order, a later one's file winning. Read by the game when it starts.
example-pack
```

The game takes a line only as one folder's name: valid UTF-8, at most 255 bytes, none of `/`, `\`, `:` and `|`, no
control character, not `.` or `..`. Another line is left out with a warning.

### The cvar

`game_data_overlays` (the SDK's, change 127): folders separated by `|`, each mounted over the game data in that
order. Which value the game uses:
1. given on the command line (`--game_data_overlays=...`): that one, and `enabled.txt` is not read;
2. else, with `enabled.txt`: the list's packs, even none, over a value of a `REX_` environment variable or of
   `ghwor.toml`;
3. else (no `enabled.txt`): the environment variable's or `ghwor.toml`'s, as for any cvar.

### Online

A pack on changes the game's data; a player online with others who do not have it may see the game behave
differently (the section's note says so).

## Imported characters: the heels

- **Symptom:** GH5's Casey Lynch, Flying Trapeze outfit, floats above the stage
  ([#55](https://github.com/ElGuslml/GHWoR-Ultimate-Edition/issues/55)).
- **Cause:** a look on heels or platforms names an animation that raises it (`diff_anim`). The highest ones, `highplat` in
  the earlier games, are `plat` in Warriors of Rock: the same animation, for women and men, under another name. She asked
  for the old one, which the game does not have.
- **Fix:** the game reads `_highplat_d` as `_plat_d`, so characters already imported need no new import; the launcher
  writes the new name. Built, not tried in the game yet.

## Imported songs: GH Van Halen's, GH Smash Hits', GH5's and Band Hero's, and Alex Van Halen's kits

Mods > Import's Songs tick converts GH Van Halen's 47 songs from the player's own copy into `imported-songs-ghvh`, with
their motion capture and clips (the drummer's too), as GH Metallica's. The charts are GH Van Halen's own disc; what it
lacks (vocal star power, band moments, the songs' durations and difficulty ratings) and its lower difficulties' star
power (expert's in all) are as AddyMills's "GHVH Export Pack" has them, so online play takes both alike. Ice Cream
Man's singer plays his acoustic (with "Banda en sus canciones" on).

- **The hands during a clip.** GH Van Halen's and GH Metallica's songs move a member's left hand between the capture's
  target and the guitar's during a clip, with the fret and chord layers, through their performance events
  (`Band_SetIKChainTarget`, `Band_Enable/DisableAutoFret`, `Band_Enable/DisableAutoChords`; `Band_Hide/ShowMic`). The
  importer carries them to the scriptevents WoR runs, and a clip's arms are taken as they are, off too (Pretty Woman's
  intro: Eddie's and Wolf's left hands on the neck as in GH Van Halen, measured in both games). Songs imported again.
- **The solo cameras.** Camera notes 33-36 are the venues' solo cameras (`Solo_Guitar_Body` / `_Neck`, fixed to the
  guitar; the same in WoR's map and venues). The importer had written a stand-in there, as Activision's GH Metallica
  import did, which hid those shots and once put a camera under the drum kit. They are kept now; a member's mocap camera
  its clip has no animation for still goes to the member's own shot. Songs imported again.
- **Eddie's drill.** In Intruder / (Oh) Pretty Woman whoever plays guitar holds GH Van Halen's drill while the clips
  put it in his hand (imported with the instruments; [song-props.md](song-props.md)). Instruments imported again.

The body loops, drummers' captures and cameras of every game's songs: [imported-song-animations.md](imported-song-animations.md).

In a song with Alex's capture he plays one of his own five kits (imported with the characters): in GH Van Halen's
imported venues the kit that venue gave him there; elsewhere the one chosen in Mods > Characters ("Alex's drum kit",
`imported_kit_ghvh = "1"` .. `"5"`). Off: `ghwor_imported_song_drummer_mocap = false` (the drummer plays from the notes
on WoR's kit). `local_docs/122`.

GH Smash Hits' 48 songs come the same way (Mods > Import, its Songs tick; `imported-songs-ghsh`), Killer Queen too,
with Smash Hits' own moment clips and their cameras on the players' band and each song's own loop sets. The 21 the
official "Guitar Hero Hits Disc Import" has are its charts exactly; the other 27 take AddyMills's vocal star power,
band moments, durations and difficulty ratings, and keep their disc's own easy / medium / hard star power and vocals.
Where the disc's drummer animation layer is incomplete (44 songs; Beast and the Harlot at half speed) it is made again
from the drum hits. `local_docs/123`.

GH5's 85 songs and Band Hero's 65 come the same way (Mods > Import, their Songs tick; `imported-songs-gh5`,
`imported-songs-bh`), the songs the official disc imports lack too (GH5's 16: Plug In Baby, All Along The
Watchtower, ...). Their song paks are already the GH5 / WoR engine's, so only the
names change, as Activision's imports did: the charts, the scripts, the guests' motion capture and its clips are the
disc's (the 69 songs the official GH5 import has: the same files apart from its re-encoded animations and later
translations), and the banks are the disc's audio under the new name's key. Online play takes them as the official
songs. In three guest songs (Ring Of Fire, Plug In Baby, You Belong With Me) the singer's capture was made on GH5's
lower, tilted mic stand: the import moves those clips' stand to it, so the strumming hand meets the guitar (the
arm reached out otherwise). `local_docs/126`.

Guest artists (Mods > Characters, a row under GH Metallica, GH5 and Band Hero; `imported_guests_ghm`, `_gh5`, `_bh` =
`"on"`, on by default since GHWoR: Ultimate Edition 2.0.0): in Quickplay+ their songs get their guest in his place, apart from the band's row: Lemmy and
King Diamond; Johnny Cash, Kurt Cobain, Carlos Santana, Shirley Manson and Matt Bellamy (those who played sing with a
guitar); No Doubt whole, Taylor Swift and Adam Levine. The rest of the band is the players' own. Their songs' clips
(the guest's own motion capture and its cameras) play then: WoR's song list gives each a band of its own
(`Band_JohnnyCash`, ...), which turned every clip off outside the career, so those songs go into
`imported_default_band_songs` while their game's guests are on. With the guests off, the song is as WoR plays it.
`local_docs/126`.

The guests also play their songs of other games and their downloads (local_docs/164 section 5), found by WoR's name
of the song (a `[song]` block's `song=`, which the game matches before the title and artist keys): Kurt Cobain
(right-handed, his left-handed strums are only in his two GH5 songs) in About A Girl, Heart-Shaped Box and World
Tour's six Nirvana downloads; Matt Bellamy in Assassin, without a guitar; Lemmy in Overkill, without his bass (its
clips hold the microphone), and with it in Jailbait, Iron Fist and Love Me Like A Reptile (`vocalist_bass=1`); No Doubt whole in Spiderwebs, Ex-Girlfriend and New; Adam
Levine in Harder To Breathe and This Love; Taylor Swift in Our Song. GH Metallica's band row also takes Trapped Under
Ice (James without a guitar: its clips hold the microphone) and The End Of The Line. GH III's guests too, with a row
of their own (`imported_guests_gh3`, on by default since 2.0.0): Tom Morello the guitarist of Killing In The Name, Bret Michaels
the singer of Nothin' But A Good Time and Every Rose Has Its Thorn. The characters of that game are imported again to
have them.

The GH5 and Band Hero guests play their own guitars and basses (Mods > Import's Instruments tick for GH5 and Band
Hero): Johnny Cash's acoustic, Carlos Santana's and Shirley Manson's PRS, Matt Bellamy's Manson, Kurt Cobain's guitar,
Tom Dumont's Schecter, Tony Kanal's bass, Taylor Swift's Taylors and Adam Levine's PRS, as presets in the Rocker
Creator's lists too. In a guest song the band plays its game's choice (Don't Speak's Tom and Tony, You Belong With
Me's guitar). The launcher converts the parts WoR lacks from the player's copy (GH5's static models into WoR's
layout; the bodies' node arrays as they are) and writes each part's whole descriptor in the definitions (`desc=`,
read by the game into its CAS arrays, `src/guest_qb.cpp`'s `TextValue`); a WoR part a new body uses gets that body
in its placements (`[instrument_parent]`); two ids WoR uses for other parts are ported with `_BH`. With Instruments
unticked, the guests play WoR's instruments as before. `local_docs/126`.

## GH Smash Hits' character, guitars and highways

Mods > Import's Characters, Instruments and Highways ticks for GH Smash Hits: Mario Greendale (its only full-body
character; its other rockers are create-a-rocker profiles, not imported), in "Elige un rockero" under GH Smash Hits;
its five licensed guitars (PRS Custom 24, PRS SC 250, Schecter Series C, Ultra III, Devil Spine) as presets with their
finishes and inlays, in the guitar lists as "<name> (GH Smash Hits)", their parts in the rocker editor; its 17 own
highway pictures ("GH Smash Hits - ...") and six World Tour ones it names otherwise, written under World Tour's names
(the same pictures GH Metallica's import writes). `local_docs/123`.

## GH III's band

GH III's import also brings its band, whom its menus never name (local_docs/164 section 4): Male Singer, Female
Singer, Bret Michaels, Bassist and Drummer, in "Elige un rockero" under GH III for any instrument, as the rest of its
cast. Their paks and skeletons are those of GH III's band profiles (`GH3_Singer_Male`, `_Female`, `_BretMichaels`: 121
bones; `GH3_Bassist`: 125; `GH3_Drummer`: 100); a bone WoR has and they lack comes from the closest WoR character of
their sex. The male singer's and Bret's template 4EC03414 keeps SkinShader's seven parameters. GH III's skeleton
model (`Skeleton_1`, in no script of the game) and its test figures (`BoneMan_*`) are left out. GH III's characters are
imported again to have them.

## Turning them off

Set each row back to its default (Reset mods), or set the cvars to `100`, `100`, `100`, `"original"`, `true`, `true`,
`0` and `ghwor_highway_opacity = 100`; the note effects' switches `true`; `ghwor_sustain_leniency_ms = 0`; `ghwor_infinite_front_end = false`. Custom textures: no image in the folder, or `native_x_renderer_texture_replacements =
""`. Nothing is then changed: the interpreter's hooks do not run for the mods. Mod packs: switch them off in Mods →
Packs (or delete `Mods\enabled.txt`).
