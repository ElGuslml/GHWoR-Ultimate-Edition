#!/bin/bash
# bank-reader-test.sh <the converter's out folder> <the SDK's Linux build> <song folders>...: builds and runs bank-reader-test.cpp.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd); game=$here/../..; L=$game/recomp_launcher; SDK=$game/../rexglue-sdk; out=$1; lib=$2; shift 2
inc=$(find "$SDK/thirdparty" -maxdepth 3 -type d -name include | sed 's/^/-I/' | tr '\n' ' ')
clang++-20 -std=c++23 -O2 -w -march=x86-64-v3 -I"$SDK/include" $inc -I"$lib/include" -I"$game/src" -I"$L" -I"$L/guitar_hero" \
  -include "$game/src/ps5/msvc_stdio.h" -o /tmp/bank-reader-test "$here/bank-reader-test.cpp" "$game/src/clonehero_audio.cpp" "$L/guitar_hero/audio_file.cpp" \
  "$L/guitar_hero/vorbis.cpp" "$L/guitar_hero/loudness.cpp" -I"$L/thirdparty/opus/include" "$out"/opus_*.o -L"$lib" -lrexbase -Wl,-rpath,"$lib" $(ls "$lib"/libspdlog.a "$lib"/libfmt.a 2>/dev/null) -lpthread -ldl
/tmp/bank-reader-test "$@"
