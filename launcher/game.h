// This game's profile: everything the launcher knows about the game it belongs to. The launcher's code is the same for
// every game (the RecompLauncher submodule, recomp_launcher\, with game_types.h for the types below); game.h, game.cpp
// (the game's own texts) and palette.h (its colors) are each game's, with the art (launcher\art), the icon
// (res\icon.ico), the resource script (res\launcher.rc) and the version (res\version.h). The names and the options the
// game executable shares are src/project.h's.

#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "dlc_disc_names.h"
#include "game_types.h"
#include "gxnova_mode.h"
#include "project.h"
#include "version.h"

namespace launcher::game {

// --- Names ---

// The game, as the texts name it ("the .iso file of %s").
inline constexpr const char* kName = GAME_TITLE;
// The recompiled executable and the launcher, side by side; the launcher's name is its window's title.
inline constexpr const char* kRecompExecutable = GAME_EXE;
inline constexpr const char* kLauncherExecutable = GAME_LAUNCHER GAME_EXE_SUFFIX;
inline constexpr const char* kLauncherName = GAME_EDITION;
// The game's settings next to it: its base file (src/startup.cpp writes the defaults) and what the launcher saves.
inline constexpr const char* kConfigFile = GAME_CONFIG;
inline constexpr const char* kOptionsFile = GAME_OPTIONS;
// The game's user data when its folder cannot be written: Documents\<this> (the SDK's default, the app's name).
inline constexpr const char* kDocumentsFolder = "ghwor";
// res\version.h.
inline constexpr const char* kVersion = RECOMP_VERSION_STR;

// --- The look ---

// The title the Play page shows over the art: a small line above, the name below.
inline constexpr const char* kArtKicker = "GUITAR HERO";
inline constexpr const char* kArtTitle = "Warriors of Rock";
// The mark in the header's logo while the game's icon is unknown: an icon's SVG paths in a 24-unit box, stroked as the
// launcher's icons are (ui.cpp). A guitar pick with a star (the mockup's, local_docs/launcher_design; GH5's too).
inline constexpr const char* kBrandIcon =
    "<path d='M12 21c-4-4-8-9-8-13 0-3 4-5 8-5s8 2 8 5c0 4-4 9-8 13z'/>"
    "<path d='M12 6.5l1.2 2.6 2.8.3-2.1 1.9.6 2.8-2.5-1.4-2.5 1.4.6-2.8-2.1-1.9 2.8-.3z'/>";
// The header's name beside the logo, on two lines (in capitals); an empty title: the art's (kArtTitle) alone.
inline constexpr const char* kBrandTitle = "GUITAR HERO";
inline constexpr const char* kBrandSubtitle = "Warriors of Rock";
// Where the art under the pages (launcher\art\background.svg, 1280 x 760) is cropped in a window of another shape: the
// point kept in view, as fractions of its width and height. The emblem (464..943 x 38..600): in a 21:9 window it is
// centered between the header and the footer; the sides are cropped evenly, as the mockup's cards and title sit.
inline constexpr float kArtFocusX = 0.5f;
inline constexpr float kArtFocusY = 0.2f;
// The logo's mark on a disc instead of a rounded square.
inline constexpr bool kBrandRound = false;
// The titles in capitals (the game's own texts that the launcher shows as titles).
inline constexpr bool kUppercaseTitles = false;

// --- The disc ---

// The disc's executable, at its root and in assets\ once extracted; extracted last, so that its presence marks a
// complete installation.
inline constexpr const char* kDiscExecutable = GAME_XEX;
// The disc this build was recompiled from (src/startup.cpp checks the same CRC at the game's start).
inline constexpr uint32_t kTitleId = 0x41560883;
inline constexpr uint32_t kExecutableCrc32 = 0x62201F03;
inline constexpr const char* kRegion = "USA";
// The game's files on that disc (1355 files): the space the first run asks for before an ISO is chosen.
inline constexpr uint64_t kInstalledBytes = 6385225225;
// How many files the disc has in each folder of data\: with fewer, Play says that the game is incomplete.
inline constexpr GameFolder kGameFolders[] = {
    {"data/anims", 2},
    {"data/compressed", 2},
    {"data/compressed/FXFILES", 1},
    {"data/compressed/JAMS", 1},
    {"data/compressed/PAK", 551},
    {"data/compressed/SONGS", 167},
    {"data/compressed/UI_IMAGES/LOADING", 19},
    {"data/compressed/ZONES", 20},
    {"data/memcard", 2},
    {"data/movies", 1},
    {"data/moviestreams", 31},
    {"data/music", 541},
    {"data/pak/archive", 6},
    {"data/scripts/engine", 1},
    {"data/streams", 4},
};
// The game's frame: the Xenos path's scales and NativeXRenderer's internal resolutions are multiples of it.
inline constexpr int kFrameWidth = GAME_FRAME_WIDTH;
inline constexpr int kFrameHeight = GAME_FRAME_HEIGHT;

// --- Updates ---

// This project's releases (updater.cpp): GitHub's API for them, newest first, and their page. Empty: the launcher
// does not look for updates, and its Updates page only shows the version. Set from the first release on, while the
// repository is still private (the check fails until it is public, and the releases made then are found).
inline constexpr const char* kReleasesApi = "https://api.github.com/repos/ElGuslml/GHWoR-Ultimate-Edition/releases?per_page=20";
inline constexpr const char* kReleasesPage = "https://github.com/ElGuslml/GHWoR-Ultimate-Edition/releases";

// --- GXNova's modules (gxnova_mode.h) ---

// Where each of the launcher's modules runs: standalone (the game from its releases), or started by RecompLauncher
// (with or without the game's recomplauncher.json). RecompLauncher's rules: no self-update and no administrator under
// it; with the game's file, its Easy Setup (the --prepare step) and its save backups in place of the launcher's.
inline constexpr gxnova::ModuleTable kModules = gxnova::kDefaultModules;

// --- The game's own options (a cvar each; empty: the game has no such option, and the launcher no row) ---

// NativeXRenderer draws this game (src/native_x_renderer_ghwor.cpp): the Graphics page's renderer cards, its
// internal resolution, antialiasing and image format. False: the game is drawn by Xenos only, and the launcher says
// nothing of NativeXRenderer.
inline constexpr bool kHasNativeXRenderer = GAME_HAS_NATIVE_X_RENDERER;
// The renderer chosen until the player picks one (an options file without native_x_renderer): NativeXRenderer once a
// full play test has gone through it (as in POTCAWE, its D56), the Xenos path until then. NativeXRenderer, as in GH5
// (its 575136e), with SMAA on the scene's copy.
inline constexpr bool kNativeXRendererDefault = true;
// The antialiasing row's DLAA (NativeXRenderer's D47: NVIDIA DLSS on the main 3D view, jittered), and with it the Video
// page's AMD FSR 3.1 and NVIDIA DLSS. The game's split render stays on with them (src/options.cpp, as on the console)
// and they run once a pair of frames, the view paused in the stage's frame and finished in the band's, at the whole
// scene's copy before the screen effects (NativeXRenderer's D159; each camera cut starts their history again,
// src/camera_cuts.cpp, D158). Played in a song (2026-11-10, docs/technical/native-x-renderer-ghwor.md's DLAA, DLSS and FSR 3.1):
// DLSS Quality and Performance at 3840x2160, the motion as smooth as SMAA's, no ghosting on the band, 60 FPS held with
// the CNN model on an RTX A2000; DLAA and FSR 3.1 the same. Far lit windows that flickered with all of them, drawn
// again by the bloom after the upscale point, no longer do (NativeXRenderer's D161). Before D159 DLSS needed the split
// off, where the 3D looked less smooth.
inline constexpr bool kHasDlaa = true;
// The Video page's DLSS model row, after the upscaling quality while the upscaler is NVIDIA DLSS (RecompLauncher
// 3.24.0): Transformer, NVIDIA's own default, Transformer K, the first Transformer model in every mode (3.26.0,
// lighter than the default in Performance and Ultra Performance), or CNN (NativeXRenderer's
// native_x_renderer_dlss_model), lighter: on the RTX A2000 at 3840x2160 CNN held 60 FPS where the Transformer model
// did not.
inline constexpr bool kHasDlssModel = true;
// Resolutions below the game's 720 lines (RecompLauncher 3.27.0, NativeXRenderer's D174 and D175), for weaker graphics
// cards: the internal resolution also offers 540, 480 and 360 lines, FSR 1's and NIS's Quality goes below 720 too (on a
// 1080p screen Performance draws 540 lines, Ultra Performance 360), and "Lower resolution for" chooses what they lower:
// the 3D scene only (the venue, the band and the crowd, enlarged at the scene's copy before the screen effects, where
// DLSS runs; the note highway, the HUD and the effects at the screen's resolution) or the whole image (the lightest:
// at 3440x1440 the GPU's frame 2.3 -> 1.05 ms at 360 lines, against 2.05 ms for the scene alone at half).
inline constexpr bool kLowResolutions = true;

// The Graphics page's shadow quality row: NativeXRenderer draws the game's shadow maps at a scale of their own
// (native_x_renderer_shadow_scale, its D92): at least twice or four times the game's resolution. Only where it
// finds them: the depth passes with no color target that are not of the game's output size.
// Turned on once the log shows NativeXRenderer finding the game's shadow maps ("shadow map: ...") with
// native_x_renderer_shadow_scale = 4, and their image is right: here GH5's 400x400 map (EDRAM base 1709) in a song
// (2026-11-13), its filter's offsets scaled by the library (D143; src/native_x_renderer_ghwor.cpp), and the 640x360
// depth pass no longer taken for one at the render scale 1 (D144).
inline constexpr bool kShadowQuality = kHasNativeXRenderer && true;
// Settings > Graphics' Ambient occlusion and Texture detail rows (RecompLauncher 3.31; NativeXRenderer's
// native_x_renderer_ao and native_x_renderer_texture_lod_bias, found from the game's views at its upscale point): XeGTAO
// on the venue, the band and the crowd in place of the game's own (src/screen_fx.cpp turns that one off), its radius
// from the profile (src/native_x_renderer_ghwor.cpp, 0.5); the 3D view's textures half a mip level or a whole one
// sharper. The note highway and the HUD, drawn after the upscale point, are left as they are.
inline constexpr bool kAmbientOcclusion = kHasNativeXRenderer && true;
inline constexpr bool kTextureDetail = kHasNativeXRenderer && true;
// Settings > Audio's Channels row with 5.1 (RecompLauncher 3.31; src/startup.cpp's audio_speaker_config_from_output):
// the game told its speakers, Dolby Digital only with 5.1 (Automatic on a surround device); its timing kept the same
// (src/mods.cpp's ghwor_dolby_timing).
inline constexpr bool kSpeakerChoice = true;

// The Graphics page's frame rate row: kFrameRateCvar's choices (game_types.h's FrameRate) and the value without the
// key. Here src/framerate.cpp's ghwor_frame_rate, the frame rate itself: 60 as on the console, above it the emulated
// vblank's rate (src/options.cpp), which the game follows at its own speed.
inline constexpr const char* kFrameRateCvar = GAME_FRAME_RATE_CVAR;
inline constexpr bool kFrameRateIsBool = false;
// Above 240 (RecompLauncher 3.31, with V-Sync off; Gustavo, 2026-11-18): 300, 360, 480 and Unlimited (1000 Hz, the SDK's
// ceiling), experimental: the rings of src/framerate.cpp hold a 60th of a second at 1000 (local_docs/56).
// Between 60 and 120 (local_docs/73, 2.3): 72, 75, 90 and 100, for a PC that cannot hold 120. With V-Sync they are even
// on a monitor whose rate they fit (72 on 144 Hz, 75 on 150, 100 on 200), with V-Sync off or a variable refresh rate.
inline constexpr std::array<FrameRate, 14> kFrameRates{{{60, 60},
                                                        {72, 72},
                                                        {75, 75},
                                                        {90, 90},
                                                        {100, 100},
                                                        {120, 120},
                                                        {144, 144},
                                                        {160, 160},
                                                        {165, 165},
                                                        {240, 240},
                                                        {300, 300},
                                                        {360, 360},
                                                        {480, 480},
                                                        {1000, 0}}};
inline constexpr int kFrameRateDefault = 60;

// The Xenos path's MSAA turned off (src/msaa.cpp): the Graphics page's antialiasing row with Xenos, the game's own
// antialiasing (its label, "2× MSAA") or none.
inline constexpr const char* kNoMsaaCvar = "";
inline constexpr const char* kMsaaLabel = "";

// The game's cameras widened for a screen wider than 16:9 (src/widescreen.cpp), set with the Video page's image
// format; the Xenos path then stretches its image over the screen (present_letterbox = false). Empty: the format
// applies to NativeXRenderer only.
inline constexpr const char* kUltrawideCvar = GAME_ULTRAWIDE_CVAR;

// The languages the game has (game_types.h's Language): the Game page's language row, in this order. Empty: the game
// asks in its own menu, and the launcher has no row.
// The disc's text packs (DATA/COMPRESSED/PAK/qs_*.pak.xen): English and French, German, Italian, Spanish (Spain's);
// the game picks one from XGetLanguage at start (GH Van Halen's and GH Metallica's packs, the same here; checked by
// Gustavo, 2026-11-08).
inline constexpr std::array<Language, 5> kLanguages{{
    {3, "Deutsch", nullptr, nullptr},
    {1, "English", nullptr, nullptr},
    {5, "Español", nullptr, nullptr},
    {4, "Français", nullptr, nullptr},
    {6, "Italiano", nullptr, nullptr},
}};

// Switches of the game's own (src/), each a boolean cvar with a row in the Settings tab (game_types.h's Toggle); their
// titles, hints and help are game.cpp's (GameTexts::toggles and toggle_help, in this order). Their places are launcher
// 3.28's (Gustavo's "propuesta A v2"), all but the screen effects off by default:
// - Effects: the screen effects (src/screen_fx.cpp, docs/fixes-from-gh-van-halen.md), all on as on the console: the
//   grain only with the color correction, under it (GH Van Halen's rule: without that pass its grain was far
//   stronger). GH Van Halen's ink blotches are not part of GH5's composite, nor of this game's (the same as GH5's): no
//   switch.
// - Display > Smoothness: the 3D scene drawn in every frame, off as on the console (the engine's split render mode off,
//   src/split_render.cpp, docs/technical/scene-every-frame.md).
// - Graphics > Upscaling, two for DLSS, DLAA and FSR 3.1 (docs/technical/native-x-renderer-ghwor.md), each shown only where it
//   does something: the upscaler's view ended after the bloom and the depth of field, which are then drawn at its input
//   size (src/native_x_renderer_ghwor.cpp's ghwor_upscale_after_effects; also the 3D scene drawn smaller, NativeXRenderer's
//   D174), and NativeXRenderer's DLSS evaluation one frame late (its D164, native_x_renderer_upscale_late, DLSS's
//   upscaling modes only, not DLAA), which evens out the two kinds of frame the split render alternates. The two are
//   independent of each other: src/options.cpp logs what the second does with and without the first.
// - Game > Starting the game: GH Metallica's boot videos shortened (the logos ended once the game has loaded, the intro
//   movie not played; src/intro.cpp, docs/technical/fixes-from-gh-metallica.md).
// - Settings > General: the players join at the bottom of the main menu, on by default; off as on the console
//   (src/player_slots.cpp, docs/technical/player-slots.md). And the song playing on the Discord profile, on by
//   default too (src/discord.cpp, docs/technical/discord.md).
// - Mods > Sound: Guitar Hero World Tour's Star Power sound, the player's instrument through World Tour's echo, reverb
//   and high pass while their Star Power is on (src/star_power_reverb.cpp, docs/technical/star-power-reverb.md).
// - Mods > Tools: the game's debug menu (src/debug_menu.cpp), before the launcher's Debug keys.
// - Mods > Stage (launcher 3.29): the crowd, hidden during songs by the game's own soundcheck cheat (src/mods.cpp,
//   docs/technical/mods.md). Mods > Sound: the whammy bar's bend of a held sustain, on as on the console (src/mods.cpp).
// - Launcher 3.30's Mods tab (Gustavo's "mods-galeria" mockup): Sound in the mockup's order, the whammy's sound first,
//   then World Tour's Star Power sound, then the track lowered on a miss (on as on the console; its volume under it).
// - Launcher 3.32: Mods > Highway's notes at the console's speed whatever the perspective (off as on the console; under
//   the perspective's row, locked at 100 %; src/mods.cpp, local_docs/66).
// - Launcher 3.37: Mods > Highway > Note effects, the flames and sparks on the strike line, each on as on the console
//   (src/note_effects.cpp): the burst on a hit, Star Power's blue one, a sustain's sparks, an open note's and a kick's
//   wave.
// - Launcher 3.38: Mods > Gameplay's infinite front-end, off as on the console (src/gameplay.cpp): HOPOs and taps
//   fretted early count as they enter the hit window, as in YARG. GXNova (2026-12-13): a row of
//   Customize > Hit window's (kChoices), governed by its preset.
// - Mods > Stage: the imported venues' (GH5's, Band Hero's) encore animation at their first song, on as in their own
//   game's career (src/imported_venues.cpp, local_docs/95); off, their stage as after the encore from the start.
// - Effects: the depth of field and the motion blur have no switch since GXNova (Gustavo, 2026-12-11): their
//   strength rows below, at 0 % off (src/screen_fx.cpp, local_docs/105).
// - Customize > Gameplay: the song's time over its progress bar, off as on the console (src/imported_scripts.cpp,
//   docs/technical/song-time.md).
inline constexpr std::array<Toggle, 24> kToggles{{
    {"ghwor_fx_bloom", true, ToggleGroup::kScreenEffects},
    {"ghwor_fx_color", true, ToggleGroup::kScreenEffects},
    {"ghwor_fx_grain", true, ToggleGroup::kScreenEffects, "ghwor_fx_color"},
    {"ghwor_fx_vignette", true, ToggleGroup::kScreenEffects},
    {"ghwor_scene_every_frame", false, ToggleGroup::kSmoothness},
    {"ghwor_upscale_after_effects", false, ToggleGroup::kUpscaling, nullptr, ToggleShown::kSceneUpscaled},
    {"native_x_renderer_upscale_late", false, ToggleGroup::kUpscaling, nullptr, ToggleShown::kDlssUpscales},
    {"ghwor_skip_intro", false, ToggleGroup::kStart},
    {"ghwor_player_slots", true, ToggleGroup::kGame},
    {"ghwor_discord", true, ToggleGroup::kGame},
    {"ghwor_debug_menu", false, ToggleGroup::kModsTools},
    {"ghwor_whammy_sound", true, ToggleGroup::kModsSound},
    {"ghwor_star_power_reverb", false, ToggleGroup::kModsSound},
    {"ghwor_crowd", true, ToggleGroup::kModsStage},
    {"ghwor_miss_lower", true, ToggleGroup::kModsSound},
    {"ghwor_highway_keep_speed", false, ToggleGroup::kModsHighway, "ghwor_highway_perspective"},
    {"ghwor_fx_hit_burst", true, ToggleGroup::kModsNoteEffects},
    {"ghwor_fx_star_power_burst", true, ToggleGroup::kModsNoteEffects},
    {"ghwor_fx_sustain", true, ToggleGroup::kModsNoteEffects},
    {"ghwor_fx_open_note", true, ToggleGroup::kModsNoteEffects},
    {"ghwor_imported_encore_intro", true, ToggleGroup::kImportedVenues},
    {"ghwor_show_lyrics", false, ToggleGroup::kModsGameplay},
    {"ghwor_song_time", false, ToggleGroup::kModsGameplay},
    {"ghwor_hit_window_band", false, ToggleGroup::kModsTiming},
}};

// Rows of the game's own with several values (game_types.h's Choice, launcher 3.29): Mods > Highway, the note
// highway's size (40-120 % by 5, Gustavo's steps), its width at the same height (50-120 % by 5), its length in time (the console's highway continued
// in its own perspective, the notes seen earlier at the same speed: 100, 125, 150, 170 %), its perspective (25-150 % of
// the console's compression by 25: flatter or steeper) and its opacity (0-100 % by 10; its black look is the gallery's
// Dark, kHighwayGallery.dark_entry), each a change of the game's script data when it starts (src/mods.cpp, docs/technical/mods.md). Mods > Sound: how much of the
// player's instrument track stays on a miss (0-100 % by 10, Gustavo's steps; 0 = muted as on the console). Their titles, hints, help and the values'
// names are game.cpp's (GameTexts::choices, choice_help, choice_values).
inline constexpr const char* kHighwayScales[] = {"40",  "45",  "50",  "55",  "60",  "65",  "70",  "75",  "80",
                                                 "85",  "90",  "95",  "100", "105", "110", "115", "120"};
inline constexpr const char* kHighwayWidths[] = {"50", "55",  "60",  "65",  "70",  "75",  "80", "85",
                                                 "90", "95", "100", "105", "110", "115", "120"};
inline constexpr const char* kHighwayLengths[] = {"100", "125", "150", "170"};
inline constexpr const char* kHighwayPerspectives[] = {"25", "50", "75", "100", "125", "150"};
inline constexpr const char* kHighwayOpacities[] = {"100", "90", "80", "70", "60", "50", "40", "30", "20", "10", "0"};
inline constexpr const char* kMissVolumes[] = {"0", "10", "20", "30", "40", "50", "60", "70", "80", "90", "100"};
// Launcher 3.38: Mods > Gameplay, the sustain drop leniency: 0 (off, as on the console) to 200 ms by 5
// (Gustavo's steps; src/gameplay.cpp).
inline constexpr const char* kSustainLeniencies[] = {
    "0", "5", "10", "15", "20", "25", "30", "35", "40", "45", "50", "55", "60", "65", "70", "75", "80", "85", "90", "95", "100", "105", "110", "115", "120", "125", "130", "135", "140", "145", "150", "155", "160", "165", "170", "175", "180", "185", "190", "195", "200"};
// Customize > Gameplay, under Lyrics on screen: their size, percent of the game's own (src/lyrics.cpp); named
// (game.cpp's choice_values).
inline constexpr const char* kLyricsSizes[] = {"50", "75", "100", "125"};
// Customize > Gameplay: the lyrics' font, one of the game's own (src/lyrics.cpp).
inline constexpr const char* kLyricsFonts[] = {"original", "clean", "slanted", "titles"};
// The color they fill in with, and a border or a background behind them (src/lyrics_look.cpp).
inline constexpr const char* kLyricsColors[] = {"original", "light_blue", "green", "yellow",
                                                "orange",   "red",        "pink",  "purple"};
inline constexpr const char* kLyricsOutlines[] = {"original", "border", "background"};
// Effects (src/screen_fx.cpp, local_docs/105): the depth of field's strength, the blurred copy's share at most (100 %
// the console's; Rock Band 2's steps), and the motion blur's length, both of its multipliers (100 % the game's; above
// 60 FPS its streaks are shorter than the console's, hence up to 200 %). GXNova (Gustavo, 2026-12-11): 0 % is the
// effect off, in place of their switches (ghwor_fx_depth_of_field / ghwor_fx_motion_blur false in an older file reads
// as 0 %).
inline constexpr const char* kDofStrengths[] = {"0", "25", "50", "75", "100"};
inline constexpr const char* kMotionBlurStrengths[] = {"0", "25", "50", "75", "100", "150", "200"};
// GXNova (2026-12-13): Customize > Hit window, how guitar and bass notes are judged (src/hit_engine.cpp,
// docs/technical/hit-engine.md, local_docs/154): a preset, Default (WoR's own, its window placed around the note), Casual and
// Precise or Custom, and the rows it governs (kPresetValues). The switches are rows of two values ("false", "true") so
// that they come in this order with the others. 2026-12-15 (Gustavo: too many of them, some undoing others): three
// window types, the size only with those that use it, half of the window before the note always. 2026-12-20
// (local_docs/181): Casual and Precise have rules of their own (YARG's two of 2.0.0 kept in the game, not offered),
// Custom Casual's rules with its rows, and "Center the window on the buttons" a row shown with Default only (the
// others are always centered).
inline constexpr const char* kHitPresets[] = {"wor", "casual", "precise", "custom"};
inline constexpr const char* kHitWindows[] = {"wor", "fixed", "yarg", "dynamic"};
inline constexpr const char* kHitWindowSizes[] = {"60",  "70",  "80",  "90",  "100", "110", "120", "130", "140",
                                                  "150", "160", "170", "180", "190", "200", "216", "250", "300"};
inline constexpr const char* kHitWindowMins[] = {"20", "25", "30", "35", "40", "45", "50", "60", "70", "80", "100"};
inline constexpr const char* kStrumLeniencies[] = {"0",  "10", "20", "25", "30", "34", "40", "50",
                                                   "60", "66", "70", "80", "84", "90", "100"};
inline constexpr const char* kOffOn[] = {"false", "true"};
inline constexpr std::array<Choice, 22> kChoices{{
    {"ghwor_highway_scale", kHighwayScales, "100", ToggleGroup::kModsHighway, " %"},
    {"ghwor_highway_width", kHighwayWidths, "100", ToggleGroup::kModsHighway, " %"},
    {"ghwor_highway_length", kHighwayLengths, "100", ToggleGroup::kModsHighway, " %"},
    {"ghwor_highway_perspective", kHighwayPerspectives, "100", ToggleGroup::kModsHighway, " %"},
    {"ghwor_highway_opacity", kHighwayOpacities, "100", ToggleGroup::kModsHighwayLook, " %"},
    {"ghwor_miss_volume", kMissVolumes, "0", ToggleGroup::kModsSound, " %", false, "ghwor_miss_lower"},
    {"ghwor_lyrics_size", kLyricsSizes, "100", ToggleGroup::kModsGameplay, " %", false, "ghwor_show_lyrics"},
    {"ghwor_lyrics_font", kLyricsFonts, "original", ToggleGroup::kModsGameplay, "", true},
    {"ghwor_lyrics_color", kLyricsColors, "original", ToggleGroup::kModsGameplay, "", true},
    {"ghwor_lyrics_outline", kLyricsOutlines, "original", ToggleGroup::kModsGameplay, "", true},
    {"ghwor_sustain_leniency_ms", kSustainLeniencies, "0", ToggleGroup::kModsGameplay, " ms"},
    {"ghwor_fx_depth_of_field_strength", kDofStrengths, "100", ToggleGroup::kScreenEffects, " %", false, nullptr,
     "ghwor_fx_depth_of_field"},
    {"ghwor_fx_motion_blur_strength", kMotionBlurStrengths, "100", ToggleGroup::kScreenEffects, " %", false, nullptr,
     "ghwor_fx_motion_blur"},
    {"ghwor_hit_preset", kHitPresets, "wor", ToggleGroup::kModsTiming, "", true},
    {"ghwor_hit_window", kHitWindows, "wor", ToggleGroup::kModsTiming, "", true, nullptr, nullptr, "ghwor_hit_preset"},
    {"ghwor_hit_window_ms", kHitWindowSizes, "140", ToggleGroup::kModsTiming, " ms", false, nullptr, nullptr,
     "ghwor_hit_preset", "ghwor_hit_window", "fixed|yarg"},
    {"ghwor_hit_window_min_ms", kHitWindowMins, "40", ToggleGroup::kModsTiming, " ms", false, nullptr, nullptr,
     "ghwor_hit_preset", "ghwor_hit_window", "yarg"},
    {"ghwor_strum_leniency_ms", kStrumLeniencies, "34", ToggleGroup::kModsTiming, " ms", false, nullptr, nullptr,
     "ghwor_hit_preset"},
    {"ghwor_strum_miss_overstrum", kOffOn, "false", ToggleGroup::kModsTiming, "", false, nullptr, nullptr,
     "ghwor_hit_preset"},
    {"ghwor_anti_ghosting", kOffOn, "false", ToggleGroup::kModsTiming, "", false, nullptr, nullptr, "ghwor_hit_preset"},
    {"ghwor_infinite_front_end", kOffOn, "false", ToggleGroup::kModsTiming, "", false, nullptr, nullptr,
     "ghwor_hit_preset"},
    {"ghwor_hit_window_centered", kOffOn, "false", ToggleGroup::kModsTiming, "", false, nullptr, nullptr, nullptr,
     "ghwor_hit_preset", "wor"},
}};

// What each preset of Customize > Hit window sets (src/hit_engine.cpp's Resolve, which the game follows; Custom: the
// rows' own values, with Casual's rules). Default: WoR's own; Casual and Precise: docs/technical/hit-engine.md's table
// (what the rows cannot show is in the preset's help). The infinite front-end off is, outside Default, Precise's (a
// third of the window after a fret change).
inline constexpr PresetValue kPresetValues[] = {
    {"ghwor_hit_preset", "wor", "ghwor_hit_window", "wor"},
    {"ghwor_hit_preset", "wor", "ghwor_strum_leniency_ms", "34"},
    {"ghwor_hit_preset", "wor", "ghwor_strum_miss_overstrum", "false"},
    {"ghwor_hit_preset", "wor", "ghwor_anti_ghosting", "false"},
    {"ghwor_hit_preset", "wor", "ghwor_infinite_front_end", "false"},
    {"ghwor_hit_preset", "casual", "ghwor_hit_window", "fixed"},
    {"ghwor_hit_preset", "casual", "ghwor_hit_window_ms", "140"},
    {"ghwor_hit_preset", "casual", "ghwor_strum_leniency_ms", "84"},
    {"ghwor_hit_preset", "casual", "ghwor_strum_miss_overstrum", "true"},
    {"ghwor_hit_preset", "casual", "ghwor_anti_ghosting", "false"},
    {"ghwor_hit_preset", "casual", "ghwor_infinite_front_end", "true"},
    {"ghwor_hit_preset", "precise", "ghwor_hit_window", "dynamic"},
    {"ghwor_hit_preset", "precise", "ghwor_strum_leniency_ms", "66"},
    {"ghwor_hit_preset", "precise", "ghwor_strum_miss_overstrum", "true"},
    {"ghwor_hit_preset", "precise", "ghwor_anti_ghosting", "true"},
    {"ghwor_hit_preset", "precise", "ghwor_infinite_front_end", "false"},
};

// Launcher 3.30: the Mods tab's Highway section, its gallery of the player's pictures (src/highway_images.cpp reads
// the cvars) and its preview, drawn from the installed game's own textures: Highway_Guitar_01 and the gems' parts in
// pak\highway\basic_gems\basic_gems.tex, inside data/compressed/ZONES/z_in_game.pak.xen (local_docs/52).
inline constexpr bool kHighwayPreview = true;
inline constexpr HighwayGallery kHighwayGallery{
    "ghwor_highway_folder",     "ghwor_highway_image",       "ghwor_highway_random_from", "ghwor_highway_favorites",
    "ghwor_highway_dim",        "ghwor_highway_image_dims",  L"Highways",
    "ghwor_highway_scale",      "ghwor_highway_length",      "ghwor_highway_perspective", "ghwor_highway_opacity",
    "ghwor_highway_style",      "dark",                      "ghwor_highway_keep_speed",
    "ghwor_highway_hidden",
    "ghwor_highway_width",
    true,  // Dark is in the gallery; the style's cvar, the row until 2.3.0, is only read
};
inline constexpr HighwayAssets kHighwayAssets{
    L"data/compressed/ZONES/z_in_game.pak.xen",
    0xF3FB8221,  // pak\highway\basic_gems\basic_gems.tex
    0xCC8983D6,  // Highway_Guitar_01
    0x388DD606,  // sidebar02
    0x2ED9AC77,  // string
    0x12871CA5,  // FretBar_Med01_DNC
    0x452CB6D1,  // button_grey_Collar01 (the strike line's rings)
    0xCFA3D7FA,  // button_grey_Base01 (a gem's rim)
    0x15517A60,  // Button_Grey_Gradient01 (a gem's colored body)
    0xA8561777,  // Button_grey_Cap01 (a gem's cap)
    0x8A1231A7,  // WhammyBAR_Grey_wide (a sustain)
    // guitar_tweaks.qb's highway_guitar1 (src/mods.cpp).
    655.0f, 350.0f, 160.0f, 512.0f, 1.00108, 1.00125, 1024, 1.5f, 50.0f, 1.5f,
    nullptr, 0, nullptr, nullptr, 1.0f,
    720.0f,  // the scale keeps the screen's bottom still (src/mods.cpp)
};
// The preview as this game draws its highway, its effects off with their rows (src/note_effects.cpp).
inline constexpr HighwayScene kHighwayScene{
    true, "ghwor_fx_hit_burst", "ghwor_fx_star_power_burst", "ghwor_fx_sustain", "ghwor_fx_open_note",
    "ghwor_gem_colors", L"data/compressed/PAK/qb",
};

// --- Downloadable content ---

// The DLC page (page_dlc.cpp, dlc.h; docs/technical/dlc.md): the player's DLC folder, its packages read by the game where they
// are (SDK change 80, content_packages.txt); packages extracted by launchers before 3.16 still read. Checked with a
// collection of 191 packages on a hard disk (154 for this game) and a Guitar Hero 5 package: its songs show in
// Quickplay+.
inline constexpr bool kHasDlcPage = true;
inline constexpr DlcMode kDlcMode = DlcMode::kFolder;

// Which packages the game reads (docs/technical/dlc.md; GH5Recomp's local_docs/20). Its script 5A4B6A0C resolves every content
// folder by a manifest, as Guitar Hero 5: a package is known by the QBKey of its display name (sub_823B0A48; its first
// 42 characters, XCONTENT's length: the community's packs with longer names carry the manifest of the first 42, "All
// Nightmare Long - GHWT" and "Free Bird Wii Edition") and must carry "cmanifest_<key>.pak.xen", be named in another
// package's, or be in the content index on the disc (dlc_disc_names.h: Guitar Hero 5's DLC among them). One it cannot
// resolve it reports damaged.
inline constexpr DlcRule kDlcRule{.manifest_prefix = "cmanifest_",
                                  .name_length = 42,
                                  .known_names = kDlcDiscNames,
                                  .foreign = DlcForeign::kDamaged};
// The content index of every package (RecompLauncher's dlc_index.h; local_docs/159, docs/technical/dlc.md): the game loads the
// song lists of one package only, the one whose cdl<N>.pak has the highest number, so before each Play the launcher
// merges every package's into its own (DLC folder\gxnova-dlc-index, cdl2147483647).
inline constexpr bool kDlcIndex = true;
// DLC > Setlist Manager, by Jazzverso (the launcher's setlists.h; docs/technical/dlc.md): the downloaded songs told apart
// by the game they come from, each game a source of the song list (src/song_sources.cpp adds them).
inline constexpr bool kSetlistManager = true;
// World Tour's downloaded songs without the official "Guitar Hero World Tour DLC Patch" (the launcher's dlc_charts.h;
// docs/technical/dlc.md): their charts converted from their own packages into DLC folder\gxnova-dlc-charts, once the
// player accepts it.
inline constexpr bool kDlcCharts = true;

// --- Mod packs ---

// The Mods tab's Packs section (RecompLauncher next, mod_packs.h; docs/technical/mods.md): the players' mods as folders of
// files in <user data>\Mods, each switched on or off, a pack with patches made from the player's own game files when it
// is switched on. The game mounts the packs on over its files (src/startup.cpp's ConfigureModPacks, the SDK's
// game_data_overlays).
inline constexpr bool kHasModPacks = true;
// A pack's textures\ too: images over the game's textures, drawn by NativeXRenderer.
inline constexpr bool kModPackTextures = true;

// The Mods tab's Characters section (RecompLauncher next, character_import.h; local_docs/87 and 89): GH III's cast
// imported from the player's own copy (GH III Recomp installed, its disc image or a folder) as Mods\imported-gh3; the
// game registers its archive (src/imported_characters.cpp) and leaves out the characters of imported_characters_off.
inline constexpr bool kCharacterImport = true;
// The game's cap on looks switched on at once (src/imported_scripts.h, kMaxLooks; local_docs/112): Mods > Characters
// counts against it.
inline constexpr int kCharacterImportMaxLooks = 2048;

// Settings > General's streamer mode (src/streamer.cpp, docs/technical/streamer-mode.md): <user data>\streamer\
// currentsong.txt, by default the song, the artist and the charter, a line each.
inline constexpr StreamerMode kStreamer{"ghwor_streamer", "ghwor_streamer_format", "%s%n%a%n%c", "streamer"};

// Customize > Stage, the game's own venues (src/venues.cpp, local_docs/179 step 2): a switch each, those switched off
// gone from the band lobby's venue list, Party Play's pause menu and every venue the game picks itself (the start's,
// the lobby's default, the random ones). The LevelZones keys of LevelZoneArray's entries without debug_only; their
// names are the same in every language.
inline constexpr GameVenue kGameVenues[] = {
    {"load_z_punkstage", "CBGB's"},
    {"load_z_riothouse", "Metallic Lab"},
    {"load_z_houseband", "Infernal Hall"},
    {"load_z_mansionstudio", "Paramourn Manor"},
    {"load_z_modular", "Rush - 2112"},
    {"load_z_epicstage", "Thorn Fortress"},
    {"load_z_festival", "Razorback Forest"},
    {"load_z_barbarian", "Serpent's Stronghold"},
    {"load_z_egypt", "The Stage of Kings"},
    {"load_z_finalbattle", "The Monument"},
    {"load_z_credits", "Beast Dethroned"},
    {"load_z_visualizer", "Wormhole"},
    {"load_z_cube", "Hypersphere"},
};
inline constexpr const char* kGameVenuesName = "GH WoR";
inline constexpr const char* kGameVenuesOffCvar = "ghwor_venues_off";
// Who plays a song's band and guests (DLC > Import, a game's characters; the game's Custom Settings > Special
// Characters writes it too): src/settings.h's auto_assign_characters (issue #30).
inline constexpr const char* kAutoAssignCharactersCvar = "ghwor_auto_assign_characters";

// Settings > General > Background: the game's own pictures, 1024 x 512, read from the player's files. The career map's
// illustrations of the characters, as they are and as warriors, which the game stretches over its 16:9 screen, and the
// venues' concept art of its galleries, under the captions they have there.
inline constexpr const wchar_t* kCareerMapPak = L"data/compressed/PAK/career_map.pak.xen";
inline constexpr const wchar_t* kVenueArtPak1 = L"data/compressed/PAK/venue1_galleries.pak.xen";
inline constexpr const wchar_t* kVenueArtPak2 = L"data/compressed/PAK/venue2_galleries.pak.xen";
inline constexpr const wchar_t* kVenueArtPak3 = L"data/compressed/PAK/venue3_galleries.pak.xen";
inline constexpr BackdropArt kBackdropArt[] = {
    {"axel", "Axel Steel", kCareerMapPak, 0xDEB44F89, false, false, 1.0f, 0.0f, 16.0f / 9.0f},
    {"axel_2", "Axel Steel", kCareerMapPak, 0xF9D6B1AC, false, true, 1.0f, 0.0f, 16.0f / 9.0f},
    {"casey", "Casey Lynn", kCareerMapPak, 0x23DB69AD, false, false, 1.0f, 0.0f, 16.0f / 9.0f},
    {"casey_2", "Casey Lynn", kCareerMapPak, 0xDA332898, false, true, 1.0f, 0.0f, 16.0f / 9.0f},
    {"johnny", "Johnny Napalm", kCareerMapPak, 0x976C99E4, false, false, 1.0f, 0.0f, 16.0f / 9.0f},
    {"johnny_2", "Johnny Napalm", kCareerMapPak, 0x46359A7F, false, true, 1.0f, 0.0f, 16.0f / 9.0f},
    {"judy", "Judy Nails", kCareerMapPak, 0x75AB8E71, false, false, 1.0f, 0.0f, 16.0f / 9.0f},
    {"judy_2", "Judy Nails", kCareerMapPak, 0xC9D08320, false, true, 1.0f, 0.0f, 16.0f / 9.0f},
    {"lars", "Lars Umlaut", kCareerMapPak, 0xB7A286C8, false, false, 1.0f, 0.0f, 16.0f / 9.0f},
    {"lars_2", "Lars Umlaut", kCareerMapPak, 0xF20CDCEA, false, true, 1.0f, 0.0f, 16.0f / 9.0f},
    {"newmale", "Austin Tejas", kCareerMapPak, 0x0310D6CE, false, false, 1.0f, 0.0f, 16.0f / 9.0f},
    {"newmale_2", "Austin Tejas", kCareerMapPak, 0xCF3D9E2A, false, true, 1.0f, 0.0f, 16.0f / 9.0f},
    {"newfemale", "Echo Tesla", kCareerMapPak, 0xEEABA6F7, false, false, 1.0f, 0.0f, 16.0f / 9.0f},
    {"newfemale_2", "Echo Tesla", kCareerMapPak, 0x91BC8F17, false, true, 1.0f, 0.0f, 16.0f / 9.0f},
    {"pandora", "Pandora", kCareerMapPak, 0x662A1FFE, false, false, 1.0f, 0.0f, 16.0f / 9.0f},
    {"pandora_2", "Pandora", kCareerMapPak, 0xF2C3B7F7, false, true, 1.0f, 0.0f, 16.0f / 9.0f},
    {"demigod", "The Demigod", kCareerMapPak, 0x5AF58E13, false, false, 1.0f, 0.0f, 16.0f / 9.0f},
    {"gh6_barbarian_stage", "Serpent's Stronghold", kVenueArtPak3, 0x52102BA3, true},
    {"gh6_cbgb", "CBGB's", kVenueArtPak3, 0x1AD1BA8F, true},
    {"gh6_dark_forest", "Razorback Forest", kVenueArtPak3, 0xB92892C6, true},
    {"gh6_demon_club", "Infernal Hall", kVenueArtPak3, 0x5D759404, true},
    {"gh6_egypt", "The Stage of Kings", kVenueArtPak3, 0xFCA70115, true},
    {"gh6_mansion", "Paramourn Manor", kVenueArtPak3, 0x39E06837, true},
    {"gh6_medieval_stage", "Thorn Fortress", kVenueArtPak3, 0x3CAC8668, true},
    {"gh6_rooftop", "Metallic Lab", kVenueArtPak3, 0x262A663D, true},
    {"quest", "The Final Battle", kCareerMapPak, 0x69A720AD, true, false, 1.0f, 0.4f, 16.0f / 9.0f},
    {"rush", "Rush - 2112", kCareerMapPak, 0xB8E5819D, true, false, 1.0f, 0.4f, 16.0f / 9.0f},
    {"gh5_collider", "Club Boson", kVenueArtPak2, 0xE8D41069, true},
    {"gh5_dublin", "O'Connell's Corner", kVenueArtPak2, 0xF590F987, true},
    {"gh5_freakshow", "The Sideshow", kVenueArtPak2, 0x3E721DC2, true},
    {"gh5_guitar_henge", "Guitarhenge", kVenueArtPak2, 0xAE6C6DB0, true},
    {"gh5_nashville", "Electric Honky Tonk", kVenueArtPak3, 0x2CD61FB1, true},
    {"gh5_new_orleans", "Angel's Crypt", kVenueArtPak3, 0x78FDBF74, true},
    {"gh5_subway", "The 13th Rail", kVenueArtPak3, 0xB03A88FA, true},
    {"gh5_vegas", "Neon Oasis", kVenueArtPak3, 0x9B030698, true},
    {"gh4_aircraft_carrier", "Rock Brigade", kVenueArtPak1, 0x3B83E6E1, true},
    {"gh4_castle", "Will Helm's Keep", kVenueArtPak1, 0xA16A171C, true},
    {"gh4_frat_house", "Phi Psi Kappa", kVenueArtPak1, 0x02548D99, true},
    {"gh4_hong_kong_harbor", "Pang Tang Bay", kVenueArtPak2, 0x2628A6B2, true},
    {"gh4_teslas_coil", "Tesla's Coil", kVenueArtPak2, 0x2FC27C66, true},
    {"gh4_credits_01", "Sunna's Chariot 1", kVenueArtPak1, 0xE89DE8E0, true},
    {"gh4_credits_02", "Sunna's Chariot 2", kVenueArtPak1, 0x7194B95A, true},
    {"gh3_backyard_party", "Starting Out Small", kVenueArtPak1, 0x832D3EA8, true},
    {"gh3_art_deco", "European Invasion", kVenueArtPak1, 0x6E16A148, true},
    {"gh3_wikker_man", "Hottest Band on Earth", kVenueArtPak1, 0x12EAAA59, true},
    {"gh3_budokan", "Live in Japan", kVenueArtPak1, 0xD000147A, true},
};

// NativeXRenderer's pipeline list (its D129, pipelines.h): Play first runs the game's --native_x_renderer_prepare_pipelines
// ("Compiling shaders") when the executable, the list (<TITLEID>.pipelines.list beside it) or the graphics driver
// changed since the last time. On when the game's NativeXRenderer profile names its shader files.
inline constexpr bool kHasPipelineList = true;

// --- The keyboard ---

// The Keyboard page's defaults where they are not the SDK's (its "Reset to defaults", and a control the files do not
// set): keybind_* cvars and their keys, as src/startup.cpp writes them for the game. The keyboard as a guitar
// (Gustavo's frets): D, F, J, K, L; the arrows strum; Space or Backspace Star Power; the sticks' other keys off, as
// W A S D, F and K would move them with the frets. Empty: the SDK's (game_types.h's KeyDefault).
inline constexpr std::array<KeyDefault, 19> kKeyboardDefaults{{
    {"keybind_a", "D"},
    {"keybind_b", "F"},
    {"keybind_y", "J"},
    {"keybind_x", "K"},
    {"keybind_left_shoulder", "L"},
    {"keybind_dpad_up", "Up"},
    {"keybind_dpad_down", "Down"},
    {"keybind_back", "Space,Backspace"},
    {"keybind_start", "Return,X"},
    {"keybind_rstick_right", "Right"},
    {"keybind_rstick_up", ""},
    {"keybind_rstick_down", ""},
    {"keybind_rstick_left", ""},
    {"keybind_rstick_press", ""},
    {"keybind_lstick_up", ""},
    {"keybind_lstick_down", ""},
    {"keybind_lstick_left", ""},
    {"keybind_lstick_right", ""},
    {"keybind_lstick_press", ""},
}};
// The keyboard playing drums (kHasDrums): its keys apart from the guitar's, in the highway's order. Five lanes, a
// Guitar Hero kit (pads on B, Y, X and A, the orange cymbal on RB, the kick pedal on LB): D red, F yellow, J blue,
// K orange, L green, Space the kick; four lanes, a Rock Band kit (no orange): K green. Backspace is Star Power (Space
// is the kick); the right stick's arrow off (a Guitar Hero kit's sticks carry its pads' velocity). The others are the
// guitar's (kKeyboardDefaults), as the menus' keys. GH Metallica's (and GH5's).
inline constexpr std::array<KeyDefault, 8> kDrumKeyboardDefaults{{
    {"keybind_b", "D"},
    {"keybind_y", "F"},
    {"keybind_x", "J"},
    {"keybind_right_shoulder", "K"},
    {"keybind_a", "L"},
    {"keybind_left_shoulder", "Space"},
    {"keybind_back", "Backspace"},
    {"keybind_rstick_right", ""},
}};
inline constexpr std::array<KeyDefault, 8> kDrumKeyboardDefaultsFourLanes{{
    {"keybind_b", "D"},
    {"keybind_y", "F"},
    {"keybind_x", "J"},
    {"keybind_right_shoulder", ""},
    {"keybind_a", "K"},
    {"keybind_left_shoulder", "Space"},
    {"keybind_back", "Backspace"},
    {"keybind_rstick_right", ""},
}};
// The Keyboard page's switch that makes the keyboard's frets strum as they are pressed (the SDK's mnk_tap_target with
// src/startup.cpp's mnk_tap_sources, the frets): the control it presses when on, the D-pad (strumming); "": no switch.
// The same on each controller's page for the controllers playing guitar (gamepad_tap_target, gamepad_tap_sources).
// Its title and hint are game.cpp's (GameTexts::keyboard_tap_title, keyboard_tap_hint).
inline constexpr const char* kKeyboardTapTarget = "dpad_down";
// The whammy bar's row on each controller playing guitar (page_controls.cpp): how far the game reads the bar, and its
// calibration (the SDK's gamepad_whammy_calibration, recomp change 60: the axis it is on, at rest and all the way).
inline constexpr bool kHasWhammy = true;
// Guitar Hero III's controller layout for a controller playing guitar, on by default (src/startup.cpp's
// gamepad_guitar_layout = "gh3"; the SDK's change 112): this game gives a plain controller the vocals, so it is told
// a controller is a guitar, and in a song the controller plays as Guitar Hero III's did, on buttons of its own (the
// launcher's "In a song" rows, the SDK's gamepad_song_binds, change 113).
inline constexpr bool kHasGh3PadLayout = true;

// --- Singing ---

// The Controls tab's microphone and each controller's part (page_controls.cpp): a recording device of the PC as each of
// the game's two USB microphones (the SDK's usb_microphone_1 and _2, recomp change 55), and a controller playing the
// game's instrument (gamepad_subtype's guitar, src/startup.cpp) or singing (a plain gamepad, XInput subtype 1, which the
// game gives the vocals; the SDK's gamepad_device_subtypes, change 56). Real guitars and drum kits keep their own.
// Their names are GameTexts::part_instrument and part_vocals.
inline constexpr bool kHasMicrophones = true;
// The microphone's gain (usb_microphone_1_gain) until the player changes it, and the Microphone's Reset: src/startup.cpp's.
inline constexpr int kMicrophoneGainDefault = -12;

// --- Drums ---

// A controller or the keyboard playing drums (launcher 3.19.1, the Instrument row): the SDK's gamepad_device_subtypes
// gives it XInput's drum kit subtype, 8. This game has GH Metallica's and GH5's code for it
// (docs/technical/fixes-from-gh-metallica.md): sub_823CF718 makes a drum kit the game's type 11 (and remembers its capability
// flags' bit 0 as 128 at +120 of the controller port), src/drums.cpp turns 11 into 10 (Guitar Hero's five lanes) at its
// first state read unless that flag is set (the game itself only while the kit held the left stick's click, a Guitar
// Hero kit's sign, so every other kit played on four lanes), and the script function UseFourLaneHighway (sub_8217F7F0 ->
// sub_8217F6C8) plays type 11 on the game's own four-lane highway, a Rock Band kit's (generate_pos_table's four lanes,
// setup_button_up_models' 4d materials, touch_glow_props_rb_drum). So the Drum kit row chooses five lanes, or four with
// the SDK's change 87 ("8:1").
inline constexpr bool kHasDrums = true;
// Launcher 3.21.1: this game does play a Rock Band kit on four lanes (above, the same code as GH5's), so the Drum kit
// row stays (the default; the changelog's guess that this engine has five lanes only does not hold here either).
inline constexpr bool kHasFourLaneDrums = true;

// --- Online ---

// Settings > Online (launcher 3.20): online play between friends (the SDK's online_play, its changes 89-103 and 106),
// through Steam (rexsteam.exe; kOnlineByAddress stays false, as in GH Metallica). docs/technical/online-play.md.
inline constexpr bool kHasOnline = true;

// --- The controls in the game's words ---

// The game's functions (game_types.h's GameControl) in groups, in the launcher's language (game.cpp); empty: the pages show the Xbox 360 controls
// (texts.cpp). The Keyboard page lists after them, under "Other controls", the ones no function is on.
const std::vector<GameControlGroup>& GameControlsFor(uint32_t language);
// The same for a controller or the keyboard playing drums (kHasDrums), five or four lanes.
const std::vector<GameControlGroup>& GameDrumControlsFor(uint32_t language, bool four_lanes);

// --- Texts of the game's own (game.cpp) ---

struct GameTexts {
  // The first run's welcome, in the game's spirit; null: the launcher's own (texts.cpp).
  const char* welcome_title;
  const char* welcome_text;
  // kToggles' rows: a title and a hint each.
  std::array<const char*, kToggles.size() * 2> toggles;
  // kToggles' help, the Settings tab's panel for the row in focus; null: the hint.
  std::array<const char*, kToggles.size()> toggle_help{};
  // kChoices' rows (launcher 3.29): a title and a hint each, their help (null: the hint) and their values' names (null
  // or missing: the value and the row's suffix).
  std::array<const char*, kChoices.size() * 2> choices{};
  std::array<const char*, kChoices.size()> choice_help{};
  std::array<std::array<const char*, 8>, kChoices.size()> choice_values{};
  // The first run's last screen (the game installed), in the game's spirit; null: the launcher's own.
  const char* done_title = nullptr;
  const char* done_text = nullptr;
  // The DLC page: where the game shows what was installed; null: nothing said.
  const char* dlc_where = nullptr;
  // The first run's extraction screen (while it runs), in the game's spirit; null: the launcher's own.
  const char* extracting_title = nullptr;
  const char* extracting_text = nullptr;
  // The Controls tab's keyboard switch for kKeyboardTapTarget, and its tip in the help.
  const char* keyboard_tap_title = nullptr;
  const char* keyboard_tap_hint = nullptr;
  // kHasMicrophones: a controller's two parts, the game's instrument and the singer's; null: the launcher's words.
  const char* part_instrument = nullptr;
  const char* part_vocals = nullptr;
  // Names for what kPresetValues set, in its order (null: the row's own name for the value, or the value and the
  // row's suffix where the row does not list it).
  std::array<const char*, std::size(kPresetValues)> preset_values{};
};
// In the language of the launcher's texts (an XLanguage); missing ones fall back to English.
const GameTexts& GameTextsFor(uint32_t language);

}  // namespace launcher::game
