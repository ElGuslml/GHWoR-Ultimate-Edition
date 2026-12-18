# Stutters at regular intervals with V-Sync (SDK 0.13 builds)

**Symptom:** with V-Sync on, a short stutter every 15-30 seconds. Builds from before the move to SDK 0.13 did not have
it. The log says `vblank_follows_display: the timer at 120 Hz, the display 0 Hz is not a whole multiple of it`.

**Cause:** NativeXRenderer did not give the SDK the window, so the game's vertical blank could not follow the monitor's
and ran on a timer of its own, slightly off the display's rate.

**Fix:** NativeXRenderer gives the SDK the window. The log now says `following the display's vertical blank`.

**Turn it off:** V-Sync off (Settings > Display) puts the vertical blank back on the timer.
