# macOS (Apple Silicon)

Status: experimental. A development build that boots and plays songs on an M1 with 8 GB, at about 28 FPS.

## Differences from Windows

- No launcher and no settings menu inside the game (`src/settings_menu_stub.cpp`).
- No NativeXRenderer (`src/native_x_renderer_stub.cpp`): the SDK's Vulkan driver draws, through MoltenVK.
- Thread waits poll instead of blocking on host events (`src/thread_waits.cpp`).

## Building

1. `brew install cmake ninja molten-vk vulkan-loader vulkan-headers`, and Apple's Command Line Tools.
2. `git submodule update --init --recursive`
3. Put your own disc's files in `assets/` (`assets/README.md`). `rexglue vfs dump` reads only trimmed images.
4. `VULKAN_SDK=/opt/homebrew cmake --preset mac-arm64-release`
5. `VULKAN_SDK=/opt/homebrew cmake --build out/build/mac-arm64-release --target ghwor -j 3`

## Running

`./run-mac.sh` turns the keyboard on, uses light graphics settings and caps the game at 30 FPS.

- `REX_FPS_CAP=0`: no cap.
- `HUD=1`: Apple's Metal performance overlay.
- `REX_HOIST_UPLOADS=0`: the SDK's earlier upload order, to compare if geometry looks wrong.

## Performance

The GPU is the limit. The SDK's driver ends the render pass for each shared memory upload and each copy of
the guest's render targets, and a tile-based GPU stores and reloads the targets each time. Uploads of pages
that no earlier work of the submission used now run before it (about 140 render passes a frame became 60 to
90). The cuts left are mostly the copies.
