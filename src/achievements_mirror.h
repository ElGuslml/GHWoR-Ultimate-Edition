// ghwor - the achievement unlocks where RecompLauncher finds them (GHWoR-Ultimate-Edition issue #24).
//
// The SDK keeps the unlocks in the profile's folder (kernel.profile_root/achievements/41560883.toml): the shared store's
// %APPDATA%\ElGuslml Recomps\profiles\<id>\, or RecompLauncher's data folder's profile_store\profiles\<id>\. RecompLauncher
// looks for achievements\<TITLE ID>.toml two folders under %APPDATA% and three under the game's folder, so it never
// found them. The profile's file is copied to <user data>/recomplauncher/achievements/41560883.toml when the title is
// launched (removed when the profile has none: another profile, no unlocks yet) and again at each new unlock, told by
// the SDK (IAchievementManager::RegisterUnlockCallback, after the unlock is saved): nothing is polled.
// `ghwor.recomplauncher_achievements` (on) turns it off.

#pragma once

namespace rex::kernel {
class TitleRuntime;
}

namespace ghwor::achievements_mirror {

// From GhworApp::OnTitleLaunch (the unlocks loaded, the guest not started yet).
void Watch(rex::kernel::TitleRuntime& title);
// From GhworApp::OnTitleExit and OnShutdown.
void Stop();

}  // namespace ghwor::achievements_mirror
