#!/bin/zsh
# Builds libusb for the .app (installer/macos/make_app.sh runs it): Homebrew's is built for the macOS of the machine it is
# on (26.0 here), the game for macOS 14. SDL reads wired Xbox 360 controllers and guitars through it.
#
# Usage: installer/macos/build_libusb.sh   prints the folder with lib/libusb-1.0.dylib and COPYING. Built once, in
#   out/libusb-<version>-macos<minimum>; the source comes from libusb's own release, checked against its SHA-256.
set -euo pipefail
ROOT=${0:A:h:h:h}
VERSION=1.0.30
SHA256=fea36f34f9156400209595e300840767ab1a385ede1dc7ee893015aea9c6dbaf
MINIMUM=$(sed -n '/LSMinimumSystemVersion/{n;s/.*<string>\(.*\)<\/string>.*/\1/p;}' $ROOT/installer/macos/Info.plist.in)
PREFIX=$ROOT/out/libusb-$VERSION-macos$MINIMUM
if [[ ! -f $PREFIX/lib/libusb-1.0.dylib || ! -f $PREFIX/COPYING ]]; then
  WORK=$(mktemp -d)
  trap 'rm -rf $WORK' EXIT
  curl -fsSL -o $WORK/libusb.tar.bz2 \
    https://github.com/libusb/libusb/releases/download/v$VERSION/libusb-$VERSION.tar.bz2
  echo "$SHA256  $WORK/libusb.tar.bz2" | shasum -a 256 -c - >&2
  tar -xjf $WORK/libusb.tar.bz2 -C $WORK
  cd $WORK/libusb-$VERSION
  export MACOSX_DEPLOYMENT_TARGET=$MINIMUM
  FLAGS="-O2 -arch arm64 -mmacosx-version-min=$MINIMUM"
  ./configure --prefix=$PREFIX --disable-static --disable-dependency-tracking --host=aarch64-apple-darwin \
    CC=/usr/bin/clang CFLAGS="$FLAGS" LDFLAGS="-arch arm64 -mmacosx-version-min=$MINIMUM" > $WORK/build.log 2>&1 &&
    make -j4 >> $WORK/build.log 2>&1 && make install >> $WORK/build.log 2>&1 || { tail -30 $WORK/build.log >&2; exit 1; }
  # Loaded by its name through the executable's folder.
  install_name_tool -id @rpath/libusb-1.0.dylib $PREFIX/lib/libusb-1.0.0.dylib
  codesign --force --sign - $PREFIX/lib/libusb-1.0.0.dylib 2>/dev/null
  cp COPYING $PREFIX/COPYING
fi
echo $PREFIX
