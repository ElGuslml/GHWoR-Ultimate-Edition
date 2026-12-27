// ghwor - startup (see startup.h).

#include "startup.h"

#include "settings.h"

#include <native_x_renderer/native_x_renderer.h>
#include <rex/logging/log_category.h>
#include <rex/platform/file.h>
#include <rex/settings_registry.h>
#include <rex/string/text.h>

#include <algorithm>
#include <cwctype>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
#ifdef __APPLE__
#include <CoreFoundation/CoreFoundation.h>
#include <spawn.h>
#include <sys/sysctl.h>
#include <sys/wait.h>

#include <chrono>

extern char** environ;
#endif

#include "project.h"
#if GHWOR_WITH_PROFILES
#include "gxnova_mode.h"    // the launcher's modes: standalone or started by RecompLauncher
#include "install_folder.h"  // macOS: the folder that holds the .app, the launcher's and the game's
#include "profile_store.h"  // RecompLauncher's (recomp_launcher_add_profiles in CMakeLists.txt)
#endif

namespace ghwor {
namespace {

// Whether `folder` is inside the repository the build was made from (the parent of its assets\ folder): a
// development build run from out\build\. A copy anywhere else (a release package, an installation) is not, even
// on the machine that built it.
bool InsideRepository(const std::filesystem::path& folder, const std::filesystem::path& repository_assets) {
  std::error_code ec;
  auto normal = [&ec](const std::filesystem::path& p) {
    std::wstring s = std::filesystem::weakly_canonical(p, ec).generic_wstring();
    std::transform(s.begin(), s.end(), s.begin(), [](wchar_t c) { return wchar_t(std::towlower(c)); });
    if (!s.empty() && s.back() != L'/') s += L'/';
    return s;
  };
  std::wstring root = normal(repository_assets.parent_path());
  std::wstring inside = normal(folder);
  return root.size() > 1 && inside.compare(0, root.size(), root) == 0;
}

// CRC32 of the default.xex this code was recompiled from (10,006,528 bytes, title ID 41560883, version 0.0.0.1,
// media ID 664C4807).
constexpr uint32_t kGameExecutableCrc32 = 0x62201F03;

// The settings this game needs, set on the SDK's title layer before the sources are read (SetDefaults): ghwor.toml,
// GH Warriors of Rock Launcher's ghwor_options.toml and the command line (--name=value) override each one. Each
// comment says what the setting does and what the other value gives back. Before SDK 0.13 they were written into
// ghwor.toml (its flat names, now the old names the SDK takes for them).
struct Default {
  const char* name;
  const char* value;
};
constexpr Default kDefaults[] = {
    {"log.level", "info"},
    // (gpu_async_pipelines_no_frame_wait, the old SDK's: SDK 0.13 compiles pipelines without a frame wait itself, the
    // fork's change 9 upstream.)
    // Translate the shaders' control flow with if blocks instead of a switch. In POTCAWERecomp the
    // switch (the SDK's default) made the pixel shader body re-execute under GPU load and lit objects
    // turned into flat saturated colors. true = the SDK default.
    {"gpu.d3d12.dxbc_switch", "false"},
    // Clears drawn through a surface with another MSAA mode or pitch than the scene: without these
    // settings the SDK copies the render target into that alias and back around each clear. Run the
    // vertex shader of unclipped draws on the CPU to know how much EDRAM they use (the Xenia default;
    // the SDK default is false)...
    {"gpu.xenos.execute_unclipped_draw_vs_on_cpu", "true"},
    // ...and skip the copy into a render target when the draw replaces every sample of it.
    {"gpu.xenos.render_target_skip_transfers_on_overwrite", "true"},
    // Write constant full-coverage draws (clears) straight into the render targets that hold that
    // memory. Off: in KameoRecomp it removed all the geometry from a cinematic (a bug not found yet).
    {"gpu.xenos.render_target_draw_clears", "false"},
    // Keep the GPU copies of memory the CPU uploaded valid across frames. With the SDK default (true)
    // every page uploaded by the CPU is re-uploaded the next frame even if it did not change. false is
    // the original Xenia behavior (true is a hack for one game).
    {"gpu.xenos.clear_memory_page_state", "false"},
    // Anisotropic filtering for textures with mipmaps, sharper at oblique angles: 5 = 16x, 4 = 8x,
    // 3 = 4x (the SDK default), 2 = 2x, 0 = off, -1 = only what the game asks. GH Warriors of Rock Launcher's
    // "Anisotropic filtering" row sets it.
    {"gpu.anisotropic_override", "5"},
    // Start the game's audio callback at least 3 ms after its last call started (the console calls it every
    // 5.3 ms), not in the bursts of two the host device frees frames in. FMOD's mixer polls how far its
    // two-block ring has been read and missed most blocks: from the title screen on, the music played as
    // noise. Counted from the start, the callback's own work is part of the 3 ms, so a slower CPU keeps up
    // (SDK change 82; docs/technical/audio-crackling.md). 0 = the SDK default (no spacing).
    {"apu.callback_min_interval_us", "3000"},
    // Audio frames queued for the sound device (5.3 ms each): 4 is the least the SDK allows, 21 ms less
    // delay between a strum and its sound than the SDK's 8. With the calls spaced the queue stays full
    // (no gap in a whole song, measured); the game's calibration covers what is left. 8 = the SDK default.
    {"apu.max_queued_frames", "4"},
    // The SDK's audio threads (its audio worker runs the game's sound callback) in Windows' multimedia class
    // "Pro Audio", as the sound device's thread: a busy PC holds them up less.
    // false = normal priority (the SDK default).
    {"apu.thread_priority", "true"},
    // When the game's sound still comes late (its audio thread held up longer than the 21 ms queue), the silence played
    // meanwhile is made up by dropping as many of its next frames: a short skip, and the music stays with the notes (the
    // SDK default, false, plays the rest of the song that much late, until a pause).
    {"apu.keep_time", "true"},
    // The log says where a cut in the sound comes from ("[audio health]": the game's own mix, a late frame, the output),
    // for the players' reports of short silences the log said nothing about (local_docs/178). No sound is stored.
    {"apu.health_log", "true"},
    // GH Warriors of Rock Launcher's "Low latency audio" (Settings > Audio; audio_wasapi_exclusive, off by default) takes
    // the output device in exclusive mode, past Windows' audio engine. With it, 10 ms kept in the device's buffer and 2 of
    // the game's frames queued instead of 4: on a Focusrite Scarlett 2i2, 20 ms from the game's frame to the driver
    // playing it, where the shared output takes 77 ms (measured in GH Metallica). Without it these do nothing.
    {"apu.wasapi_exclusive_buffer_ms", "10"},
    {"apu.wasapi_exclusive_queue", "2"},
    // (audio_speaker_config_from_output, the old SDK's: SDK 0.13 always tells the game the speakers it plays on, the
    // fork's change 121 upstream; ghwor.dolby_timing keeps the notes' timing whatever it is told.)
    // V-Sync (GH Warriors of Rock Launcher's row writes both): NativeXRenderer presents with FIFO, each frame shown once
    // and never torn, and the game's vertical blank follows the monitor's where the frame rate is its refresh rate or a
    // whole fraction of it, so the game never runs ahead of the display. Measured in GH Metallica at 160 FPS on a 160 Hz
    // display: 4 ms from present to display, no frame dropped (MAILBOX with the SDK's timer: 16-19 ms, NVIDIA queuing
    // three frames). "immediate" and false = V-Sync off (tearing, or a G-Sync / FreeSync display following the game).
    {"native_x_renderer.present_mode", "vsync"},
    {"gpu.vblank_follows_display", "true"},
    // V-Sync in a window that does not cover its display (NativeXRenderer D182; local_docs/74, 2.1b): MAILBOX there, the
    // compositor or a display plane showing one whole picture a refresh. Measured at 160 FPS in a 1280x720 window on a
    // display plane: every frame shown, the shown frames' 1 % low 158.3-158.7 FPS (FIFO 151.6-158.6) and 2.6-3.1 ms from
    // present to display (FIFO 2.4-6.2, by its phase). A composed window (Wallpaper Engine animating the desktop behind it)
    // had FIFO's second phase: frames held a refresh longer, a 1 % low of 56 FPS. Borderless and full screen keep FIFO
    // (MAILBOX there: 10.4 ms to the display against 4.0). "vsync" = FIFO in a window too, as before.
    {"native_x_renderer.window_present_mode", "mailbox"},
    // NativeXRenderer records its DiligentCore calls on a thread of their own while its renderer's thread prepares the next
    // commands (D154, D155). Gustavo's Quest song with the venue every frame at 3440x1440: at 240 FPS every stretch at 230
    // or more (225.7 without it), the renderer's thread at about half of the frame; played at 160 and 420. false = one
    // thread, as before.
    {"native_x_renderer.record_thread", "true"},
    // NativeXRenderer's ambient occlusion (GH Warriors of Rock Launcher's Graphics row, off by default) is computed at half
    // the 3D view's width and height and enlarged onto it by depth (D184; local_docs/79): the game's own 720 lines at
    // 1440. Measured at 3440x1440 on the bench song with the venue every frame: Ultra 1.36 -> 0.41 ms of the GPU a frame,
    // the frame 3.87 -> 2.85 ms. "full" = at the view's resolution, as before.
    {"native_x_renderer.ao_resolution", "half"},
    // The ambient occlusion's denoise (NativeXRenderer D187), as Rock Band 2's: four edge-aware passes instead of two, each
    // blurring more (the pixel's own weight 0.5 instead of XeGTAO's 1.2). Without DLSS or FSR 3.1 its noise is not
    // accumulated away, and two passes left grain on the characters' skin (Gustavo, Rock Band 2 at 3440x1440, 2026-11-27).
    // With DLAA, DLSS or FSR 3.1, which accumulate it, src/options.cpp sets the library's single pass instead; above 60 FPS
    // it also has the noise change every frame.
    {"native_x_renderer.ao_denoise", "4"},
    {"native_x_renderer.ao_denoise_blur", "0.5"},
    // The ambient occlusion's strength: 1.5 (an exponent on its multiplier; 1 as computed), Gustavo's choice in Rock Band 2.
    {"native_x_renderer.ao_strength", "1.5"},
    // The ambient occlusion also spares the light of blended draws that test no depth (NativeXRenderer D-next;
    // local_docs/103): this game draws its light effects after the band, and with D188 alone a close-up's band kept its whole
    // occlusion under the light over it (its contact shadows printed on an orange or yellow wash). false = D188 alone.
    {"native_x_renderer.ao_spare_untested", "true"},
    // The ambient occlusion applied at the view's first copy, before its translucent draws (NativeXRenderer D-next-2;
    // local_docs/103): a stage light's wash or the fog drawn over the band (premultiplied or alpha blended, which hide the
    // surface) covers the occluded band instead of D188's share leaving its whole occlusion under them. false = at the end.
    {"native_x_renderer.ao_at_copy", "true"},
    // Where the vertical blank runs on the SDK's timer (a G-Sync / FreeSync display, V-Sync off): its ticks within a few
    // microseconds of their time (700 us of spinning each; without, up to half a millisecond late), as the display shows
    // each frame when it comes.
    {"gpu.vblank_timer_spin_us", "700"},
    // (critical_section_spin_us = 20, the old SDK's: SDK 0.13 watches a held guest lock for a bounded spin before its
    // waiter sleeps by itself, the fork's change 75 upstream.)
    // Report a controller (and the keyboard's emulated one) as a guitar: the game gives a plain gamepad
    // the vocals, which need a microphone. A real guitar or drum kit keeps its own kind. 8 = drum kit, 0 = the
    // SDK default (a gamepad).
    {"hid.gamepad_subtype", "6"},
    // A controller plays a song as in Guitar Hero III, which had a layout for one (the menus stay as they are: A, B, the
    // D-pad): the frets on LT (green), LB (red), RB (yellow), RT (blue) and A (orange), no strum (a change of the frets
    // held plays, while one is held: a fret pressed, or one released while another is held), Star Power on the D-pad or
    // Back, the whammy bar on either stick. "guitar": an Xbox 360 guitar's controls, frets on A, B, Y, X and LB,
    // strumming on the D-pad, the whammy bar on the right stick, the tilt on its Y, Star Power on Back.
    {"hid.gamepad_guitar_layout", "gh3"},
    // The keyboard playing guitar plays a song on the same layout (SDK change 125, keyboard_guitar_layout; GH Warriors of
    // Rock Launcher's Keyboard page, Play style): the game's controller code plays its fret keys (green, red, yellow, blue,
    // orange on the keys of A, B, Y, X and LB below; the open note on RB's), a fret key pressed plays, no strum: in a song
    // the arrows (the D-pad) do nothing and the strum switch (mnk_tap_target) does not act. Star Power on Back's keys, the
    // whammy bar on the right stick's key. The menus keep the keys as they are. "guitar": an Xbox 360 guitar's, as before
    // (the arrows strum).
    {"hid.keyboard_guitar_layout", "gh3"},
    // Buttons and keys for songs apart from the menus' for every controller and the keyboard playing guitar or drums
    // (GXNova's Controls, Gustavo 2026-12-11): a song plays on them, the menus on the menus' own. "strum" in the two
    // layouts above (the launcher's Auto strum off) plays a guitar strummed from them as an Xbox 360 guitar, without
    // Guitar Hero III's controller code; a whammy bar on a button swings while held, so the game counts it moving.
    {"hid.song_binds_every_instrument", "true"},
    // A PS3 Guitar Hero guitar (a CRKD guitar on its P3 setting too): yellow and blue, swapped on that protocol, put right,
    // and its whammy bar, which rests at the middle of its axis, at rest there.
    {"hid.sdl.guitar_ps3_protocol", "true"},
    // An Xbox 360 guitar reads its whammy bar half pressed until the bar first moves: at rest until then.
    {"hid.sdl.guitar_whammy_rest", "true"},
    // The controllers read 1000 times a second on a thread of their own (SDK change next-11), each change timed as it
    // is read. Step 0 of reading input apart from the frame rate (local_docs/181): for now it only measures what reading
    // once a frame loses ([input timing] lines in the log every 30 s of play); the game's input is the same.
#ifdef __APPLE__
    // Off on macOS while it only measures: about 0.2-0.3 W of ~4.5 on a MacBook Air M5 in a song (docs/technical/
    // macos-power.md). The debounce and the shortest press below work at each of the game's own reads.
    {"hid.sdl.poll_rate_hz", "0"},
#else
    {"hid.sdl.poll_rate_hz", "1000"},
#endif
    // Step 1 (SDK change next-12): a button's change within 10 ms of its last one waits, so a switch's bounce (one
    // report: ~4 ms on a wired Xbox 360 guitar, ~8 on a wireless one, local_docs/181) never reaches the game; the first
    // change of each press and release is not delayed. A press is held at least 17 ms (a frame at 60 FPS), so that a
    // quick strum let go between two of the game's reads is seen.
    {"hid.sdl.debounce_ms", "10"},
    {"hid.sdl.min_press_ms", "17"},
    // A controller or the keyboard playing guitar: the whammy bar at rest while the right stick is centred (or its keys
    // are up), and pressed as far as the stick goes from the centre, on either side. The stick's own value, 0 at rest,
    // is the bar held about half way for the game (GH Metallica's engine: its bar rests at -0.76 of the axis).
    {"hid.gamepad_whammy_rest", "true"},
    // A PC microphone 12 dB quieter than Windows records it (usb_microphone_1, off until GH Warriors of Rock Launcher's
    // Microphone chooses one): the game turns its own USB microphone down to the bottom of its
    // range for a song; a PC microphone at full level also hears the room and the speakers (GH Metallica's
    // first test, a condenser microphone at 0 dB: the pitch line jumped). The launcher's Gain row changes it.
    {"apu.usb_microphone_1_gain", "-12"},
    {"apu.usb_microphone_2_gain", "-12"},
    // A microphone's read ends only once the game has taken the one before it (SDK change next-20). The game keeps two
    // and always looks at the first one first: with a PC microphone two ended together every 40 ms, it took them the
    // wrong way round, and the singer's voice crackled in the speakers (docs/technical/microphone.md). false = the SDK
    // default, as up to 2.2.0.
    {"apu.usb_microphone_in_turn", "true"},
    // Start pressed on a second controller: the game asks that controller to sign in, and only the first
    // has a profile. The sign-in UI closes as when the player cancels it, and the game shows its "not
    // signed in" message (sign in / continue without saving); the SDK default reported a sign-in change
    // and the game waited for that controller's profile forever on an empty screen.
    {"kernel.signin_ui_cancel", "true"},
    // The other controllers are the profile's guests, as on the console (Name (1)): signed in, so the game
    // does not ask them to sign in, with no saves or settings of their own. The controller that presses a
    // button at the title screen is the profile's (ghwor_profile_follows_press, src/players.cpp).
    {"kernel.signin_guests", "true"},
    // The keyboard as a guitar (with mnk_mode; GH Warriors of Rock Launcher's Keyboard page changes them): the frets
    // on D, F, J, K and L (green, red, yellow, blue, orange: A, B, Y, X, LB), strumming on the up and down
    // arrows (the D-pad), Star Power on Space or Backspace (Back), Start on Enter or X, the whammy bar on the
    // right arrow (the right stick). The sticks' other keys are off: W A S D, F and K would move them with the
    // frets.
    {"hid.keybind_a", "D"},
    {"hid.keybind_b", "F"},
    {"hid.keybind_y", "J"},
    {"hid.keybind_x", "K"},
    {"hid.keybind_left_shoulder", "L"},
    {"hid.keybind_dpad_up", "Up"},
    {"hid.keybind_dpad_down", "Down"},
    {"hid.keybind_back", "Space,Backspace"},
    {"hid.keybind_start", "Return,X"},
    {"hid.keybind_rstick_right", "Right"},
    {"hid.keybind_rstick_up", ""},
    {"hid.keybind_rstick_down", ""},
    {"hid.keybind_rstick_left", ""},
    {"hid.keybind_rstick_press", ""},
    {"hid.keybind_lstick_up", ""},
    {"hid.keybind_lstick_down", ""},
    {"hid.keybind_lstick_left", ""},
    {"hid.keybind_lstick_right", ""},
    {"hid.keybind_lstick_press", ""},
    // The keyboard's frets strum as they are pressed with mnk_tap_target = "dpad_down" (the launcher's switch),
    // frets pressed within mnk_tap_window_ms of each other making one chord: one strum. Empty: off, the
    // arrows strum.
    {"hid.mnk_tap_sources", "a,b,y,x,lb"},
    {"hid.mnk_tap_target", ""},
    // The SDK's developer keys (F3 the debug overlay, F4 its settings window, ` the console) do nothing, so that
    // the keyboard can play with them (a player's request in GH Metallica, 2026-11-02); GH Warriors of Rock Launcher's
    // Settings > Game > Debug keys turns them on. A key on one of the keyboard's controls plays only that control either
    // way, F7 (the achievements) included.
    {"ui.debug_hotkeys", "false"},
    // The same for a controller playing guitar (its frets A, B, Y, X and LB) with gamepad_tap_target = "dpad_down" (the
    // launcher's switch on the controller's page), only in a song as the keyboard's (src/keyboard.cpp's gate).
    {"hid.gamepad_tap_sources", "a,b,y,x,lb"},
    {"hid.gamepad_tap_target", ""},
    // The game's screen effects over the 3D image (src/screen_fx.cpp; the note highway and the HUD are drawn after
    // them): false turns one off. Bloom: the glow around lights. Depth of field: the background blurred in some camera
    // shots and behind the menus and the pause menu. Grain: the film grain. Color: the color correction (each venue's
    // look, fades to black, the image greyed while the rock meter is red); with it off the grain is off too (in GH Van
    // Halen the grain was far stronger without the color pass). Vignette: darkened corners, where a venue turns it on.
    // true = as on the console.
    {"ghwor.fx_bloom", "true"},
    {"ghwor.fx_depth_of_field", "true"},
    {"ghwor.fx_grain", "true"},
    {"ghwor.fx_color", "true"},
    {"ghwor.fx_vignette", "true"},
    // The motion blur (src/screen_fx.cpp, local_docs/105): the 3D scene smeared along the camera's and the band's moves
    // (the venues' and the menus' scenes; not at camera cuts). false turns it off and skips its pass. Its length in percent
    // (the game's camera and object multipliers): 100 = the game's own; above 60 FPS its streaks are shorter than the
    // console's, as the scene moves less from one frame to the next.
    {"ghwor.fx_motion_blur", "true"},
    {"ghwor.fx_motion_blur_strength", "100"},
    // The depth of field's strength in percent: how much of its blurred copy is mixed into what is out of focus (100 = as
    // on the console). On a screen wider than 16:9 its blur is narrowed across by the factor the 3D views are widened by,
    // as wide across as down as on the console (false = as the game draws it, wider across by that factor).
    {"ghwor.fx_depth_of_field_strength", "100"},
    {"ghwor.fx_depth_of_field_ultrawide", "true"},
    // The 3D scene drawn in every frame (src/split_render.cpp): the game draws the venue and the crowd in one frame and the
    // band and the screen effects in the next, so its 3D image changes at half the frame rate (30 times a second on the
    // console; the note highway and the HUD every frame). true turns that split off: the whole scene in every frame, for
    // about twice the 3D work a frame (CPU and GPU). false = as on the console.
    {"ghwor.scene_every_frame", "false"},
    // With DLSS, DLAA or FSR 3.1 (src/native_x_renderer_ghwor.cpp): the upscaler's view ends after the bloom and the depth
    // of field, so those are drawn at its input resolution and enlarged with the rest of the 3D image (much less GPU work
    // at a high output resolution, their glow and blur a little softer). false = drawn after the upscaler, at the screen's.
    {"ghwor.upscale_after_effects", "false"},
    // NativeXRenderer's DLSS evaluation one frame late (its D164, DLSS's upscaling modes only: not with DLAA, frame
    // generation nor ghwor_scene_every_frame): DLSS runs at the start of the next frame, which evens out the split
    // render's short and long frames, and the venue, the crowd and the band show a pair of frames later (the note highway
    // and the HUD do not). Independent of ghwor_upscale_after_effects: without it the bloom and the depth of field are
    // drawn from the newer frame over the older 3D image. false = DLSS in the frame that draws the view.
    {"native_x_renderer.upscale_late", "false"},
    // The game's own debug menu (Neversoft's, src/debug_menu.cpp): true adds an item named (debug menu) to the main menu
    // and a Debug Menu item to the pause menu (Unlock All, Skip Into Song, Change Venue, Show Song Time, Play Credits, Add
    // 100 Quickplay Stars, ...). Some items need Neversoft's development tools and do nothing. false = as on the console.
    {"ghwor.debug_menu", "false"},
    // The videos at the start shortened (src/intro.cpp): the logos, played while the game loads, end as soon as the game has
    // loaded, and the intro movie after them is not played: the autosave notice and the main menu right after the loading.
    // false = as on the console.
    {"ghwor.skip_intro", "false"},
    // The launcher's settings inside the game (src/settings_menu.cpp, docs/technical/settings-menu.md).
    {"ghwor.settings_menu", "true"},
    // The other players join at the bottom of the main menu (src/player_slots.cpp, docs/technical/player-slots.md).
    // false = as on the console, on the game's own screens.
    {"ghwor.player_slots", "true"},
    // The online menus as on the PlayStation 3, as online play here is through Steam (src/online_text.cpp): "FIND ONLINE
    // PLAYERS" and the band lobby's other texts that name Xbox LIVE in the game's PS3 words (in the game's language), and
    // no Xbox LIVE Party item in Options (the console's party chat); with online play, no question about Facebook and
    // Twitter (services that are gone) at a profile's first online start. false = as on the Xbox 360.
    {"ghwor.online_text", "true"},
    // Guitar Hero World Tour's Star Power sound (src/star_power_reverb.cpp): while a player's Star Power is on, his
    // instrument goes through World Tour's echo timed to the song, reverb and high pass, with World Tour's settings for each
    // instrument and for one or more players, instead of the venue's reverb. The band, the crowd and the vocals do not
    // change. false = as on the console. With it on, ghwor_star_power_reverb_send_db (dB added to World Tour's send, 0)
    // and ghwor_star_power_reverb_multi_preset (true: World Tour's settings for several players for one player too) can
    // be added here to tune it (docs/technical/star-power-reverb.md).
    {"ghwor.star_power_reverb", "false"},
    // The launcher's Mods (src/mods.cpp, docs/technical/mods.md), changes of the game's own script data when it starts. The note
    // highway's size, every player's, in percent (the launcher offers 40-120; toward the screen's bottom, the gems, sidebars and
    // meters with it); its width, every player's (50-120: the lanes, gems and buttons at the same height); its length in time in percent (100, 125, 150, 170: the notes seen that much earlier, the console's
    // highway continued in its own perspective, at the same speed at the strike line, for every player); its perspective in
    // percent of the console's (25-150: flatter or steeper), and with ghwor_highway_keep_speed the notes at the console's
    // speed at the strike line whatever the perspective (the times on the highway shorter below 100, longer above); its
    // look, "original" or "dark" (the community's black highway); the crowd, false to hide it during songs (the game's
    // soundcheck cheat). 100, 100, 100, false, "original" and true = as on the console.
    {"ghwor.highway_scale", "100"},
    {"ghwor.highway_width", "100"},
    {"ghwor.highway_length", "100"},
    {"ghwor.highway_perspective", "100"},
    {"ghwor.highway_keep_speed", "false"},
    {"ghwor.highway_style", "original"},
    {"ghwor.crowd", "true"},
    // The whammy bar's bend of a held sustain (true, as on the console; false keeps the pitch, the bar still wobbles the
    // note and fills Star Power), and how much of your instrument's track stays on a miss or a strum without a note, in
    // percent (0, as on the console: muted until the next hit; 100 = never muted; guitar and bass). src/mods.cpp.
    {"ghwor.whammy_sound", "true"},
    {"ghwor.miss_lower", "true"},
    {"ghwor.miss_volume", "0"},
    // The note highway's opacity in percent: below 100 the venue shows through it (src/mods.cpp). 100 = as on the console.
    {"ghwor.highway_opacity", "100"},
    // The flames and sparks on the strike line (src/note_effects.cpp): the burst when you hit a note, its blue one while
    // your Star Power is on, a held sustain's sparks (and the bass's open sustains' glow), and the wave of an open note or
    // a kick. false hides each. true = as on the console.
    {"ghwor.fx_hit_burst", "true"},
    {"ghwor.fx_star_power_burst", "true"},
    {"ghwor.fx_sustain", "true"},
    {"ghwor.fx_open_note", "true"},
    // Sustain drop leniency in milliseconds (src/gameplay.cpp; the launcher offers 0-200 by 5): a sustained note's fret let
    // go is still held for that long, so letting go a moment early to reach the next note, or lifting a fret for an
    // instant, does not drop the sustain. 0 = as on the console.
    {"ghwor.sustain_leniency_ms", "0"},
    // How guitar and bass notes are judged (src/hit_engine.cpp, docs/technical/hit-engine.md): "wor" (the game's own, its hit
    // window placed around the note: on the console a window shortened by close notes closed before the note),
    // "casual", "precise" or "custom" (Casual's rules with the settings below).
    {"ghwor.hit_preset", "wor"},
    {"ghwor.hit_window", "wor"},
    {"ghwor.hit_window_ms", "140"},
    {"ghwor.hit_window_min_ms", "40"},
    {"ghwor.strum_leniency_ms", "34"},
    {"ghwor.strum_miss_overstrum", "false"},
    {"ghwor.anti_ghosting", "false"},
    // Infinite front-end (src/gameplay.cpp), with hit_preset "custom": HOPOs and taps fretted before they reach the hit
    // window count as they enter it, as in YARG; a miss or an overstrum clears it. false = as on the
    // console. The other presets set their own.
    {"ghwor.infinite_front_end", "false"},
    // The hit window centered where a note crosses the buttons, with any preset (src/hit_engine.cpp). false = the game's:
    // a note is judged 16 ms after it is drawn there.
    {"ghwor.hit_window_centered", "false"},
    // The hit window drawn on the note highway (src/hit_window_band.cpp): a gray band under the notes where they can be
    // hit, for guitar and bass. false = as on the console.
    {"ghwor.hit_window_band", "false"},
    // The song's lyrics on screen while playing an instrument (src/lyrics.cpp, docs/technical/lyrics.md): the game's own
    // lyrics-only highway, which it never switches on. false = as on the console.
    {"ghwor.show_lyrics", "false"},
    {"ghwor.lyrics_size", "100"},
    // Chords in a tap phrase, and notes on a lower fret than a sustain still held, can be hit
    // (src/clonehero_notes.cpp); false = as on the console, where neither can be hit.
    {"ghwor.clonehero_notes", "true"},
    // With others online, the player's own songs that all of them have too, matched by their notes
    // (src/clonehero_online.cpp, docs/technical/own-songs-online.md); false = none of the player's own songs online.
    {"ghwor.own_songs_online", "true"},
    // A song of the player's own with four drum lanes on the four-lane highway with any kit (src/drums.cpp).
    {"ghwor.song_drum_lanes", "true"},
    // Images that replace the game's textures (NativeXRenderer's D176, docs/technical/mods.md): a folder next to the executable, each
    // image named by the texture's hash (16 hexadecimal digits, then anything; .dds, .png, .jpg...; subfolders too); the
    // note highway's is 38E266C86DB5FC0C. native_x_renderer_texture_log = true logs every texture's hash as it loads.
    {"native_x_renderer.texture_replacements", "textures"},
    // The note highway's picture from a folder (src/highway_images.cpp; the launcher's Mods > Highway gallery writes them):
    // the folder, the picture (a file of it, "<random>" for a random one at each song, empty for the game's own), where a
    // random one comes from ("all" or "favorites"), the favorites (names separated by |), and how bright pictures are
    // darkened toward black for all ("off", "auto" or a percent) and for some (name:value separated by |).
    {"ghwor.highway_folder", ""},
    {"ghwor.highway_image", ""},
    {"ghwor.highway_random_from", "all"},
    {"ghwor.highway_favorites", ""},
    {"ghwor.highway_dim", "off"},
    {"ghwor.highway_image_dims", ""},
    // The notes' colours (src/gem_colors.cpp; the launcher's Customize > Highway): a profile's file in the user data's
    // GemColors folder, one of the disc's own sets ("<pink>", ...), or empty for the game's.
    {"ghwor.gem_colors", ""},
    // The mouse cursor hidden over the game after 2 seconds without moving it (SDK 0.13's cursor timeout; before it the
    // fork's cursor_auto_hide and cursor_auto_hide_ms). 0 = always shown.
    {"ui.cursor_timeout", "2"},
    // No cap on the title's memory (SDK 0.13's runtime.title_memory_mb, 480 MiB by default; the SDK before it had no
    // cap): the game's memory block grows past the console's 360 MiB (ghwor.memory_region_extra_mb, src/game_memory.cpp)
    // and the imported characters, venues and songs fill it. 480 = the SDK default.
    {"runtime.title_memory_mb", "0"},
#ifdef __APPLE__
    // macOS: full screen in the display's own pixels (the SDK's native mode, 2560x1664 on a MacBook Air's panel). In
    // a borderless window the game draws at the desktop's size, which is a scaled mode by default (3420x2146 at
    // "looks like" 1710x1112: 1.7 times the panel's pixels, scaled down again by the compositor).
    {"ui.fullscreen_exclusive", "true"},
    // The game's 16:9 image with bars on a MacBook's 16:10 panel (as in The Beatles: Rock Band's port, Gustavo's
    // choice there): filling it narrows the cameras and stretches the 2D screens 15 % taller.
    {"native_x_renderer.fill_screen", "false"},
    // The keyboard plays guitar (its keys above) and NativeXRenderer draws, also before the launcher has saved its
    // options (the launcher's own defaults on macOS are the same: its settings.h).
    {"hid.mnk_mode", "true"},
    {"native_x_renderer.enabled", "true"},
    // The 3D scene at two thirds of the screen's lines, enlarged with AMD FSR 1 before the note highway and the HUD,
    // which stay at the screen's own (the launcher's default there too: launcher/game.h, kSceneUpscaledByDefault).
    {"native_x_renderer.scene_scale", "0.666667"},
    {"native_x_renderer.scaling", "fsr"},
    // macOS: the SDK's threads and NativeXRenderer's at the user-interactive quality of service, no SCHED_FIFO for the
    // guest's priorities (SDK mac-6; local_docs/179). On a MacBook Air M5 no gain is shown yet: the runs that seemed to
    // show one had drawn lighter venues (Quickplay+ picks one at random); to measure on one venue. (gpu.vblank_follows_display,
    // above, follows the main display through CVDisplayLink here: SDK mac-5, on the heavy venues 7-12 frames of two
    // vertical blanks in 9000 against 26-31.)
    {"runtime.interactive_thread_qos", "true"},
    // But the job workers on the efficiency cores (src/thread_waits.cpp; local_docs/180).
    {"ghwor.job_workers_efficiency", "true"},
    // No 3D scene behind the menus that cover it (docs/technical/menu-scene.md): the main menu 5.5 -> 2.6 W of chip.
    {"ghwor.menu_scene_off", "true"},
    // The command processor sleeps until the vertical blank that ends the game's wait for it, instead of asking ~100 times
    // a frame (SDK mac-7; docs/technical/macos-power.md): about 2 W of ~7 on a MacBook Air M5. It lost frames before
    // NativeXRenderer's D-mac-9; with it, none of 39,000 in the 13 venues.
    {"gpu.wait_reg_mem_on_vblank", "true"},
#endif
};

uint32_t Crc32(const std::vector<char>& data) {
  static const std::array<uint32_t, 256> table = [] {
    std::array<uint32_t, 256> t{};
    for (uint32_t i = 0; i < 256; ++i) {
      uint32_t c = i;
      for (int k = 0; k < 8; ++k) {
        c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
      }
      t[i] = c;
    }
    return t;
  }();
  uint32_t crc = 0xFFFFFFFFu;
  for (char byte : data) {
    crc = table[(crc ^ uint8_t(byte)) & 0xFF] ^ (crc >> 8);
  }
  return crc ^ 0xFFFFFFFFu;
}

#ifdef _WIN32
// MB_* flags; returns the button pressed.
int ShowMessage(const std::wstring& text, UINT flags) {
  return MessageBoxW(nullptr, text.c_str(), L"" GAME_TITLE, flags);
}

std::wstring Hex32(uint32_t value) {
  wchar_t buffer[16];
  swprintf(buffer, 16, L"%08X", value);
  return buffer;
}
#endif

}  // namespace

#ifdef __APPLE__
// A macOS alert (CoreFoundation's, before the game's window exists) with `title` and `text`, waiting for OK.
void ShowNotice(const std::string& title, const std::string& text) {
  auto cf = [](const std::string& s) {
    return CFStringCreateWithBytes(nullptr, reinterpret_cast<const UInt8*>(s.data()), CFIndex(s.size()),
                                   kCFStringEncodingUTF8, false);
  };
  CFStringRef cf_title = cf(title), cf_text = cf(text);
  CFOptionFlags answer = 0;
  CFUserNotificationDisplayAlert(0, kCFUserNotificationStopAlertLevel, nullptr, nullptr, nullptr, cf_title, cf_text,
                                 nullptr, nullptr, nullptr, &answer);
  CFRelease(cf_title);
  CFRelease(cf_text);
}
#endif

#ifdef __APPLE__
// The folder that holds GHWoRRecomp.app: everything the game and the launcher write is there, and nothing in ~/Library
// (the launcher's install_folder.h, which both use).
std::filesystem::path AppFolder() {
#if GHWOR_WITH_PROFILES
  return launcher::platform::InstallFolder();
#else
  return rex::platform::GetExecutableFolder().parent_path().parent_path().parent_path();
#endif
}
#endif

std::filesystem::path DefaultGameRoot() {
#ifdef __APPLE__
  // macOS: for GHWoRRecomp.app, assets/ beside it, as the zip has it (nothing is written into a signed bundle, and the
  // game's files are not shipped).
  if (rex::platform::IsPackagedApp()) return AppFolder() / "assets";
#endif
  std::filesystem::path next_to_exe = rex::platform::GetExecutableFolder() / "assets";
  if (std::filesystem::exists(next_to_exe / GAME_XEX)) {
    return next_to_exe;
  }
  // The repository's assets\, for a development build run from the repository only: a package or an installation
  // uses its own (the launcher extracts the game there), even on the machine that built it.
  std::filesystem::path repository = GHWOR_DEFAULT_GAME_ROOT;
  if (!repository.empty() && InsideRepository(rex::platform::GetExecutableFolder(), repository) &&
      std::filesystem::exists(repository / GAME_XEX)) {
    return repository;
  }
  // Neither has the game: report the folder next to the executable (the release layout), not a path
  // of the machine the build was made on.
  return next_to_exe;
}

std::filesystem::path DataFolder() {
#if GHWOR_WITH_PROFILES
  return gxnova::DataFolder();
#else
  return {};
#endif
}

std::filesystem::path OptionsPath() {
  const std::filesystem::path data = DataFolder();
#ifdef __APPLE__
  // With the game's other files (app.root, SetDefaults): nothing is written into the bundle.
  if (data.empty() && rex::platform::IsPackagedApp()) return AppFolder() / GAME_OPTIONS;
#endif
  return (data.empty() ? rex::platform::GetExecutableFolder() : data) / GAME_OPTIONS;
}

std::string ModeText() {
#if GHWOR_WITH_PROFILES
  std::string text = gxnova::ModeName(gxnova::CurrentMode());
  if (!gxnova::DataFolder().empty()) text += ", its data in " + gxnova::DataFolder().string();
  return text;
#else
  return "standalone";
#endif
}

rex::Result<void> SetDefaults(rex::SettingsRegistry& registry) {
  // A driver's setting (gpu.d3d12.*, gpu.xenos.*) registers when its driver starts, after this: the registry keeps the
  // value until then. A value the registry refuses is logged; the SDK's default stays.
  auto set = [&registry](std::string_view name, std::string_view value) {
    if (rex::Result<void> result = registry.SetText(rex::SettingLayer::kTitle, name, value); !result) {
      REXLOG_WARN("[startup] default {} = \"{}\" not set: {}", name, value, result.error().GetDescription());
    }
  };
  auto set_path = [&set](std::string_view name, const std::filesystem::path& path) {
    const std::u8string text = path.generic_u8string();
    set(name, std::string_view(reinterpret_cast<const char*>(text.data()), text.size()));
  };
  // The window's title (the SDK's: the program's name and its build).
  set("ui.title", GAME_TITLE);
#ifdef __APPLE__
  // The SDK's app.root for an .app is ~/Library/Application Support/ghwor; here, the folder that holds it.
  if (rex::platform::IsPackagedApp()) set_path("app.root", AppFolder());
#endif
  // User data (profile, saves, achievements, shader cache, mod packs) in userdata\ next to the executable, as before
  // SDK 0.13 (whose default is user\): the whole game in one folder. app.root is the executable's folder, or the SDK's
  // %APPDATA%\ghwor when that folder cannot be written (for example under Program Files). The caches follow it
  // (app.cache_root's default is {app.user_root}/cache).
  set("app.user_root", "{app.root}/userdata");
  // Started by RecompLauncher with the game's recomplauncher.json: everything the game writes goes into the folder it
  // gives (RECOMPLAUNCHER_DATA; its rules: nothing written outside the game's folder and that one). The same layout,
  // under it: userdata\ (the caches follow it), logs\, ghwor.toml (the launcher's options: OptionsPath).
  if (const std::filesystem::path data = DataFolder(); !data.empty()) {
    set_path("app.user_root", data / "userdata");
    set_path("app.log_root", data / "logs");
    set_path("app.config_file", data / GAME_CONFIG);
  }
#if GHWOR_WITH_PROFILES
  // Started by RecompLauncher (with or without the game's file): it reads the unlocks (src/achievements_mirror.cpp) and
  // shows its own card for each, so the SDK's card is left out (SDK change next-10); the list (F7) stays. ghwor.toml or
  // the command line can turn it on again.
  if (gxnova::UnderRecompLauncher()) {
    set("ui.achievement_toasts", "false");
  }
#endif
  set_path("title.game_root", DefaultGameRoot());
  for (const Default& entry : kDefaults) {
    set(entry.name, entry.value);
  }
#ifdef __APPLE__
  // A relative folder is the program's, inside the .app: the player's is beside it.
  if (rex::platform::IsPackagedApp()) set_path("native_x_renderer.texture_replacements", AppFolder() / "textures");
#endif
  return rex::Ok();
}

void ConfigureProfile(const std::filesystem::path& user_root) {
  if (!SettingValue<std::filesystem::path>("kernel.profile_root", {}).empty()) {
    return;  // chosen in ghwor.toml or on the command line
  }
#if GHWOR_WITH_PROFILES
  std::optional<launcher::profiles::GameProfile> profile = launcher::profiles::ForGame(user_root);
#else
  struct NoProfile {
    std::filesystem::path folder;
    std::string name;
  };
  std::optional<NoProfile> profile;  // a build without the launcher
#endif
  if (!profile) {
    REXLOG_INFO("[startup] Profile: none of the launchers' (the saves in {})", user_root.string());
    return;
  }
  rex::SettingsRegistry& registry = REX_SETTINGS();
  const std::u8string folder = profile->folder.generic_u8string();
  if (rex::Result<void> set = registry.SetText(rex::SettingLayer::kTitle, "kernel.profile_root",
                                               std::string_view(reinterpret_cast<const char*>(folder.data()),
                                                                folder.size()));
      !set) {
    REXLOG_WARN("[startup] Profile: kernel.profile_root not set: {}", set.error().GetDescription());
    return;
  }
  if (SettingValue<std::string>("kernel.profile_name", {}).empty() && !profile->name.empty()) {
    static_cast<void>(registry.SetText(rex::SettingLayer::kTitle, "kernel.profile_name", profile->name));
  }
  REXLOG_INFO("[startup] Profile: \"{}\" ({})", SettingValue<std::string>("kernel.profile_name", {}),
              profile->folder.string());
}

namespace {

// One folder's name, as the launcher writes it to enabled.txt: valid UTF-8, at most 255 bytes, no separator ('/',
// '\\', ':') nor the setting's ('|'), no control character, not "." or "..".
bool ModPackFolderName(const std::string& name) {
  if (name.empty() || name.size() > 255 || name == "." || name == "..") return false;
  for (size_t i = 0; i < name.size();) {
    const auto c = static_cast<unsigned char>(name[i]);
    if (c < 0x20 || c == '/' || c == '\\' || c == ':' || c == '|') return false;
    // A UTF-8 sequence: its length from the lead byte, its continuation bytes 10xxxxxx, no overlong lead.
    const size_t length = c < 0x80 ? 1 : (c >= 0xC2 && c < 0xE0) ? 2 : (c >= 0xE0 && c < 0xF0) ? 3
                                                                     : (c >= 0xF0 && c < 0xF5) ? 4 : 0;
    if (length == 0 || i + length > name.size()) return false;
    for (size_t k = 1; k < length; ++k) {
      if ((static_cast<unsigned char>(name[i + k]) & 0xC0) != 0x80) return false;
    }
    i += length;
  }
  return true;
}

std::string PathUtf8(const std::filesystem::path& path) {
  const std::u8string text = path.generic_u8string();
  return std::string(reinterpret_cast<const char*>(text.data()), text.size());
}

}  // namespace

void ConfigureModPacks(rex::SettingsRegistry& registry, const std::filesystem::path& user_root) {
  // Nothing here may stop the game: a failure leaves the setting as it is.
  try {
    // The imported songs' own files over the game's: the loops of the band's bodies (src/imported_characters.cpp,
    // kLoopArchives), under names the game does not have. Before the mods: a pack's file wins.
    std::vector<std::filesystem::path> folders;
    const std::filesystem::path content = user_root / "0000000000000000" / "41560883" / "00000002";
    std::error_code content_ec;
    for (const auto& entry : std::filesystem::directory_iterator(content, content_ec)) {
      std::error_code ec;
      const std::filesystem::path loops = entry.path() / "loops";
      if (PathUtf8(entry.path().filename()).rfind("imported-songs-", 0) == 0 && std::filesystem::is_directory(loops, ec))
        folders.push_back(loops);
    }
    std::sort(folders.begin(), folders.end());
    std::string overlays;
    const auto add = [&](const std::string& path) { overlays += (overlays.empty() ? "" : "|") + path; };
    for (const std::filesystem::path& folder : folders) add(PathUtf8(folder));

    // Given on the command line, the setting is the player's own: the list is not read. Without a list, it stays too.
    const std::filesystem::path mods = user_root / "Mods";
    rex::Result<rex::SettingBase*> setting = registry.Find("title.game_overlays");
    const bool command_line =
        setting && *setting && (*setting)->GetLayer() == rex::SettingLayer::kCommandLine;
    std::ifstream list;
    if (!command_line) list.open(mods / "enabled.txt", std::ios::binary);
    if (command_line || !list) {
      if (folders.empty()) return;
      if (const std::string theirs = SettingValue<std::string>("title.game_overlays", {}); !theirs.empty()) add(theirs);
    } else {
      // A folder a line, the launcher's comment lines (#) and blank ones skipped. A pack's `files` go over the game's
      // files, and NativeXRenderer draws its `textures` over the game's (images named by a texture's hash).
      std::vector<native_x_renderer::TexturePack> texture_packs;
      std::string line;
      for (int number = 1; std::getline(list, line); ++number) {
        if (number == 1 && line.rfind("\xEF\xBB\xBF", 0) == 0) line.erase(0, 3);
        const size_t begin = line.find_first_not_of(" \t\r");
        if (begin == std::string::npos || line[begin] == '#') continue;
        const std::string folder = line.substr(begin, line.find_last_not_of(" \t\r") + 1 - begin);
        if (!ModPackFolderName(folder)) {
          REXLOG_WARN("[mods] line {} of Mods\\enabled.txt is not a folder's name: left out", number);
          continue;
        }
        const std::filesystem::path pack = mods / rex::string::to_path(folder);
        const std::filesystem::path files = pack / "files", textures = pack / "textures";
        std::error_code ec;
        const bool has_files = std::filesystem::is_directory(files, ec);
        const bool has_textures = std::filesystem::is_directory(textures, ec);
        if (!has_files && !has_textures) {
          REXLOG_WARN("[mods] pack {} is on (Mods\\enabled.txt) but has no files nor textures folder: left out", folder);
          continue;
        }
        if (has_files) {
          add(PathUtf8(files));
          REXLOG_INFO("[mods] pack {} on: its files over the game's ({})", folder, PathUtf8(files));
        }
        if (has_textures) {
          texture_packs.push_back({folder, textures});
          REXLOG_INFO("[mods] pack {} on: its images over the game's textures ({})", folder, PathUtf8(textures));
        }
      }
      native_x_renderer::SetTexturePacks(std::move(texture_packs));
    }
    // Locked by the game's code, even empty: the list wins over a game_overlays of a REX_ environment variable and of
    // ghwor.toml (the command line's is kept, above).
    if (rex::Result<void> set = registry.SetText(rex::SettingLayer::kLock, "title.game_overlays", overlays); !set) {
      REXLOG_WARN("[mods] title.game_overlays not set: {}", set.error().GetDescription());
    }
  } catch (const std::exception& e) {
    REXLOG_WARN("[mods] Mods\\enabled.txt not read: {}", e.what());
  } catch (...) {
    REXLOG_WARN("[mods] Mods\\enabled.txt not read");
  }
}

bool CheckGameFiles(const std::filesystem::path& game_root) {
  std::filesystem::path exe = game_root / GAME_XEX;
  std::ifstream f(exe, std::ios::binary);
  if (!f) {
    REXLOG_ERROR("[startup] Game files not found: {} does not exist", exe.string());
#ifdef _WIN32
    ShowMessage(L"Game files not found.\n\n"
                L"Copy the files of your " GAME_TITLE " (Xbox 360) disc into:\n" +
                    game_root.wstring() + L"\n\nso that this file exists:\n" + exe.wstring(),
                MB_OK | MB_ICONERROR);
#elif defined(__APPLE__)
    ShowNotice(GAME_TITLE ": game files not found",
               "Copy the files of your " GAME_TITLE " (Xbox 360) disc into:\n" + game_root.string() +
                   "\n\nso that this file exists:\n" + exe.string());
#endif
    return false;
  }
  std::vector<char> data((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  uint32_t crc = Crc32(data);
  if (crc == kGameExecutableCrc32) {
    REXLOG_INFO("[startup] {}: CRC32 {:08X} (expected version)", exe.string(), crc);
    return true;
  }
  REXLOG_WARN("[startup] {}: CRC32 {:08X}, expected {:08X}: a different version of the game",
              exe.string(), crc, kGameExecutableCrc32);
#ifdef _WIN32
  int answer = ShowMessage(L"" GAME_XEX " is not the version this build was recompiled from "
                           L"(CRC32 " + Hex32(crc) + L", expected " + Hex32(kGameExecutableCrc32) +
                               L").\nThe game will most likely crash.\n\nStart anyway?",
                           MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2);
  return answer == IDYES;
#else
  return true;
#endif
}

void PreparePipelinesIfNeeded(const std::filesystem::path& cache_root) {
#if defined(__APPLE__)
  namespace fs = std::filesystem;
  if (!SettingValue<bool>("native_x_renderer.enabled", false) || cache_root.empty()) return;
  // Started by the launcher: it has compiled them ("Compiling shaders"), or the player skipped that.
  if (std::getenv("GXNOVA_LAUNCHER")) return;
  const fs::path exe = rex::platform::GetExecutablePath();
  const fs::path list = rex::platform::IsPackagedApp()
                            ? exe.parent_path().parent_path() / "Resources" / "41560883.pipelines.list"
                            : exe.parent_path() / "41560883.pipelines.list";
  const fs::path base = cache_root / "native_x_renderer" / "41560883";
  std::error_code error;
  if (!fs::exists(list, error)) return;  // no list: the game compiles at its draws, as before

  // "<size> <last write time>", as NativeXRenderer writes it in the stamp (its tools.cpp FileIdentity).
  auto identity = [](const fs::path& path) -> std::string {
    std::error_code e;
    const uint64_t size = fs::file_size(path, e);
    if (e) return {};
    const auto time = fs::last_write_time(path, e);
    if (e) return {};
    return std::to_string(size) + " " + std::to_string(int64_t(time.time_since_epoch().count()));
  };
  // The macOS build: a new one may bring a new Metal compiler, whose caches start over.
  auto os_version = []() -> std::string {
    char build[64] = {};
    size_t size = sizeof(build);
    return sysctlbyname("kern.osversion", build, &size, nullptr, 0) == 0 ? std::string(build) : std::string();
  };
  fs::path os_stamp = base;
  os_stamp += ".prepared.macos";
  auto needed = [&]() -> std::string {
    fs::path stamp_path = base;
    stamp_path += ".prepared";
    std::ifstream stamp(stamp_path);
    std::string line;
    if (!stamp || !std::getline(stamp, line) || line != "native_x_renderer prepared 1") return "not prepared yet";
    bool list_named = false;
    while (std::getline(stamp, line)) {
      std::istringstream fields(line);
      std::string kind, size, time, name;
      fields >> kind;
      if (kind != "file") continue;
      fields >> size >> time;
      std::getline(fields >> std::ws, name);
      const fs::path file = name == list.filename().string() ? list : exe.parent_path() / name;
      if (identity(file) != size + " " + time) return name + " changed";
      list_named |= file == list;
    }
    if (!list_named) return "the pipeline list was not prepared";
    std::ifstream os(os_stamp);
    std::string prepared_on;
    std::getline(os, prepared_on);
    if (prepared_on != os_version()) return "macOS changed";
    return {};
  };
  const std::string reason = needed();
  if (reason.empty()) return;

  fs::path progress = base;
  progress += ".progress";
  const std::string prepare = "--native_x_renderer_prepare_pipelines=" + progress.string();
  const std::string exe_text = exe.string();
  // --gxnova_play: this program is the launcher too, which would open instead (gxnova.h).
  char* argv[] = {const_cast<char*>(exe_text.c_str()), const_cast<char*>("--gxnova_play"),
                  const_cast<char*>("--native_x_renderer=true"), const_cast<char*>(prepare.c_str()), nullptr};
  REXLOG_INFO("[startup] compiling the pipeline list before the game ({}): {}", reason, list.string());
  // A notice while it runs (no window yet): taken away when it ends.
  CFStringRef header = CFSTR(GAME_TITLE);
  CFStringRef message = CFSTR("Compiling the game's shaders for this Mac. This takes about half a minute, the first "
                              "time only (and after an update); the game opens when it is done.");
  const void* keys[] = {kCFUserNotificationAlertHeaderKey, kCFUserNotificationAlertMessageKey};
  const void* values[] = {header, message};
  CFDictionaryRef contents = CFDictionaryCreate(nullptr, keys, values, 2, &kCFTypeDictionaryKeyCallBacks,
                                                &kCFTypeDictionaryValueCallBacks);
  SInt32 notice_error = 0;
  CFUserNotificationRef notice =
      CFUserNotificationCreate(nullptr, 0, kCFUserNotificationNoteAlertLevel, &notice_error, contents);
  CFRelease(contents);
  struct NoticeGone {
    CFUserNotificationRef notice;
    ~NoticeGone() {
      if (notice) {
        CFUserNotificationCancel(notice);
        CFRelease(notice);
      }
    }
  } notice_gone{notice};
  const auto start = std::chrono::steady_clock::now();
  pid_t child = 0;
  int status = 0;
  if (posix_spawn(&child, exe_text.c_str(), nullptr, nullptr, argv, environ) != 0 ||
      waitpid(child, &status, 0) != child) {
    REXLOG_WARN("[startup] the pipeline preparation could not run: the game compiles at its draws");
    return;
  }
  const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
  if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
    REXLOG_WARN("[startup] the pipeline preparation ended with status {} after {:.1f} s", status, seconds);
    return;
  }
  std::ofstream(os_stamp, std::ios::trunc) << os_version() << '\n';
  REXLOG_INFO("[startup] pipeline list compiled in {:.1f} s", seconds);
#else
  (void)cache_root;
#endif
}

}  // namespace ghwor
