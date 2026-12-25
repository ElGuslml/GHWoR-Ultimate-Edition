cd /w/out/host; R=/w/src/rexglue-sdk; L=$R/out/linux-amd64
C=$(ninja -t commands rexfilesystem 2>/dev/null | grep -E "container\.cpp|unity_0|filesystem.*\.cpp" | head -1); [ -n "$C" ] || C=$(ninja -t commands $L/librexfilesystem.so | grep -E "src/filesystem/" | grep " -c " | head -1)
F=$(echo "$C" | grep -oE " (-I|-isystem ?|-D|-std=)[^ ]+" | tr '\n' ' '); echo "flags: $(echo $F | cut -c1-200)"
rm -f /i/t/map/node* /i/t/read/node*; for m in map read; do mkdir -p /i/t/$m; D=; [ $m = read ] && D=-DREX_READ_PACKAGES
 for f in $R/src/filesystem/{container,stfs,svod,gdfx}.cpp /i/pkgtest.cpp; do clang++-20 -O2 -w $F $D -I$R/src -c $f -o /i/t/$m/$(basename $f).o 2>&1 | grep error | head -5; done
 clang++-20 -o /i/t/pkg_$m /i/t/$m/*.o -L$L -lrexbase -Wl,-rpath,$L $L/libspdlog.a -lpthread -ldl 2>&1 | grep -E "undefined|error" | cut -c1-200 | head -8; done
cd /i/dlc; for m in map read; do ( time /i/t/pkg_$m wor/827* wor/7460* ghwt/$(ls ghwt | head -1) gh5/$(ls gh5 | head -1) ) > /i/t/$m.txt 2>&1 & done; wait; tail -n 9 /i/t/map.txt /i/t/read.txt
