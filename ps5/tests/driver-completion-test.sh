#!/bin/sh
# The driver's completion poll and flip thread, before and after ps5/driver/*.patch: the original must fail, the patched one pass.
# DRIVER_SOURCE: a folder with the original radv_ps5_*.c and wsi.c (revision 47e9eb61ee7).
set -e
cd "$(dirname "$0")/../.."
source=${DRIVER_SOURCE:-../../driver-source-47e9eb61ee7}
out=$(mktemp -d)
mkdir -p "$out/src/amd/vulkan/winsys/ps5" "$out/src/vulkan/wsi"
cp "$source"/radv_ps5_* "$out/src/amd/vulkan/winsys/ps5/"
cp "$source/wsi.c" "$out/src/vulkan/wsi/wsi_common_videoout.c"
build() {  # name, flags
  awk '/^uint64_t$/ { held = $0; next } held && /^radv_ps5_queue_poll/ { on = 1; print held } { held = "" }
       /^\/\* -+ the GPU itself/ { on = 0 } on' "$out/src/amd/vulkan/winsys/ps5/radv_ps5_winsys.c" > "$out/driver-poll.inc"
  grep -q radv_ps5_queue_wait_seq "$out/driver-poll.inc"
  awk '/^static int$/ { held = $0; next } held && /^videoout_flip_thread/ { on = 1; print held } { held = "" }
       on { print } on && /^}/ { exit }' "$out/src/vulkan/wsi/wsi_common_videoout.c" > "$out/driver-flip.inc"
  grep -q sceVideoOutSubmitFlip "$out/driver-flip.inc"
  cc -std=gnu2x -O1 -g $2 -Wall -Wno-unused-function -I"$out" ps5/tests/driver-completion-test.c -o "$out/$1" -lpthread
  cc -std=gnu2x -O1 -g $2 -Wall -I"$out" ps5/tests/driver-flip-test.c -o "$out/$1-flip"
}
build original ""
if "$out/original" > "$out/original.log" 2>&1; then echo "the original driver passes: the test proves nothing"; exit 1; fi
if "$out/original-flip" >> "$out/original.log" 2>&1; then echo "the original flip thread passes: the test proves nothing"; exit 1; fi
echo "original driver, must fail:"; sed 's/^/  /' "$out/original.log"
for patch in "$PWD"/ps5/driver/*.patch; do (cd "$out" && patch -p1 -s < "$patch"); done
for checks in address,undefined thread; do
  build patched "-DPATCHED -fsanitize=$checks"
  echo "patched driver ($checks):"; "$out/patched"; "$out/patched-flip"
done
