#!/bin/sh
# The places of a thread (src/thread_places.h) on a stack made in the test, on the Mac or Linux.
set -e
cd "$(dirname "$0")/../.."
out=$(mktemp -d)
clang++ -std=c++23 -O1 -g -fsanitize=address,undefined -Wall -Wextra -I../rexglue-sdk/include \
  ps5/tests/thread-places-test.cpp -o "$out/test"
"$out/test"
