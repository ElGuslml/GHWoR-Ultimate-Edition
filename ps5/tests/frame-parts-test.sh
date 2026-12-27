#!/bin/sh
# The frame statistics (rexglue-sdk/include/rex/frame_parts.h) with known times, on the Mac or Linux.
set -e
cd "$(dirname "$0")/../.."
out=$(mktemp -d)
clang++ -std=c++23 -O1 -g -fsanitize=address,undefined -Wall -Wextra -I../rexglue-sdk/include \
  ps5/tests/frame-parts-test.cpp -o "$out/test"
"$out/test"
