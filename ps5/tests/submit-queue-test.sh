#!/bin/sh
# The driver's submissions on a thread of their own (src/ps5/submit_queue.h), on the Mac or Linux: with the address and
# undefined behaviour checks, then with the check for data races.
set -e
cd "$(dirname "$0")/../.."
out=$(mktemp -d)
for checks in address,undefined thread; do
  clang++ -std=c++23 -O1 -g -fsanitize=$checks -Wall -Wextra -Isrc/ps5 ps5/tests/submit-queue-test.cpp -o "$out/test"
  "$out/test"
done
