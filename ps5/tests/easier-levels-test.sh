#!/bin/bash
# easier-levels-test.sh <notes.chart>...: builds and runs easier-levels-test.cpp.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd); bin=$(mktemp -d)/easier-levels-test
clang++ -std=c++23 -O1 -g -fsanitize=address,undefined -Wall -I"$here/../../recomp_launcher/modules/guitar_hero" -o "$bin" "$here/easier-levels-test.cpp"
"$bin" "$@"
