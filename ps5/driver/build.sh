#!/usr/bin/env bash
# The Vulkan driver's archive with the patches of this folder, for link-title.sh (RADV_ARCHIVE). Runs in the build image.
#   build.sh <copy of PS5_Vulkan/.deps/work, bound over the original> <PS5_Vulkan> <output folder, new>
# The copy keeps the original's build folder, so ninja makes only what the patches change. The driver's build id (part of
# its pipeline cache's identity) stays that of the published revision: the patches change no shader.
set -euo pipefail
work=$1 vulkan=$2 out=$3
here=$(cd -- "$(dirname -- "$0")" && pwd)
[[ ! -e $out ]] || { echo "driver/build.sh: $out exists" >&2; exit 2; }
revision=$(<"$work/radv-src/.revision")
[[ $revision == 47e9eb61ee7e1112194557e1e047178562827bc6 ]] || { echo "driver/build.sh: revision $revision" >&2; exit 2; }
# The compiler of the published archive: with it, an unpatched build is the same byte for byte.
[[ $(clang -dumpversion) == 18.1.3 ]] || { echo "driver/build.sh: clang 18.1.3 is needed (image ghwor-ps5-build:1)" >&2; exit 2; }
sums=$(cd "$here" && sha256sum ./*.patch)
if [[ ! -f $work/radv-src/.patched ]]; then
    for patch in "$here"/*.patch; do patch -d "$work/radv-src" -p1 --forward --fuzz=0 < "$patch"; done
    printf '%s\n' "$sums" > "$work/radv-src/.patched"
fi
[[ $(<"$work/radv-src/.patched") == "$sums" ]] || { echo "driver/build.sh: the copy has other patches" >&2; exit 2; }
export PATH="$work/radv-clc-bin:$PATH"
ninja -C "$work/radv-build-ps5-release" src/amd/vulkan/libvulkan_radeon.a
mkdir -p "$out"
cp "$work/radv-build-ps5-release/src/amd/vulkan/libvulkan_radeon.a" "$out/libvulkan_radeon.ps5.a"
{
    echo "RADV for the PlayStation 5, PS5_Mesa $revision with ghwor-ps5's patches"
    printf '%s\n' "$sums"
    echo "published archive sha256: $(sha256sum "$vulkan/.deps/native/radv-release/lib/libvulkan_radeon.ps5.a" | cut -d' ' -f1)"
    echo "this archive sha256: $(sha256sum "$out/libvulkan_radeon.ps5.a" | cut -d' ' -f1)"
} | tee "$out/PROVENANCE.txt"
