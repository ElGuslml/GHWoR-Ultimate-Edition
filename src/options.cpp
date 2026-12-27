// ghwor - GH Warriors of Rock Launcher options (see options.h).

#include "options.h"

#include <format>

#include <toml++/toml.hpp>

#include <rex/logging/log_category.h>
#include <rex/translate_trace.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cwchar>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include "project.h"
#include "settings.h"

namespace ghwor {
namespace {

// Locks a setting at `value` (the SDK's lock layer: no source or overlay changes it after this).
void Lock(rex::SettingsRegistry& registry, std::string_view name, std::string_view value) {
  if (rex::Result<void> result = registry.SetText(rex::SettingLayer::kLock, name, value); !result) {
    REXLOG_WARN("[options] {} = {} not set: {}", name, value, result.error().GetDescription());
  }
}

// A refresh rate for the log: whole, or with its decimals (159.962).
std::string RefreshText(double hz) {
  char text[32];
  std::snprintf(text, sizeof(text), hz == std::floor(hz) ? "%.0f" : "%.3f", hz);
  return text;
}

#ifdef _WIN32
// The refresh rate of the display the game opens on (ui.monitor: 1 = the primary, then the others in
// EnumDisplayMonitors order, as SDL numbers them), exact as Windows keeps its current mode (159.96 for a "160 Hz"
// monitor); 0 when unknown.
double DisplayRefresh(int32_t monitor) {
  std::vector<HMONITOR> monitors;
  EnumDisplayMonitors(
      nullptr, nullptr,
      [](HMONITOR handle, HDC, LPRECT, LPARAM list) -> BOOL {
        reinterpret_cast<std::vector<HMONITOR>*>(list)->push_back(handle);
        return TRUE;
      },
      LPARAM(&monitors));
  std::stable_partition(monitors.begin(), monitors.end(), [](HMONITOR handle) {
    MONITORINFO info = {sizeof(info)};
    return GetMonitorInfoW(handle, &info) && (info.dwFlags & MONITORINFOF_PRIMARY);
  });
  if (monitors.empty()) {
    return 0.0;
  }
  MONITORINFOEXW info = {};
  info.cbSize = sizeof(info);
  size_t index = monitor >= 1 && size_t(monitor) <= monitors.size() ? size_t(monitor) - 1 : 0;
  if (!GetMonitorInfoW(monitors[index], &info)) {
    return 0.0;
  }
  UINT32 path_count = 0;
  UINT32 mode_count = 0;
  if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &path_count, &mode_count) != ERROR_SUCCESS) {
    return 0.0;
  }
  std::vector<DISPLAYCONFIG_PATH_INFO> paths(path_count);
  std::vector<DISPLAYCONFIG_MODE_INFO> modes(mode_count);
  if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &path_count, paths.data(), &mode_count, modes.data(), nullptr) !=
      ERROR_SUCCESS) {
    return 0.0;
  }
  for (UINT32 i = 0; i < path_count; ++i) {
    DISPLAYCONFIG_SOURCE_DEVICE_NAME source = {};
    source.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME;
    source.header.size = sizeof(source);
    source.header.adapterId = paths[i].sourceInfo.adapterId;
    source.header.id = paths[i].sourceInfo.id;
    if (DisplayConfigGetDeviceInfo(&source.header) != ERROR_SUCCESS ||
        std::wcscmp(source.viewGdiDeviceName, info.szDevice) != 0) {
      continue;
    }
    const DISPLAYCONFIG_RATIONAL& rate = paths[i].targetInfo.refreshRate;
    return rate.Denominator ? double(rate.Numerator) / double(rate.Denominator) : 0.0;
  }
  return 0.0;
}
#endif

}  // namespace

bool IsTemporalAntialiasing(const std::string& mode) {
  return mode == "dlaa" || mode.rfind("dlss_", 0) == 0 || mode.rfind("fsr_", 0) == 0;
}

void LoadLauncherOptions(rex::SettingsRegistry& registry, const std::filesystem::path& options_path) {
  if (!std::filesystem::exists(options_path)) {
    REXLOG_INFO("[options] {} does not exist: using " GAME_CONFIG " (" GAME_LAUNCHER " creates it)",
                options_path.string());
    return;
  }
  toml::table table;
  try {
    table = toml::parse_file(options_path.string());
  } catch (const toml::parse_error& error) {
    REXLOG_WARN("[options] {}: {}", options_path.string(), error.what());
    return;
  }
  // The launcher writes the settings' names before SDK 0.13 (it is the same for the games still on the old SDK), each
  // an alias of its SDK 0.13 name: without a notice for each. Its own keys (launcher_*: its window, its language, its
  // keyboard pages) are not the game's. A name not registered yet waits for its owner (a driver's settings), as with
  // SettingsRegistry::Load.
  registry.SetAliasNotices(false);
  for (const auto& [key, node] : table) {
    const std::string name(key.str());
    if (name.starts_with("launcher_")) continue;
    std::string text;
    switch (node.type()) {
      case toml::node_type::boolean:
        text = node.as_boolean()->get() ? "true" : "false";
        break;
      case toml::node_type::integer:
        text = std::to_string(node.as_integer()->get());
        break;
      case toml::node_type::floating_point:
        text = std::format("{}", node.as_floating_point()->get());
        break;
      case toml::node_type::string:
        text = node.as_string()->get();
        break;
      default:
        continue;
    }
    if (rex::Result<void> set = registry.SetText(rex::SettingLayer::kEnvironment, name, text); !set) {
      REXLOG_WARN("[options] {} {}: {}", options_path.filename().string(), name, set.error().GetDescription());
    }
  }
  registry.SetAliasNotices(true);
}

void ApplyDerivedOptions(rex::SettingsRegistry& registry) {
  Settings& settings = GetSettings();

  // NativeXRenderer (native_x_renderer.enabled, the launcher's renderer row): its own Xenos graphics driver on SDK 0.13
  // (its D195), served by a module of this executable (src/ghwor_app.h). Before SDK 0.13 the game chose the SDK's
  // Vulkan backend for it instead (gpu_backend = vulkan).
  const bool native = SettingValue<bool>("native_x_renderer.enabled", false);
  if (native) {
    Lock(registry, "gpu.driver", "native");
    REXLOG_INFO("[options] gpu.driver set to native: NativeXRenderer draws");
  }
  const std::string aa = SettingValue<std::string>("native_x_renderer.antialiasing", std::string());
  const bool temporal = native && IsTemporalAntialiasing(aa);

  // The frame rate (src/framerate.cpp): above 60 the emulated vertical blank runs at that rate (gpu.vblank_rate; the
  // game is still told the video mode's rate, and src/framerate.cpp's hooks keep its clocks). At 60 it is left alone,
  // so a gpu.vblank_rate given on its own still counts.
  int32_t frame_rate = settings.frame_rate.Get();
  // Frame generation (NativeXRenderer D123; GH Warriors of Rock Launcher's Video > Frame generation): the frame rate
  // chosen is the one shown, so the game runs at half of it and AMD FSR 3.1 draws a frame between each two of its own.
  // It needs DLSS or FSR 3.1 (NativeXRenderer turns it off otherwise and says so) and 120 FPS or more: the game at 60 or
  // more, never below the console's.
  bool frame_generation = temporal && SettingValue<bool>("native_x_renderer.frame_generation", false);
  if (frame_generation && frame_rate < 120) {
    Lock(registry, "native_x_renderer.frame_generation", "false");
    frame_generation = false;
    REXLOG_INFO("[options] frame generation off: it needs " GAME_FRAME_RATE_CVAR " at 120 or more (the game would run "
                "at {} FPS)",
                frame_rate / 2);
  } else if (frame_generation) {
    REXLOG_INFO("[options] frame generation: {} FPS shown, the game at {}", frame_rate, frame_rate / 2);
    frame_rate /= 2;
  }
  // V-Sync off (the game's vertical blank on its own timer: gpu.vblank_follows_display false): just under the display's
  // own rate when the frame rate chosen is that rate, within 2 % (159.56 for 160 on a 159.962 Hz monitor). At the
  // round number the timer ran a hair faster than the panel, and a G-Sync monitor tore at its ceiling; at the
  // display's rate it did not (Gustavo in GH Metallica, 2026-11-04), but with the timer's ticks now within
  // microseconds of their time half the frames would come a hair early. 0.25 % under, as the SDK keeps a variable
  // refresh rate display with V-Sync (its vblank thread); with V-Sync on a fixed refresh display the vertical blank
  // follows the display's.
  double rate = frame_rate;
#ifdef __PROSPERO__
  // VideoOut's high frame rate is 119.88 Hz: at a round 120 the game would run ahead and drop a frame every 8 s.
  if (frame_rate == 120) {
    rate = 119.88;
  } else if (frame_rate == 60) {
    // Its half, for the same reason. The game's clock is real time, so its speed stays right.
    rate = 59.94;
    Lock(registry, "gpu.vblank_rate", std::to_string(rate));
    rex::translate_trace::g_budget_ns.store(uint64_t(1e9 / rate), std::memory_order_relaxed);
    REXLOG_INFO("[options] " GAME_FRAME_RATE_CVAR " 60: the emulated vertical blank at {:.2f} Hz", rate);
  }
#endif
#ifdef _WIN32
  // V-Sync on (gpu.vblank_follows_display, which the launcher writes with it) shows no more frames than the display's
  // refresh rate: a rate above it would run the game's vertical blank, and every count of frames, faster than the
  // frames shown. The display's rate then (Gustavo, 2026-11-18: "V-Sync manda"; the launcher's row says so).
  const bool follows_display = SettingValue<bool>("gpu.vblank_follows_display", false);
  if (frame_rate > 60 && follows_display) {
    double display = DisplayRefresh(SettingValue<int32_t>("ui.monitor", 0));
    if (display > 0.0 && frame_rate > display * 1.02) {
      REXLOG_INFO("[options] V-Sync on: {} FPS is above the display's {} Hz, so the game runs at the display's (V-Sync "
                  "off for {})",
                  frame_rate, RefreshText(display), frame_rate);
      frame_rate = int32_t(std::lround(display));
      rate = display;
    }
  }
  if (frame_rate > 60 && !follows_display) {
    double display = DisplayRefresh(SettingValue<int32_t>("ui.monitor", 0));
    if (display > 0.0 && std::abs(display - frame_rate) <= frame_rate * 0.02) {
      rate = display * (1.0 - 0.0025);
      REXLOG_INFO("[options] V-Sync off: the game at {:.2f} Hz, just under the display's {} ({} chosen)", rate,
                  RefreshText(display), frame_rate);
    }
  }
#endif
  if (frame_rate > 60) {
    Lock(registry, "gpu.vblank_rate", std::to_string(rate));
    rex::translate_trace::g_budget_ns.store(uint64_t(1e9 / rate), std::memory_order_relaxed);
    REXLOG_INFO("[options] " GAME_FRAME_RATE_CVAR " {}: the emulated vertical blank at {:.2f} Hz", frame_rate, rate);
    // NativeXRenderer's ambient occlusion (the launcher's row): without a temporal upscaler its noise is the same in
    // every frame; changed every frame (its D187) the eye averages the grain away at a high frame rate (Gustavo at
    // 160 in Rock Band 2, 2026-11-27), where at 60 it could shimmer. Above 60 only; at 60 ghwor.toml's value counts.
    // With DLSS or FSR 3.1 the noise changes every frame anyway.
    if (native) Lock(registry, "native_x_renderer.ao_noise_moves", "true");
  }

  // The split render (src/split_render.cpp, Gustavo's ghwor.scene_every_frame, the launcher's "Venue at the full frame
  // rate"): the game draws the main view's 3D scene over two frames (the stage and the crowd in one, the band and the
  // post-processing in the next), as on the console, and it stays so with DLAA, DLSS and FSR 3.1 (NativeXRenderer's
  // D159): the profile (src/native_x_renderer_ghwor.cpp) names the stage's copy (< 0x8255A994), where their view pauses
  // for the next frame, and the whole scene's (< 0x8264C1B8), where they run once a pair. ghwor.scene_every_frame = true
  // draws the scene whole in every frame, the upscaler then on each. Frame generation (D123) takes each frame's view,
  // which a pair gives every other frame only: with it ghwor.scene_every_frame is set to true at startup.
  bool every_frame = settings.scene_every_frame.Get();
  if (native) {
    if (frame_generation && !every_frame) {
      Lock(registry, "ghwor.scene_every_frame", "true");
      every_frame = true;
      REXLOG_INFO("[options] ghwor.scene_every_frame set to true: frame generation with {} takes the 3D view of every "
                  "frame, which the split render gives every other frame only",
                  aa);
    } else if (temporal && every_frame) {
      REXLOG_INFO("[options] ghwor.scene_every_frame = true with {}: the 3D scene whole in every frame, the upscaler "
                  "on each",
                  aa);
    } else if (temporal) {
      REXLOG_INFO("[options] the split render stays on with {}: the 3D scene over two frames as on the console, the "
                  "upscaler once a pair, at the whole scene's copy (NativeXRenderer's D159)",
                  aa);
    }
    // The ambient occlusion's denoise (NativeXRenderer D187; src/startup.cpp's four passes, Rock Band 2's): those passes
    // remove a noise that is the same in every frame without a temporal upscaler. DLAA, DLSS and FSR 3.1 change it in
    // every frame and accumulate it away, so with them the library's own single pass (native_x_renderer.ao_denoise =
    // 0): the occlusion no softer than it needs to be and three passes fewer on the GPU (Gustavo, 2026-11-27). The
    // blur (native_x_renderer.ao_denoise_blur) is left as it is.
    const int32_t denoise = SettingValue<int32_t>("native_x_renderer.ao_denoise", 0);
    if (temporal && denoise > 1) {
      REXLOG_INFO("[options] native_x_renderer.ao_denoise {} -> 0 with {}: one denoise pass, the upscaler accumulates "
                  "the ambient occlusion's noise away",
                  denoise, aa);
      Lock(registry, "native_x_renderer.ao_denoise", "0");
    }
  }

  // NativeXRenderer's DLSS evaluation one frame late (D164, native_x_renderer.upscale_late, DLSS's upscaling modes
  // only) shows the upscaled image a pair later. With ghwor.upscale_after_effects the bloom and the depth of field come
  // before the upscale point, so they are delayed with the 3D image. Without it they stay after it, drawn from the
  // newer frame over the 3D image of the pair before: while the camera moves their glow and blur can sit off the
  // objects, and a camera cut shows one pair of the old shot under the new shot's glow. The two are independent
  // launcher switches, both off by default. Played on 2026-11-15 on an RTX A2000 at 3840x2160 with DLSS Performance
  // (CNN) and the 120 FPS setting, the late evaluation alone looked right: that offset was not noticed. With
  // ghwor.scene_every_frame = true (set above for frame generation) the upscaler runs in every frame, with no
  // alternating frames to even out, so it is turned off then. With DLAA the upscaler's input is its own output, which
  // the frame draws into after the upscale point, so NativeXRenderer does not apply it (D164 since 0237995).
  if (SettingValue<bool>("native_x_renderer.upscale_late", false)) {
    if (aa.rfind("dlss_", 0) != 0) {
      REXLOG_INFO("[options] native_x_renderer.upscale_late ignored with {}: it applies to DLSS's upscaling modes, "
                  "not to DLAA",
                  aa);
    } else if (every_frame) {
      Lock(registry, "native_x_renderer.upscale_late", "false");
      REXLOG_INFO("[options] native_x_renderer.upscale_late ignored: with ghwor.scene_every_frame = true the upscaler "
                  "runs in every frame, and the late evaluation only evens out frames that alternate");
    } else if (!settings.upscale_after_effects.Get()) {
      REXLOG_INFO("[options] native_x_renderer.upscale_late without ghwor.upscale_after_effects: the bloom and the "
                  "depth of field are drawn from the newer frame over the 3D image of the pair before (their glow "
                  "and blur can sit off the objects while the camera moves, and a camera cut shows one pair of the "
                  "old shot under the new shot's glow)");
    } else {
      REXLOG_INFO("[options] native_x_renderer.upscale_late with ghwor.upscale_after_effects: the bloom and the depth "
                  "of field come before the upscaler and are shown a pair later with the 3D image");
    }
  }

  // Ultrawide on the Xenos path (src/widescreen.cpp): the cameras see with the window's aspect ratio, so the
  // presenter must stretch the frame over the window instead of showing it 16:9 with bars. The launcher
  // writes both; this covers ghwor.ultrawide given alone (the command line). NativeXRenderer fills the
  // window itself (native_x_renderer.fill_screen).
  if (!native && settings.ultrawide.Get() && SettingValue<bool>("gpu.xenos.present_letterbox", true)) {
    Lock(registry, "gpu.xenos.present_letterbox", "false");
    REXLOG_INFO("[options] gpu.xenos.present_letterbox set to false: " GAME_ULTRAWIDE_CVAR " stretches the image");
  }

  const bool fullscreen = SettingValue<bool>("ui.fullscreen", true);
  REXLOG_INFO("[options] monitor={} scale={}x{} display={} window={}x{} video_mode={}x{} gpu.driver={} anisotropic={} "
              "native_x_renderer={} language={} " GAME_FRAME_RATE_CVAR "={} vblank_rate={} " GAME_ULTRAWIDE_CVAR "={}",
              SettingValue<int32_t>("ui.monitor", 0), SettingValue<int32_t>("gpu.resolution_scale_x", 1),
              SettingValue<int32_t>("gpu.resolution_scale_y", 1),
              fullscreen ? (SettingValue<bool>("ui.fullscreen_exclusive", false) ? "fullscreen" : "borderless")
                         : "window",
              SettingValue<int32_t>("ui.window_width", 0), SettingValue<int32_t>("ui.window_height", 0),
              SettingValue<int32_t>("ui.video_mode_width", 0), SettingValue<int32_t>("ui.video_mode_height", 0),
              SettingValue<std::string>("gpu.driver", ""), SettingValue<int32_t>("gpu.anisotropic_override", 3), native,
              SettingValue<uint32_t>("kernel.user_language", 0), settings.frame_rate.Get(),
              RefreshText(SettingValue<double>("gpu.vblank_rate", 0.0)), settings.ultrawide.Get());
}

}  // namespace ghwor
