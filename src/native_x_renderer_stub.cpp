// ghwor - NativeXRenderer's interface where it is not built (macOS, where it needs Windows APIs): the game is drawn by
// the SDK's Vulkan driver. Nothing is registered, so native_x_renderer.enabled stays off.

#include <native_x_renderer/hooks.h>
#include <native_x_renderer/native_x_renderer.h>

#include <filesystem>
#include <vector>

namespace native_x_renderer {

const char* Describe() { return "NativeXRenderer is not part of this build"; }

rex::Result<void> RegisterSettings(rex::ISettingsRegistry&) { return {}; }

void SetProfile(const Profile&) {}

void RegisterModules(std::vector<rex::IModule*>&) {}

bool ToolModeRequested() { return false; }

int RunToolMode(const Profile&, const std::filesystem::path&, const std::filesystem::path&) { return 1; }

bool Renders() { return false; }

double AspectFactor() { return 1.0; }

void ResetTemporalHistory() {}

void SetMainActivity(bool) {}

void ReplaceTexture(uint64_t, const std::filesystem::path&, float) {}

void PreloadTextureImage(const std::filesystem::path&, float) {}

namespace detail {

bool g_hooks_active = false;

void Enter(Call, PPCContext&, uint8_t*) {}

void Leave(Call, PPCContext&, uint8_t*) {}

}  // namespace detail
}  // namespace native_x_renderer
