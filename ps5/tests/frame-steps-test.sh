#!/bin/sh
# The sums of the drawing steps (rexglue-sdk/include/rex/frame_steps.h) with known times, on the Mac or Linux.
set -e
cd "$(dirname "$0")/../.."
out=$(mktemp -d)
clang++ -std=c++23 -O1 -g -fsanitize=address,undefined -Wall -Wextra -I../rexglue-sdk/include \
  ps5/tests/frame-steps-test.cpp -o "$out/test"
"$out/test"
