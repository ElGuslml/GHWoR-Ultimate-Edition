// NativeXRenderer's interface without the renderer, for the PS5: DiligentCore has no console window yet, so the SDK's
// Xenos renderer draws the game. native_x_renderer.enabled is never registered, which every caller reads as off.
#include <native_x_renderer/hooks.h>
#include <native_x_renderer/native_x_renderer.h>

namespace native_x_renderer {

namespace detail {
bool g_hooks_active = false;
void Enter(Call, PPCContext&, uint8_t*) {}
void Leave(Call, PPCContext&, uint8_t*) {}
}  // namespace detail

const char* Describe() { return "NativeXRenderer: not in the PS5 build, the Xenos renderer draws the game"; }
const char* CallName(Call) { return ""; }
rex::Result<void> RegisterSettings(rex::ISettingsRegistry&) { return {}; }
void SetProfile(const Profile&) {}
void RegisterModules(std::vector<rex::IModule*>&) {}
bool Requested() { return false; }
bool ToolModeRequested() { return false; }
int RunToolMode(const Profile&, const std::filesystem::path&, const std::filesystem::path&) { return 1; }
bool Renders() { return false; }
double AspectFactor() { return 1.0; }
void SetGameAspectBox(bool) {}
void BeginView(const float*) {}
void EndViewGeometry() {}
void ResetTemporalHistory() {}
void SetMainActivity(bool) {}
void ReplaceTexture(uint64_t, const std::filesystem::path&, float) {}
void PreloadTextureImage(const std::filesystem::path&, float) {}

}  // namespace native_x_renderer
