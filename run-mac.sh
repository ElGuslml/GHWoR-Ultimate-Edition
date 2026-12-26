#!/bin/sh
# Runs the macOS development build with light settings (8 GB Macs). Extra arguments go to the game.
cd "$(dirname "$0")/out/build/mac-arm64-release" || exit 1
# REX_FPS_CAP: even frame pacing on the M1 (0 turns it off).
export REX_FPS_CAP="${REX_FPS_CAP:-30}"
# HUD=1: Apple's Metal overlay (FPS, GPU time per frame). TUNE=1: MoltenVK settings to compare against the defaults.
[ "$HUD" = 1 ] && export MTL_HUD_ENABLED=1
if [ "$TUNE" = 1 ]; then
  export MVK_CONFIG_FAST_MATH_ENABLED=1 MVK_CONFIG_SYNCHRONOUS_QUEUE_SUBMITS=0
fi
# No crowd, ambient occlusion or vignette; LITE=0 brings them back.
if [ "$LITE" != 0 ]; then
  set -- --ghwor.crowd=false --ghwor.fx_ambient_occlusion=false --ghwor.fx_vignette=false "$@"
fi
# NativeXRenderer, where its build exists (docs/technical/macos.md): drawn at SCALE times 720p (0.75: 540p; 1: 720p), without antialiasing.
# NXR=0: the SDK's renderer.
if [ "$NXR" != 0 ] && [ -x ../mac-arm64-nxr/GHWoRRecomp ]; then
  cd ../mac-arm64-nxr || exit 1
  export DYLD_FALLBACK_LIBRARY_PATH="/opt/homebrew/lib"
  set -- --gpu.driver=native --native_x_renderer.resolution_scale="${SCALE:-0.75}" \
    --native_x_renderer.antialiasing=off "$@"
fi
VULKAN_SDK="${VULKAN_SDK:-/opt/homebrew}" exec ./GHWoRRecomp --hid.mnk_mode=true \
  --ui.fullscreen=false --ui.window_width=1280 --ui.window_height=720 \
  --ghwor.fx_motion_blur=false --ghwor.fx_depth_of_field=false --ghwor.fx_bloom=false \
  --ghwor.fx_grain=false --gpu.anisotropic_override=3 \
  --gpu.xenos.texture_cache_memory_limit_soft=128 --gpu.xenos.texture_cache_memory_limit_hard=256 \
  "$@"
