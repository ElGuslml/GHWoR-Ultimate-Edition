#!/bin/bash
# chart-guard-test.sh: builds and runs chart-guard-test.cpp.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd); bin=$(mktemp -d)/chart-guard-test
clang++ -std=c++23 -O1 -g -fsanitize=address,undefined -Wall -I"$here/../../src" -o "$bin" "$here/chart-guard-test.cpp"
"$bin"
