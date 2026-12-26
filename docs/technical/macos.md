# macOS (Apple Silicon)

Status: experimental. A development build that boots and plays songs on an M1 with 8 GB, at about 28 FPS.

## Differences from Windows

- No launcher and no settings menu inside the game (`src/settings_menu_stub.cpp`).
- NativeXRenderer is optional (below). Without it, `src/native_x_renderer_stub.cpp` and the SDK's Vulkan driver
  draw, through MoltenVK.
- Thread waits poll instead of blocking on host events (`src/thread_waits.cpp`).

## Building

1. `brew install cmake ninja molten-vk vulkan-loader vulkan-headers`, and Apple's Command Line Tools.
2. `git submodule update --init --recursive`
3. Put your own disc's files in `assets/` (`assets/README.md`). `rexglue vfs dump` reads only trimmed images.
4. `VULKAN_SDK=/opt/homebrew cmake --preset mac-arm64-release`
5. `VULKAN_SDK=/opt/homebrew cmake --build out/build/mac-arm64-release --target ghwor -j 3`

## Running

`./run-mac.sh` turns the keyboard on, uses light graphics settings and caps the game at 30 FPS.

- `LITE=0`: the crowd, ambient occlusion and vignette back (off by default).
- `SCALE=1`: NativeXRenderer draws at 720p (by default 0.75, 540p).
- `REX_FPS_CAP=0`: no cap.
- `HUD=1`: Apple's Metal performance overlay.
- `REX_HOIST_UPLOADS=0`: the SDK's earlier upload order, to compare if geometry looks wrong.

## NativeXRenderer

Faster than the SDK's renderer on the M1. Songs, FPS on average (1 % low), without antialiasing: 42 (29) at
720p, 51 (29) without the crowd, 56 (30) without the crowd at 540p. The SDK's renderer averaged about 33.
Built apart, and `run-mac.sh` uses it when it is there (`NXR=0` goes back):

    VULKAN_SDK=/opt/homebrew cmake --preset mac-arm64-release -B out/build/mac-arm64-nxr -DGHWOR_MAC_NXR=ON
    VULKAN_SDK=/opt/homebrew cmake --build out/build/mac-arm64-nxr --target ghwor -j 3

Left to do: a segmentation fault seen once at startup, resizing the window, DLSS, FSR and frame generation
(Windows only). `REX_FPS_CAP` does not apply to it.

## Performance

The GPU is the limit. The SDK's driver ends the render pass for each shared memory upload and each copy of
the guest's render targets, and a tile-based GPU stores and reloads the targets each time. Uploads of pages
that no earlier work of the submission used now run before it (about 140 render passes a frame became 60 to
90). The cuts left are mostly the copies.
