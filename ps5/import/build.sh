#!/bin/bash
# Builds ghwor-import (main.cpp) with clang++ (17 or newer): build.sh [out folder]. For Linux, run it in the port's
# container (docs/PS5.md); it needs no PS5 SDK.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd); game=$(cd "$here/../.." && pwd); L=$game/recomp_launcher
out=${1:-$here/out}; mkdir -p "$out"
CXX=${CXX:-clang++}; CC=${CC:-clang}; SDK=${REXGLUE_SDK:-$game/../rexglue-sdk}; J=${JOBS:-4}
inc="-I$here/compat -I$L -I$L/include -I$L/src -I$L/src/core -I$L/src/services -I$L/modules/guitar_hero -I$game/launcher -I$game/src -I$game/res -I$L/thirdparty/stb -I$L/thirdparty/meshoptimizer -I$L/thirdparty/dr_libs -I$L/thirdparty/opus/include"
src=$(ls "$L"/modules/guitar_hero/*.cpp | grep -vE '/page_|character_preview|drum_ai|gh_options|guitar_hero/guitar_hero\.cpp|guitar_hero/highway\.cpp|highway_render|highway_scene|gem_profiles')
src="$src $L/src/services/iso.cpp $L/src/services/dlc.cpp $L/thirdparty/meshoptimizer/simplifier.cpp $L/thirdparty/meshoptimizer/allocator.cpp $here/compat/windows.cpp $here/main.cpp"
[ -f "$L/thirdparty/stb/stb_image.h" ] || inc="$inc -I$SDK/thirdparty/stb"
rule() { objects="$objects $1"; printf '%s: %s\n\t%s\n' "$1" "$2" "$3" >>"$out/rules.mk"; }
objects=; : >"$out/rules.mk"
for f in $src; do o=$out/$(basename "$f").o
  rule "$o" "$f" "$CXX -std=c++23 -O2 -DNDEBUG -march=${MARCH:-native} -w -include optional -include cstring -include windows.h $inc -c $f -o $o"; done
for f in "$L"/thirdparty/opus/{src,celt,silk}/*.c; do o=$out/opus_$(basename "$f").o
  rule "$o" "$f" "$CC -O2 -DNDEBUG -w -DOPUS_BUILD -DUSE_ALLOCA -DHAVE_LRINTF -DHAVE_LRINT -I$L/thirdparty/opus/include -I$L/thirdparty/opus/celt -I$L/thirdparty/opus/silk -c $f -o $o"; done
make -s -k -B -j "$J" -f "$out/rules.mk" $objects
$CXX -o "$out/ghwor-import" $objects -lpthread
echo "built $out/ghwor-import"
