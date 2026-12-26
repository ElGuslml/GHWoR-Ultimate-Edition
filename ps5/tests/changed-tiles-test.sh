#!/bin/sh
# Loading only the changed tiles of a big texture against loading the whole, on the Mac or Linux.
set -e
cd "$(dirname "$0")/../.."
out=$(mktemp -d)
sdk=../rexglue-sdk/src
python3 -I ps5/tests/spirv-to-cpp.py $sdk/gpu/xenos/shaders/vulkan_spirv/texture_load_32bpb_scaled_cs.h > "$out/load-shader.h"
clang++ -std=c++23 -O1 -g -fsanitize=address,undefined -fno-sanitize=shift,unsigned-integer-overflow -Wall -Wextra -I$sdk -I"$out" \
  ps5/tests/changed-tiles-test.cpp -o "$out/test"
"$out/test"
