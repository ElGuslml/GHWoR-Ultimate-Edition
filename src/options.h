// ghwor - GH Warriors of Rock Launcher options.
//
// The launcher is a separate executable ("GH Warriors of Rock Launcher.exe", launcher/) that writes
// ghwor_options.toml next to GHWoRRecomp.exe. The game executable only loads it, over ghwor.toml and under the command
// line, and starts right away without showing anything, so it can be launched from Steam Big Picture without a mouse.

#pragma once

#include <rex/result.h>
#include <rex/settings_registry.h>

#include <filesystem>
#include <string>

namespace ghwor {

// Loads options_path (if it exists) on the SDK's environment layer: above ghwor.toml (the file layer), below the
// command line (for example Steam launch options). From GhworApp::OnConfigure, before the SDK reads the other sources.
void LoadLauncherOptions(rex::SettingsRegistry& registry, const std::filesystem::path& options_path);

// The settings that follow from others once every source is read (NativeXRenderer's driver, the frame rate's vertical
// blank, frame generation, the split render, the upscaler's options, ultrawide's stretched image), on the SDK's lock
// layer, and the log line of the effective values. From GhworApp::GetRequirements: after the sources, before the
// drivers start and the startup settings freeze.
void ApplyDerivedOptions(rex::SettingsRegistry& registry);

// Whether a native_x_renderer.antialiasing value is one of NativeXRenderer's temporal modes: DLAA, DLSS and FSR 3.1,
// which accumulate the 3D scene from frame to frame (dlaa, dlss_*, fsr_*).
bool IsTemporalAntialiasing(const std::string& mode);

}  // namespace ghwor
