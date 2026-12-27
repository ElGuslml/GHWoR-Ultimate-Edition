#!/bin/bash
# The menus' texts (src/own_menus_texts.cpp), on this machine.
set -euo pipefail
cd "$(dirname "$0")/../.."
out=$(mktemp -d)
c++ -std=c++23 -Wall -Isrc ps5/tests/own-menus-test.cpp src/own_menus_texts.cpp -o "$out/test"
"$out/test"
