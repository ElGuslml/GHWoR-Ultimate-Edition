#!/bin/bash
# save-backups-test.sh: builds and runs save-backups-test.cpp.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd); bin=$(mktemp -d)/save-backups-test
clang++ -std=c++23 -O1 -g -fsanitize=address,undefined -Wall -I"$here/../../src" -o "$bin" "$here/save-backups-test.cpp" "$here/../../src/save_backups.cpp"
"$bin"
