#!/bin/sh
# The player's files are replaced whole or not at all (src/safe_file.h), on the Mac or Linux.
set -e
cd "$(dirname "$0")/../.."
out=$(mktemp -d)
clang++ -std=c++23 -O1 -g -fsanitize=address,undefined -Wall -Wextra -Isrc ps5/tests/safe-file-test.cpp -o "$out/test"
"$out/test"
