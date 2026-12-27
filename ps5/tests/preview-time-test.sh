#!/bin/bash
# preview-time-test.sh <the converter's out folder (ps5/import/build.sh)> <song folders>...: builds and runs preview-time-test.cpp.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd); L=$here/../../recomp_launcher; out=$1; shift
clang++ -std=c++23 -O2 -w -include optional -include cstring -include windows.h -I"$here/../import/compat" -I"$L" -I"$L/guitar_hero" \
  -o /tmp/preview-time-test "$here/preview-time-test.cpp" "$out"/{audio_file,vorbis}.cpp.o "$out"/opus_*.o "$out"/windows.cpp.o -lpthread
/tmp/preview-time-test "$@"
