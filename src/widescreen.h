// ghwor - ultrawide displays.
//
// Anamorphic rendering: the game's 3D views see with the window's aspect ratio (e.g. 3440x1440) but still draw into
// its 1280x720 image, its 2D layer narrowed to 16:9 in the middle of it; the SDK presenter stretches it over the whole
// window (present_letterbox = false). Enabled with the ghwor_ultrawide setting; with NativeXRenderer, which renders
// at the screen's aspect ratio itself, by its native_x_renderer_fill_screen.
//
// Outside a song (the menus, the loading screens, the videos, made for 16:9) black bars cover the sides
// (ghwor_menu_bars): drawn over the image by a dialog of the SDK's ImGui layer, so with either renderer.

#pragma once

#include <cstdint>
#include <memory>

namespace rex::ui {
class IDialog;
}  // namespace rex::ui

namespace ghwor {

// Size of the game window in pixels (from the menu bars' dialog, CreateMenuBars, as it draws each frame).
void SetOutputSize(uint32_t width, uint32_t height);

// The factor the game's 16:9 3D views are widened by (GHWoRFrustumHook; 1 = not widened): the output's aspect ratio over
// 16:9 with ultrawide on, NativeXRenderer's when it fills a wider output.
double AspectFactor();

// Whether a song is on, whatever is played in it: from its first frame to its end, its pause menu included. The note
// highway drawn in the last 250 ms (the end of the loading screen included), or the scripts' $playing_song with the
// loading screen gone: a singer alone has no note highway.
bool SongShown();

// The same without the pause menu: a song that goes on now.
bool SongRuns();

// Once a frame on the game's main thread (GHWoRMainFrameHook): reads what the two above ask of the scripts.
void UpdateSong();

// Whether the loading screen is up (the game's own flag).
bool LoadingShown();

// The bars outside a song, a dialog that stays for the session (added to the UI system in the app's OnInit). It also
// reports the output's size (SetOutputSize) as it draws.
std::unique_ptr<rex::ui::IDialog> CreateMenuBars();

}  // namespace ghwor
