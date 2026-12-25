#!/usr/bin/env bash
# Builds the PS5 title folder. Run it in the build container (docs/PS5.md); assets/ must hold your extracted game.
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd); parent=$(dirname "$root")
sdk=${PS5_PAYLOAD_SDK:-$parent/PS5_VulkanTemplate/.deps/native/ps5-payload-sdk}
vulkan=${PS5_VULKAN_DIR:-$parent/PS5_Vulkan}; rexsdk=${REXSDK_DIR:-$parent/rexglue-sdk}; jobs=${BUILD_JOBS:-4}
for f in "$sdk/toolchain/prospero.cmake" "$vulkan/.deps/native/radv-release/lib/libvulkan_radeon.ps5.a" "$root/assets/default.xex"; do
  [[ -f $f ]] || { echo "missing $f" >&2; exit 2; }
done
apply_patch() {
  git -C "$1" apply --check -R "$2" 2>/dev/null && return
  git -C "$1" apply --whitespace=nowarn "$2"; echo "applied ${2##*/}"
}
apply_patch "$rexsdk/thirdparty/sdl3" "$rexsdk/tools/patches/sdl-ps5.patch"
apply_patch "$rexsdk/thirdparty/FFmpeg" "$rexsdk/tools/patches/ffmpeg-ps5.patch"
host=${REX_HOST_BUILD:-$root/out/build/ps5-host} build=$root/out/build/ps5
if [[ ! -f $host/build.ninja ]]; then
  cmake -S "$rexsdk" -B "$host" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang-20 \
    -DCMAKE_CXX_COMPILER=clang++-20 -DCMAKE_LINKER_TYPE=LLD -DREXGLUE_ENABLE_TRACY=OFF
fi
cmake --build "$host" --target rexglue -j "$jobs"
rexglue=$(find "$host" "$rexsdk/out" -type f -name rexglue -perm -u+x 2>/dev/null | head -1)
[[ -n $rexglue ]] || { echo "rexglue was not built" >&2; exit 1; }
[[ ${1:-} == host ]] && exit 0
configure() {
  cmake -S "$root" -B "$build" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$sdk/toolchain/prospero.cmake" \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS_RELEASE="-O2 -DNDEBUG" -DCMAKE_CXX_FLAGS_RELEASE="-O2 -DNDEBUG" \
    -DREXSDK_DIR="$rexsdk" -DREXGLUE_HOST_TOOL="$rexglue" -DREXGLUE_ENABLE_TRACY=OFF -DGHWOR_PS5_VULKAN_DIR="$vulkan"
}
configure
cmake --build "$build" --target ghwor_codegen -j "$jobs"
configure
cmake --build "$build" --target ghwor -j "$jobs" -- -k 0
for app in "$build"/dist/*/; do mkdir -p "$app/phone"; cp "$root"/ps5/phone/* "$app/phone/"; done  # the phone page
echo "title folder: $build/dist"
