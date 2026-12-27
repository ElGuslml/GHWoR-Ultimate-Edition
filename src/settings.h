// ghwor - the game's own settings, scope "ghwor" (ghwor.frame_rate, ghwor.imported_characters, ...). Before SDK
// 0.13 they were cvars (ghwor_frame_rate, imported_characters, ...): those names are aliases (settings.cpp), so a
// ghwor.toml, the launcher's options file or a command line that uses them still works.
#pragma once

#include <rex/setting.h>
#include <rex/settings_registry.h>

#include <string>
#include <string_view>

namespace ghwor {

class Settings final : public rex::SettingOwner {
 public:
  Settings() : SettingOwner("ghwor") {}

  // src/camera_cuts.cpp
  REX_SETTING(bool, camera_cut_reset, true,
              "With NativeXRenderer's DLAA, DLSS or FSR 3.1: their history starts again at each camera cut of "
              "a song (the cut script CameraCuts_StartCallback), so the last shot does not ghost over the new "
              "one (false = kept across the cuts, to compare)");
  // src/cloth_step.cpp
  REX_SETTING(bool, cloth_real_time, true,
              "Hair and clothes (cloth) step by the real time since their last step instead of a fixed 1/30 s: "
              "above 60 FPS they moved faster than real time. false = the game's own fixed step");
  REX_SETTING(bool, cloth_follows_cuts, true,
              "Hair and clothes go along when an animation clip starts or ends and the character jumps to another "
              "pose, instead of being pulled over and bouncing; each step also moves them for its own length, not "
              "the last one's. false = as the game does it (the two cloth_imported_* settings do nothing then)");
  REX_SETTING(i32, cloth_imported_weight, 160,
              "The weight of the imported characters' hair and clothes, in percent of their files' gravity (0-400): "
              "160 is about what most of WoR's own have (-9.8 against the files' -6)");
  REX_SETTING(f64, cloth_imported_damping, 3.0,
              "How fast a swing of the imported characters' hair and clothes dies out, per second (0-60; 0 = as the "
              "game, which never slows one down)");
  // src/clonehero_songs.cpp
  REX_SETTING(bool, clonehero_songs, true,
              "The player's own songs, Clone Hero's, Rock Band's and World Tour: Definitive Edition's (the launcher's "
              "library, <user data>\\clonehero\\library.txt): a source each in the song list, the songs' files read "
              "where they are. false = not loaded");
  // src/clonehero_online.cpp
  REX_SETTING(bool, own_songs_online, true,
              "With others online, the player's own songs (Clone Hero's, Rock Band's, WT:DE's) that every one of them "
              "has too are offered, matched by their notes; false = none of them, as before");
  // src/debug_menu.cpp
  REX_SETTING(bool, debug_menu, false,
              "The game's own debug menu (Neversoft's): an item in the main menu and the pause menu that opens "
              "it; false = as on the console");
  // src/drums.cpp
  REX_SETTING(bool, drum_kit_five_lanes, true,
              "A drum kit plays on five lanes (Guitar Hero's) unless the launcher marks it four-lane "
              "(gamepad_device_subtypes \"8:1\"); false = the game's own test, five lanes only for a kit that "
              "holds the left stick's click (a Guitar Hero kit's sign), four for every other");
  REX_SETTING(bool, song_drum_lanes, true,
              "A song of the player's own whose drums have four lanes (Rock Band's, most of Clone Hero's) is played "
              "on the four-lane highway with any kit, a five-lane kit's orange pad as the green; false = on the "
              "kit's own lanes");
  // src/fence_stamps.cpp
  REX_SETTING(bool, draw_stamps_unwatched, true,
              "The frame a render object was last drawn in, and the fence D3D writes into a texture's header when "
              "SetTexture unbinds it, are written where the renderers' page watches do not see them: no fault on "
              "the textures' pages they share. false = the game's own store");
  REX_SETTING(bool, fence_stamps_unwatched, true,
              "The fence D3D writes into a vertex or index buffer's header when SetStreamSource or SetIndices "
              "unbinds it is written where the renderers' page watches do not see it: no fault, and the page "
              "is not uploaded or compared again for it. false = the game's own store");
  // src/framerate.cpp
  REX_SETTING(i32, frame_rate, 60,
              "Frame rate: 60 as on the console, or 72, 75, 90, 100, 120, 144, 160, 165 or 240, or with "
              "V-Sync off 300, 360, 480 or 1000 (experimental; the launcher's Unlimited): the emulated "
              "vertical blank runs "
              "at that rate (video_mode_refresh_rate, set at startup) and the game presents on every one; its "
              "clock is real time, so it keeps its speed");
  REX_SETTING(bool, frame_rate_fix, true,
              "With the vertical blank above 60 Hz: what the game counts in frames keeps the console's speed "
              "(script waits in game frames, the whammy on sustains, the loading screen's animations, clocks "
              "counted in vertical blanks) "
              "and scripts are given the button presses of the frames they skip (false = those run faster, to "
              "compare)");
  // src/game_memory.cpp
  REX_SETTING(i32, memory_region_extra_mb, 32,
              "MiB added to the game's memory block (360 MiB on the console) at the boot, taken from the 512 "
              "MiB physical space the console's system and executable used (about 64 MiB of it stays free "
              "through a song here): the bottom-up heap gets them; 0-48, 0 = the console's size");
  REX_SETTING(bool, memory_virtual_heaps, true,
              "The heaps only the CPU reads (the song's, the musicians' animations, anim nodes, skeletons) take "
              "their memory from the guest's virtual memory, outside the 512 MiB physical space, not from the "
              "game's block, which keeps that room for the others; false = every heap in the block, as on the "
              "console");
  REX_SETTING(i32, song_heap_mb, 64,
              "MiB of heap_song (the song pak with its animations, the song's arrays; 9 MB on the console) "
              "when it is in the guest's virtual memory (ghwor_memory_virtual_heaps): a larger song pak no "
              "longer takes the bottom-up heap; 9-256");
  // src/gameplay.cpp
  REX_SETTING(bool, infinite_front_end, false,
              "Custom (hit_preset): HOPOs and taps fretted before they reach the hit window count as they enter it, "
              "a miss clears it, the first note in the window only; false = Precise's rule: only within a third of the "
              "window after a fret change");
  REX_SETTING(i32, sustain_leniency_ms, 0,
              "Sustain drop leniency in milliseconds (0-200 by 5 in the launcher): a sustained note's fret let "
              "go is still held for that long, so letting go a moment early or lifting a fret for an instant "
              "does not drop the sustain; 0 = as on the console");
  // src/hit_engine.cpp (docs/technical/hit-engine.md)
  REX_SETTING(std::string, hit_preset, "wor",
              "How guitar and bass notes are judged: \"wor\" (Warriors of Rock's own, its window placed around the "
              "note), \"casual\" (a 140 ms window centered on the buttons, 84 ms strum leniency, the infinite "
              "front-end, an unmatched strum is an overstrum), \"precise\" (a 42-100 ms window by the notes' gaps, more "
              "than 4 ghost frets block HOPOs) or \"custom\" (Casual's rules with the hit_* settings below). "
              "\"yarg_casual\" and \"yarg_precise\", YARG's presets, are kept but not offered");
  REX_SETTING(std::string, hit_window, "wor",
              "Custom: the hit window. \"wor\" (the game's own: 116 ms before the note and 100 after, each side shorter "
              "between close notes), \"fixed\" (hit_window_ms, half of it before the note), \"yarg\" (YARG's dynamic "
              "window, hit_window_ms to hit_window_min_ms by the gaps to the notes either side) or \"dynamic\" "
              "(Precise's window, 42-100 ms by the gaps)");
  REX_SETTING(i32, hit_window_ms, 140,
              "Custom, a fixed or YARG window: its whole size in milliseconds (early and late together); 216 fixed is the "
              "game's own never shortened, Casual's");
  REX_SETTING(i32, hit_window_min_ms, 40, "Custom, YARG's window: its smallest size in milliseconds");
  REX_SETTING(i32, strum_leniency_ms, 34,
              "Custom: how long a strum waits for its frets, milliseconds (the game's own 34; Casual's 84); with no "
              "note in the window, a strum waits for one that opens within 48 ms");
  REX_SETTING(bool, strum_miss_overstrum, false,
              "Custom: a strum that hit nothing in its leniency is an overstrum (not before the first "
              "note, after the last, or while the first note in the window is a HOPO or tap and the streak lives); "
              "false = as on the console (only a strum with no note in the window is)");
  REX_SETTING(bool, anti_ghosting, false,
              "Custom: Precise's anti-ghosting: with a streak, more than 4 frets pressed that the "
              "first note in the window lacks (ghosts) make HOPOs and taps need a strum until a hit, a miss or an "
              "overstrum; false = as on the console");
  REX_SETTING(bool, hit_window_centered, false,
              "Default (hit_preset wor): the hit window centered where a note crosses the buttons, for guitar and bass; "
              "false = the game's own, its centre 16 ms later. Casual, Precise and Custom are always centered");
  // src/hit_window_band.cpp
  REX_SETTING(bool, hit_window_band, false,
              "The hit window drawn on the note highway for guitar and bass, as a gray band under the notes: where a note "
              "can be hit, the next note's own window (a dynamic one changes size)");
  // src/clonehero_notes.cpp
  REX_SETTING(bool, clonehero_notes, true,
              "Notes the game's own charts hardly use can be hit: chords in a tap phrase, and a note "
              "on a lower fret than a sustain still held; false = as on the console (neither can be hit)");
  // src/lyrics.cpp
  // src/custom_settings.cpp
  REX_SETTING(bool, custom_settings, true,
              "\"Custom Settings\" in the song list's options, in place of \"Download Similar Songs\": the "
              "modifiers and the song's speed for the whole band, chosen without going back to the lobby "
              "(local_docs/174). false = the game's own options");
  REX_SETTING(bool, cheats_keep_sustains, true,
              "Mirror and Note Shuffle on guitar and bass keep the sustained notes: the game's note builder set every "
              "sustain's end to 1 (no tail) for most notes when either cheat is on. false = as the game does");
  REX_SETTING(bool, speed_keep_pitch, true,
              "Custom Settings' song speed keeps the music's pitch: the song's streams go through the game's own "
              "pitch shifter, as practice's slow speeds do (50-500 %). false = the pitch rises and falls with the "
              "speed");
  REX_SETTING(bool, show_lyrics, false,
              "The song's lyrics on screen while playing an instrument, with no singer in the band and at most "
              "three players (the game's own lyrics-only highway, never switched on in its release)");
  REX_SETTING(i32, lyrics_size, 100,
              "The lyrics' size on screen (ghwor_show_lyrics) in percent of the game's own: 50, 75, 100 or 125");
  // src/gem_colors.cpp
  REX_SETTING(std::string, gem_colors, "",
              "The colours of the notes, the strike line's buttons and their effects: a profile of the GemColors folder "
              "in the game's user data (\"<name>.toml\", made in the launcher's Customize > Highway), one of the disc's "
              "own sets (\"<pink>\", \"<pastel>\", ...), or \"\" for the game's. Read at startup");
  // src/highway_images.cpp
  REX_SETTING(std::string, highway_dim, "off",
              "Bright highway pictures darkened toward black, for every picture: \"off\", \"auto\" (only as much "
              "as a picture is bright) or a brightness in percent (90-40)");
  REX_SETTING(std::string, highway_favorites, "",
              "The favorite highway pictures, file names separated by |");
  REX_SETTING(std::string, highway_hidden, "",
              "Highway pictures switched off in the launcher (DLC > Import, a game's highways): file names "
              "separated by |, left out of a random choice; chosen, the game's own highway instead");
  REX_SETTING(std::string, highway_folder, "",
              "The folder of the note highway's pictures (the launcher's gallery): PNG, JPEG, BMP or TGA, any "
              "size (stretched over the highway). Empty: none");
  REX_SETTING(std::string, highway_image, "",
              "The note highway's picture: a file of ghwor_highway_folder, \"<random>\" for a random one at "
              "each song, or empty for the game's own");
  REX_SETTING(std::string, highway_image_dims, "",
              "Pictures with a darkening of their own: name:value separated by | (value as ghwor_highway_dim)");
  REX_SETTING(std::string, highway_random_from, "all",
              "Where a random highway picture comes from: \"all\" the folder's, or \"favorites\" "
              "(ghwor_highway_favorites; all when none of them is there)");
  // src/imported_characters.cpp
  REX_SETTING(std::string, auto_assign_characters, "all",
              "Who gets a song's band (imported_band_look_<game> not off; the definitions' [song] blocks, "
              "Quickplay+ off the network): all = every part, the players' too; bots = only the parts no one "
              "plays; off = no part. Their own characters come back after the song (nothing stored); the "
              "members play their instruments of that song");
  REX_SETTING(std::string, imported_band_look_ghm, "normal",
              "GH Metallica's band in its songs (the launcher's Mods > Characters): off, the players' own "
              "characters; normal, its looks of today; alternate, its 80s looks; zombie, its zombie band");
  REX_SETTING(std::string, imported_band_look_ghvh, "normal",
              "GH Van Halen's band in its songs (the launcher's Mods > Characters): off, the players' own "
              "characters; normal, the band's looks of the game's own songs; alternate, its young (retro) "
              "looks, GH Van Halen's alternate band");
  REX_SETTING(bool, imported_characters, true,
              "Load the characters the launcher imported from other Guitar Hero games (the archive "
              "pak\\archive\\cas_imported.pak, registered before the game's cas_pieces). false = not loaded");
  REX_SETTING(std::string, imported_characters_off, "",
              "The imported characters left out of the game (the launcher's Mods > Characters): their ids in "
              "the definitions (GH3_Axel_1, ...), separated by |");
  REX_SETTING(std::string, imported_character_lists, "",
              "The player's lists of GHWT:DE custom characters (the launcher's Custom > Characters): each list "
              "\"name=group,group\", separated by |, in the player's order; each is a group of its own in "
              "\"Elige un rockero\" and the Rocker Creator, after the games. A character in no list stays under "
              "GHWT:DE (local_docs/124)");
  REX_SETTING(std::string, imported_guests_gh3, "on",
              "GH III's guest artists in their songs of other games (Tom Morello in Killing In The Name, Bret "
              "Michaels in Poison's two; the launcher's Mods > Characters): on or off (local_docs/164 section 5)");
  REX_SETTING(std::string, imported_guests_gha, "on",
              "GH Aerosmith's band in WoR's Aerosmith songs (Joe Perry, Tom Hamilton, Joey Kramer, Steven Tyler) and "
              "Joe Perry in his Mercy (the launcher's Mods > Characters): on or off (local_docs/168)");
  REX_SETTING(std::string, imported_guests_ghwt, "on",
              "GH World Tour's guest artists in their songs (Ozzy, Zakk Wylde, Ted Nugent, Travis Barker, Sting, "
              "Hayley Williams, Jimi Hendrix, Billy Corgan; the launcher's Mods > Characters): on or off "
              "(local_docs/168)");
  REX_SETTING(std::string, imported_guests_bh, "on",
              "Band Hero's guest artists in their songs (Taylor Swift, No Doubt, Adam Levine; the launcher's "
              "Mods > Characters): on or off (local_docs/122)");
  REX_SETTING(std::string, imported_guests_gh5, "on",
              "GH5's guest artists in their songs (Johnny Cash, Kurt Cobain, Carlos Santana, Shirley Manson, "
              "Matt Bellamy; the launcher's Mods > Characters): on or off (local_docs/122)");
  REX_SETTING(std::string, imported_guests_ghm, "on",
              "GH Metallica's guest artists in their songs (Lemmy, King Diamond; the launcher's Mods > "
              "Characters): on or off, apart from its band (local_docs/122)");
  REX_SETTING(std::string, imported_instruments_off, "",
              "The imported guitars and basses left out of the game (the launcher's Mods > Instruments): their "
              "presets' ids in the definitions (VH_Red_Frankenstrat, ...), separated by |. A character that "
              "plays one then plays its like profile's");
  REX_SETTING(std::string, imported_kit_ghvh, "1",
              "Alex Van Halen's drum kit (1-5, GH Van Halen's own) in his capture songs outside GH Van "
              "Halen's venues, which give him theirs (the launcher's Mods > Characters; local_docs/122)");
  REX_SETTING(bool, imported_song_drummer_mocap, true,
              "The drummer's motion capture in the imported songs' clips (local_docs/108 section 15): GH "
              "Metallica's drummer clips and their cameras played (the converter makes their anims for WoR's "
              "drummer skeleton), the kit's cymbals moved by the drum notes during them too, and a look with a "
              "kit of its own (Lars Ulrich's) given that kit in them (local_docs/114). WoR's own songs never give "
              "the drummer a clip. false = the drummer plays from the drum notes, as before");
  REX_SETTING(bool, imported_song_mocap, true,
              "The imported songs' motion capture (local_docs/108): GH Metallica's and GH Van Halen's songs "
              "imported from their discs carry their animations in the song pak, and their old-format clips "
              "(startnodes, anims, arms) are played in WoR's format. false = the clips are skipped and the band "
              "plays its loops, as with the official imports");
  REX_SETTING(bool, imported_song_props, true,
              "A prop a song's capture puts in a band member's hand (local_docs/182): GH Van Halen's drill in "
              "Intruder / (Oh) Pretty Woman, imported with its instruments, given to whoever plays guitar there "
              "(in the microphone slot) and shown while the clips put it in the hand. false = no prop, the "
              "guitarist built as in any song");
  // src/imported_venues.cpp
  REX_SETTING(i32, imported_venue_brightness_bh, 100,
              "The brightness of the venues imported from Band Hero, in percent (80-200; 100 = as converted): a "
              "multiplier of the 3D scene's colors (the screen effect Brightness___Saturation), not of the "
              "highway or the HUD");
  REX_SETTING(i32, imported_venue_brightness_gh5, 100,
              "The brightness of the venues imported from GH5, in percent (80-200; 100 = as converted): a "
              "multiplier of the 3D scene's colors (the screen effect Brightness___Saturation), not of the "
              "highway or the HUD");
  REX_SETTING(i32, imported_venue_brightness_ghm, 100,
              "The brightness of the venues imported from GH Metallica, in percent (80-200; 100 = as converted): a "
              "multiplier of the 3D scene's colors (the screen effect Brightness___Saturation), not of the "
              "highway or the HUD");
  REX_SETTING(i32, imported_venue_brightness_ghwt, 100,
              "The brightness of the venues imported from GH World Tour, in percent (80-200; 100 = as converted): a "
              "multiplier of the 3D scene's colors (the screen effect Brightness___Saturation), not of the "
              "highway or the HUD (local_docs/168)");
  REX_SETTING(i32, imported_venue_brightness_ghsh, 100,
              "The brightness of the venues imported from GH Smash Hits, in percent (80-200; 100 = as converted): a "
              "multiplier of the 3D scene's colors (the screen effect Brightness___Saturation), not of the "
              "highway or the HUD");
  REX_SETTING(i32, imported_venue_brightness_ghvh, 100,
              "The brightness of the venues imported from GH Van Halen, in percent (80-200; 100 = as converted): a "
              "multiplier of the 3D scene's colors (the screen effect Brightness___Saturation), not of the "
              "highway or the HUD");
  REX_SETTING(bool, imported_encore_intro, true,
              "An imported venue plays its encore transition (its own game's animation) at its first song; "
              "false = it starts with its stage as after the encore (restartencore, the transition GH5 plays "
              "for a song after the encore)");
  REX_SETTING(bool, imported_venue_own_cameras, true,
              "In an imported venue the band members' animated cameras (made for their own game's stage) "
              "become the venue's own shots of the same member. Not in GH5's and Band Hero's venues, whose "
              "games play them there; a band moment's and a transition's cameras stay everywhere. false = "
              "the animated cameras in every imported venue, as in WoR's own (a camera the venue lacks is "
              "the venue's nearest shot either way)");
  REX_SETTING(bool, imported_venue_prop_lights, true,
              "A prop of a venue imported from GH World Tour, GH Metallica, GH Smash Hits or GH Van Halen (Ozzfest's "
              "tentacle, Strutter's Farm's Ferris wheel) whose profile names the light group none is lit by the "
              "venue's lights of that group, as in its own game; false = black, as no light of the converted "
              "venue is in it");
  REX_SETTING(bool, imported_venues, true,
              "Load the venues the launcher imported from other Guitar Hero games (data\\zones\\"
              "imported_venues_<game>.txt and their zone paks): the band lobby's venue menu lists them by game. "
              "false = not loaded");
  REX_SETTING(bool, streamer, false,
              "Streamer mode: the song playing written to <user data>\\streamer\\currentsong.txt for OBS (a Text source "
              "reading the file); emptied between songs");
  REX_SETTING(std::string, streamer_format, "%s%n%a%n%c",
              "Streamer mode's text: %s the song, %a the artist, %b the album, "
              "%y the year, %g the genre, %p the playlist, %c the charter, %i the cover picture's path, %n a new line");
  REX_SETTING(std::string, venues_off, "",
              "The game's own venues left out (the launcher's Customize > Stage, GH WoR): their LevelZones keys "
              "(load_z_punkstage, ...), separated by |. Gone from the band lobby's venue list, Party Play's pause "
              "menu and every venue the game picks by itself (the start's, the lobby's default, the random ones). "
              "The Quest and a venue another player picks online are not changed");
  REX_SETTING(bool, all_stages, true,
              "Every stage of the game open in Quickplay and Party Play, those too that the save has not unlocked "
              "yet (the save and the Quest are not changed). false = only the unlocked ones, as the game does");
  REX_SETTING(bool, online_menus, false,
              "The menu entries that need the closed online services: the Shop, Share, My Rock Record, the Star "
              "Leaderboard, Achievements, GHTracks, Publish Song, and the lobby's friends list and search for players. "
              "false = not in the menus (src/imported_scripts.cpp)");
  REX_SETTING(bool, hide_duplicate_songs, true,
              "A song that several games, the downloadable content or the player's own songs have is listed once: the "
              "games' first, then a Guitar Hero III disc's, then Clone Hero's. Nothing is deleted. false = all of them");
  REX_SETTING(bool, dlc_with_its_game, true,
              "The downloadable songs in the song list under the game they were sold for (Warriors of Rock, Guitar "
              "Hero 5, World Tour). false = one heading, \"Downloadable Content\", as the game does");
  REX_SETTING(bool, stage_each_song, true,
              "Another stage of the game's own, picked at random, each time that songs are started from the Quickplay "
              "song list; a stage chosen in the band lobby is kept. false = one stage from start to end, as the game does");
  REX_SETTING(std::string, imported_venues_off, "",
              "The imported venues left out of the game (the launcher's switches): their ids in the "
              "definitions (load_z_vegas, ...), separated by |");
  REX_SETTING(std::string, imported_venue_encores_off, "",
              "Imported venues whose encore stage the launcher switched off: their ids separated by |. Each is "
              "listed once in the venue menu, played on its normal stage (no \"(Encore)\" entry)");
  REX_SETTING(std::string, imported_songs_off, "",
              "Imported songs switched off in the launcher (DLC > Import, a game's songs): their names "
              "(dlc451, ...) separated by |. The song list leaves them out (is_song_downloaded says no)");
  REX_SETTING(i32, zone_heap_extra_mb, 4,
              "MiB added to heap_zones (31.88 MiB, the heap the venue's zone pak is loaded into) when the game "
              "creates it, taken from its other memory (the bottom-up heap): room for an imported venue larger "
              "than WoR's own largest zone (GH Metallica's Ice Cave with its crowd's sounds); 0-16, 0 = the "
              "console's size. The engine's Windows build has 36 MB");
  REX_SETTING(i32, downloads_heap_extra_mb, 3,
              "MiB added to heap_downloads (1 MiB, the heap the downloadable content's song index is loaded into) "
              "when the game creates it, taken from its other memory (the bottom-up heap): the launcher's index "
              "of every package (several hundred packages of songs) is larger than 1 MiB; 0-16, 0 = the console's "
              "size. RecompLauncher's index assumes at least 3 (it does not write one past 4 MiB less 64 KB)");
  // src/script_pools.cpp
  REX_SETTING(bool, hash_pool_grow, true,
              "A script hash table out of nodes gets 4096 more instead of crashing the game (more than about "
              "700 songs in one song index). false = as on the console");
  REX_SETTING(std::string, pool_counts, "204:6400=20000,12:20000=60000",
              "Fixed-size pools built bigger, \"item size:count=new count\" separated by commas (the 204-byte "
              "items hold the songs' metadata: more than about 700 songs in one song index). Empty = as on "
              "the console");
  // src/save_backups.cpp
  REX_SETTING(int32_t, save_backups, 10,
              "How many backups of the saves to keep: one is made as the game starts, when the saves have changed. The "
              "phone page puts one back. 0 = no backups");
  // src/deferred_deletions.cpp
  REX_SETTING(bool, deferred_deletions, true,
              "With songs of the player's own, the materials that the game retires while playing are deleted. "
              "false = as before build 64: their memory is never given back");
  // src/phone_page.cpp
  REX_SETTING(bool, phone_page, false,
              "A web page for a phone on the home network: search the songs, see the one playing and start one while "
              "the song list is open. Its address and its PIN show in the song list. Not on Windows");
  REX_SETTING(int32_t, phone_page_port, 8085, "The phone page's port, 1024 to 65535");
  // src/intro.cpp
  REX_SETTING(bool, skip_intro, false,
              "No videos at the game's start: the still loading picture while the game loads, not the logo video, and the "
              "intro movie after it is not played; false = as on the console");
  // src/settings_menu.cpp
  REX_SETTING(bool, settings_menu, true,
              "The launcher's settings inside the game: START + BACK held for a second (F1 on the keyboard, an item in "
              "the game's Options) opens a menu over the whole window; a song is paused first. START then reaches the game "
              "0.12 s later, as it waits for BACK. false = none of it");
  // src/player_slots.cpp
  REX_SETTING(bool, player_slots, true,
              "The players join on the main menu: four places at its bottom, the first the profile's, the next free "
              "one taken with START on another controller; they come into the band lobby and Party Play with the "
              "first, who alone drives the main menu; BACK held for a second opens a player's own panel (their hit "
              "window and highway picture, a guest's name among the launcher's profiles; to leave, the first too, "
              "whose place and profile the next START takes; the keyboard as another player). false = as on the "
              "console, on the game's own screens");
  // src/lighting_job.cpp
  REX_SETTING(bool, lighting_job_wait, true,
              "The render thread does not move on to the next scene while the lighting job it queued for this "
              "one has not run: a late lighting job read the next scene (a wrong light volume for a frame, or "
              "the game ending on a scene without one). false = the game's own behaviour");
  // src/achievements_mirror.cpp
  REX_SETTING(bool, recomplauncher_achievements, true,
              "A copy of the current profile's achievement unlocks, kept up to date while the game runs, in "
              "<user data>/recomplauncher/achievements, where RecompLauncher looks for them (the profile's own "
              "file is too deep for it); false = no copy");
  // src/matchmaking.cpp
  REX_SETTING(i32, online_host_wait, 3,
              "Online play: the seconds the game's matchmaking hosts a match waiting for players who are not "
              "in the party (strangers on Xbox Live; here, another group of friends). 0 = the game's own (15 s "
              "plus up to 4, and up to 30 s in all), for two groups that look for each other");
  // src/mods.cpp
  REX_SETTING(bool, crowd, true,
              "The crowd in the venues; false hides it during songs (the game's soundcheck cheat). true = as on "
              "the console");
  // src/crowd_picture.cpp
  REX_SETTING(bool, crowd_own_picture, true,
              "The 2D crowd of an imported stage in a picture of its own when it is larger than the room the game "
              "reserves (Guitar Hero 5's 1536x1536 against 1536x768: half of it was overwritten). false = in that "
              "room, as before");
  REX_SETTING(bool, dolby_timing, true,
              "The notes', the input's and the drums' timing with the game's Dolby Digital offsets (-30 ms each) "
              "whatever speakers it is told (audio_speaker_config_from_output): the timing every player had "
              "before, so no one calibrates again; false = a console's, -30 ms only with 5.1");
  REX_SETTING(bool, highway_keep_speed, false,
              "With a highway perspective other than 100, the notes reach the strike line at the console's speed: "
              "the times on the highway multiplied by the perspective's speed there (shorter below 100, longer "
              "above); false = the console's times, the notes slower near the strike line below 100 and faster "
              "above");
  REX_SETTING(i32, highway_length, 100,
              "The note highway's length in time, in percent (100, 125, 150 or 170): the notes seen that much "
              "earlier, the console's highway continued in its own perspective, at the same speed at the strike "
              "line; 100 = as on the console");
  REX_SETTING(i32, highway_opacity, 100,
              "The note highway's opacity in percent: below 100 the venue shows through it (the game's cut-out of "
              "the venue under the highway left out); 100 = as on the console");
  REX_SETTING(i32, highway_perspective, 100,
              "The note highway's perspective, in percent of the console's (25-150 in the launcher): below 100 "
              "flatter, as seen from higher, above 100 steeper; 100 = as on the console");
  REX_SETTING(i32, highway_scale, 100,
              "The note highway's size, every player's, in percent (40-120 in the launcher; all of it in proportion, "
              "toward the screen's bottom); 100 = as on the console");
  REX_SETTING(i32, highway_width, 100,
              "The note highway's width, every player's, in percent (50-120 in the launcher): the lanes narrower or "
              "wider at the same height, the gems, buttons, sustains, strings and strike line effects with them; 100 = "
              "as on the console");
  REX_SETTING(std::string, highway_style, "original",
              "The note highway's look: original, or dark (the community's black highway)");
  REX_SETTING(bool, miss_lower, true,
              "Your instrument's track lowered on a miss or a strum without a note, to ghwor_miss_volume; false: "
              "never lowered. true = as on the console");
  REX_SETTING(i32, miss_volume, 0,
              "How much of your instrument's track stays when you miss a note or strum without one, in percent "
              "(0-100 by 10 in the launcher; guitar and bass): 0 = muted until the next hit, as on the console; "
              "100 = never muted");
  REX_SETTING(bool, whammy_sound, true,
              "The whammy bar bends a held sustain's pitch; false keeps the pitch (the bar still wobbles the note "
              "and fills Star Power). true = as on the console");
  // src/native_x_renderer_ghwor.cpp
  REX_SETTING(bool, upscale_after_effects, false,
              "With DLSS, DLAA or FSR 3.1: the upscaler's view ends at the composite's copy after the bloom and "
              "the depth of field (< 0x82641558) instead of the 3D scene's copy before them (< 0x8264C1B8), so "
              "those passes and the composite's first run at the upscaler's input resolution and the upscaler "
              "takes their image; the composite's second pass, the note highway and the HUD stay at the "
              "output's. Faster at a high output resolution, and the bloom and the depth of field look "
              "different. Read at startup");
  // src/note_effects.cpp
  REX_SETTING(bool, fx_hit_burst, true,
              "The burst of flames and sparks on the strike line when you hit a note; false hides it. true = as on "
              "the console");
  REX_SETTING(bool, fx_open_note, true,
              "The wave across the highway when you hit an open note or a kick; false hides it. true = as on the "
              "console");
  REX_SETTING(bool, fx_star_power_burst, true,
              "The blue burst on a hit while your Star Power is on; false hides it. true = as on the console");
  REX_SETTING(bool, fx_sustain, true,
              "The sparks on the strike line while you hold a sustained note (and the bass's open sustains' "
              "glow); false hides them. true = as on the console");
  // src/online_text.cpp
  REX_SETTING(bool, online_text, true,
              "The online menus as on the PlayStation 3, as online play here is through Steam: \"FIND ONLINE "
              "PLAYERS\" and the other lobby texts that name Xbox LIVE in the game's PS3 words (in its language), "
              "and no Xbox LIVE Party item in Options; with online play, no Facebook / Twitter prompt at a "
              "profile's first online start (false: as on the Xbox 360)");
  // src/players.cpp
  REX_SETTING(bool, kind_follows_controller, true,
              "A slot played on another kind of controller than the game was told of (the keyboard playing "
              "guitar where the slot's controller sings) is asked for its kind again, outside a song; off: "
              "the kind of the controller the slot had when it connected, as before");
  REX_SETTING(bool, profile_follows_press, true,
              "The first controller to press a button when the game starts plays with the profile; off: the "
              "first controller connected does, as before");
  // src/screen_fx.cpp
  REX_SETTING(bool, fx_ambient_occlusion, true,
              "Screen effects: the game's own ambient occlusion (0x800: the stage's corners darkened, computed "
              "at 640x360 before the band is drawn); false = off, its passes skipped");
  REX_SETTING(bool, fx_bloom, true,
              "Screen effects: the bloom, the glow around lights and bright surfaces; false = off");
  REX_SETTING(bool, fx_color, true,
              "Screen effects: the color correction (brightness, contrast, saturation): each venue's look, fades "
              "to black, the image greyed while the rock meter is red; false = off, and the grain with it");
  REX_SETTING(bool, fx_depth_of_field, true,
              "Screen effects: the depth of field, the background blurred in some camera shots and behind the "
              "menus and the pause menu; false = off");
  REX_SETTING(i32, fx_depth_of_field_strength, 100,
              "Screen effects: the depth of field's strength in percent (0, 25, 50, 75 or 100 in the launcher): "
              "how much of the blurred copy is mixed into what is out of focus; 100 = as on the console, 0 = off");
  REX_SETTING(bool, fx_depth_of_field_ultrawide, true,
              "Screen effects, on a screen wider than 16:9: the depth of field's blur as wide across as down, as "
              "on the console (its horizontal pass narrowed by the factor the 3D views are widened by); false = "
              "as the game draws it, wider across by that factor");
  REX_SETTING(bool, fx_grain, true,
              "Screen effects: the film grain over the image; false = off (always off while the color "
              "correction is off)");
  REX_SETTING(bool, fx_motion_blur, true,
              "Screen effects: the motion blur, the 3D scene smeared along the camera's and the band's moves "
              "(not at camera cuts); false = off");
  REX_SETTING(i32, fx_motion_blur_strength, 100,
              "Screen effects: the motion blur's length in percent (0 to 200 in the launcher): the game's "
              "camera and object multipliers scaled; 100 = the game's own, 0 = off");
  REX_SETTING(bool, fx_vignette, true,
              "Screen effects: the vignette, the corners darkened where a venue or a moment turns it on; "
              "false = off");
  // src/song_clock.cpp
  REX_SETTING(bool, song_clock_exact, true,
              "The song's clock advanced by the time between the vertical blanks themselves: it no longer gains "
              "on the music with V-Sync off (a blank counted twice when frames run faster than the blanks) nor "
              "at a hitch longer than 10 blanks. false = the game's own sums of the last blanks' intervals");
  // src/song_lists.cpp
  REX_SETTING(bool, song_lists, true,
              "The song list sorted by source: the player's own songs (Clone Hero, Rock Band, WT:DE) under a row for "
              "each list, the folder that holds them, and the jump menu's Clone Hero / Rock Band / WT:DE open their "
              "lists. "
              "false = one row a source, as the game has it");
  // src/song_sort.cpp
  REX_SETTING(bool, songlist_ignore_the, false,
              "The song list sorts titles and artists without a leading \"The\", as on the console. false = "
              "\"The\" counts (\"The Unforgiven\" under T)");
  // src/song_sync.cpp
  REX_SETTING(bool, song_start_sync, true,
              "A song's music started with its notes: a song that follows another (a chapter's next part, after "
              "a cinematic) no longer starts its clock past the music's start with an audio calibration larger "
              "than the video's (the notes then stayed ahead of the music until a pause), and above 60 FPS the "
              "music starts within a frame of its time. false = the game's own arithmetic");
  // src/split_render.cpp
  REX_SETTING(bool, scene_every_frame, false,
              "The 3D scene (the venue, the crowd and the band) drawn in every frame: the engine's split render "
              "mode off. false = as on the console: half of the scene in one frame, the other half in the next, "
              "so the scene is drawn at half the frame rate (the note highway and the HUD at the full rate)");
  REX_SETTING(bool, band_every_frame, true,
              "With ghwor_scene_every_frame: the band's members take a new pose in every frame, as the venue and the "
              "camera do. false = the game's own way: two of them in the even frames and two in the odd ones, which "
              "shows as a stutter when the scene is drawn in every frame");
  // src/star_power_reverb.cpp
  REX_SETTING(bool, star_power_reverb, false,
              "Guitar Hero World Tour's Star Power sound: while a player's Star Power is on, his instrument goes "
              "through an echo timed to the song, a reverb and a high pass, with World Tour's settings for each "
              "instrument; false = as on the console (Star Power raises his send to the venue's reverb)");
  REX_SETTING(bool, star_power_reverb_multi_preset, false,
              "With ghwor_star_power_reverb: one player's Star Power takes World Tour's settings for several "
              "players (no echo, a large 3 s reverb) instead of the single player ones; false = World Tour's");
  REX_SETTING(f64, star_power_reverb_send_db, 0.0,
              "With ghwor_star_power_reverb: dB added to World Tour's send of the player's instrument into the "
              "echo and the reverb (0 = World Tour's level; +4 to +8 for more of the effect; the send stops at "
              "4x, +12 dB, the engine's limit)");
  // src/thread_waits.cpp
  REX_SETTING(bool, job_wake_one, true,
              "With ghwor_wait_smart, a job queued wakes one waiting job worker (an auto-reset event "
              "set) instead of pulsing the game's manual-reset event, which woke all three for each job: two "
              "of them found it taken and slept again (false = the game's pulse)");
  REX_SETTING(i32, wait_sleep_us, 200,
              "Game threads waiting for work: sleep this many microseconds per check once the wait "
              "is longer than ghwor_wait_spin_us (0 = busy wait, as on the console)");
  REX_SETTING(bool, wait_smart, true,
              "Job workers block on the game's job event, the main thread waits for its jobs without taking "
              "the queue's lock, the render thread sleeps until shortly before the vertical blank (false = "
              "every wait sleeps in slices of ghwor_wait_sleep_us)");
  REX_SETTING(i32, wait_spin_us, 100,
              "Game threads waiting for work: busy-wait this long before sleeping");
  // src/timer.cpp
  REX_SETTING(bool, timer_fix, true,
              "Songs: keep the timer frequency the system reports (the timebase's 50 MHz) instead of the "
              "original console's 49.875 MHz; false = the original code (the audio drifts out of sync "
              "with the notes, as on the later Xbox 360 models)");
  // src/widescreen.cpp
  REX_SETTING(bool, menu_bars, true,
              "With ultrawide: black bars at the sides outside a song (the menus, the loading screens and the "
              "videos were made for 16:9); in a song the stage fills the screen");
  REX_SETTING(bool, ultrawide, false,
              "Ultrawide on the Xenos path: the game's 3D views see as much more at the sides as the window is "
              "wider than 16:9 (anamorphic, the presenter stretches the 1280x720 image; needs "
              "present_letterbox = false). With NativeXRenderer, native_x_renderer_fill_screen does this instead");
  REX_SETTING(bool, ultrawide_hud, true,
              "With ghwor_ultrawide: keep the HUD, the menus and the videos at 16:9 in the center "
              "(false = stretched)");
  REX_SETTING(bool, ultrawide_overlays, true,
              "With ultrawide, in a song: a 2D overlay over the whole screen (the red border while the rock meter "
              "is red) covers the whole width; false = kept at 16:9 in the center with the HUD");
};

// The game's settings, for the whole process (registered by RegisterSettings).
Settings& GetSettings();

// A setting of the SDK by its full name ("gpu.vsync"), or of a driver module (registered only while it runs);
// nullptr when no such setting of that type is registered.
template <typename T>
rex::Setting<T>* FindSetting(std::string_view name) {
  rex::Result<rex::SettingBase*> found = REX_SETTINGS().Find(name);
  if (!found || !*found || (*found)->GetType() != rex::detail::TypeOf<T>()) {
    return nullptr;
  }
  return static_cast<rex::Setting<T>*>(*found);
}

// Its value, or `fallback` when it is not registered.
template <typename T>
T SettingValue(std::string_view name, const T& fallback) {
  rex::Setting<T>* setting = FindSetting<T>(name);
  return setting ? setting->Get() : fallback;
}

// Registers the game's settings and their old names (ghwor_<name>, imported_<name>). From GhworApp::OnConfigure.
rex::Result<void> RegisterSettings(rex::SettingsRegistry& registry);

}  // namespace ghwor
