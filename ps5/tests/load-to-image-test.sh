#!/bin/sh
# The load shaders that write into an image against those that write into a buffer, on the Mac or Linux.
set -e
cd "$(dirname "$0")/../.."
out=$(mktemp -d)
s=../rexglue-sdk/src/gpu/xenos/shaders/vulkan_spirv
t() { python3 -I ps5/tests/spirv-to-cpp.py "$s/texture_load_$1_cs.h" "$2"; }
{ t 32bpb_scaled Color; t 32bpb_scaled_image ColorImage; t depth_unorm_scaled DepthUnorm; t depth_unorm_scaled_image DepthUnormImage
  t depth_float_scaled DepthFloat; t depth_float_scaled_image DepthFloatImage; } > "$out/shaders.h"
clang++ -std=c++23 -O1 -g -fsanitize=address,undefined -fno-sanitize=shift,unsigned-integer-overflow -Wall -Wextra -I"$out" \
  ps5/tests/load-to-image-test.cpp -o "$out/test"
"$out/test"
