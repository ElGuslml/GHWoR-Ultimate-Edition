#!/bin/sh
# The steps of the renderer's thread (rexglue-sdk/include/rex/translate_trace.h) with known times, on the Mac or Linux.
set -e
cd "$(dirname "$0")/../.."
out=$(mktemp -d)
clang++ -std=c++23 -O1 -g -fsanitize=address,undefined -Wall -Wextra -I../rexglue-sdk/include \
  ps5/tests/translate-trace-test.cpp -o "$out/test"
"$out/test"
