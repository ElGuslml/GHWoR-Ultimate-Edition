#!/bin/sh
# The sums of the threads' work and waits (rexglue-sdk/include/rex/frame_trace.h) with known times, on the Mac or Linux.
set -e
cd "$(dirname "$0")/../.."
out=$(mktemp -d)
clang++ -std=c++23 -O1 -g -fsanitize=address,undefined -Wall -Wextra -I../rexglue-sdk/include \
  ps5/tests/frame-trace-test.cpp -o "$out/test"
"$out/test"
