#!/bin/zsh
# Packages the macOS build as GHWoRRecomp.app and a zip for players (Gustavo's choices, 2026-12-09: the game files in
# assets/ beside the .app, the name GHWoRRecomp.app, an ad-hoc signature and a zip):
#
#   out/release/macos/GHWoRRecomp/GHWoRRecomp.app   the game, its libraries, the Vulkan loader and MoltenVK
#   out/release/macos/GHWoRRecomp/assets/          where the player copies the disc's files (README.txt inside)
#   out/release/macos/GHWoRRecomp/README.txt       installer/macos/README.txt
#   out/release/GHWoRRecomp-v<version>-macos-arm64.zip, and its .sha256
#
# Usage: installer/macos/make_app.sh   (after cmake --build --preset mac-arm64-release)
#   BUILD=<build folder>       default out/build/mac-arm64-release
#   VULKAN_SDK_MACOS=<folder>  the Vulkan SDK's macOS folder (lib/, share/vulkan/icd.d/), default $VULKAN_SDK, else
#                              ~/VulkanSDK/<newest>/macOS
set -euo pipefail
ROOT=${0:A:h:h:h}
BUILD=${BUILD:-$ROOT/out/build/mac-arm64-release}
VERSION=$(sed -n 's/^#define RECOMP_VERSION_STR "\(.*\)"/\1/p' $ROOT/res/version.h)
if [[ -z ${VULKAN_SDK_MACOS:-} ]]; then
  if [[ -n ${VULKAN_SDK:-} && -d $VULKAN_SDK/lib ]]; then
    VULKAN_SDK_MACOS=$VULKAN_SDK
  else
    VULKAN_SDK_MACOS=$(ls -d $HOME/VulkanSDK/*/macOS | sort -V | tail -1)
  fi
fi
[[ -x $BUILD/GHWoRRecomp ]] || { echo "make_app.sh: no $BUILD/GHWoRRecomp (build the mac-arm64-release preset)" >&2; exit 1; }
[[ -f $VULKAN_SDK_MACOS/lib/libMoltenVK.dylib ]] || { echo "make_app.sh: no MoltenVK in $VULKAN_SDK_MACOS" >&2; exit 1; }

OUT=$ROOT/out/release/macos
STAGE=$OUT/GHWoRRecomp
APP=$STAGE/GHWoRRecomp.app
C=$APP/Contents
rm -rf $STAGE
mkdir -p $C/MacOS $C/Frameworks $C/Resources/vulkan/share/vulkan/icd.d $STAGE/assets

# The game and the SDK's libraries (its modules are loaded from the executable's folder; @executable_path is in the
# executable's rpaths).
cp $BUILD/GHWoRRecomp $C/MacOS/
for lib in $BUILD/*.dylib; do
  cp -L $lib $C/MacOS/ && chmod u+w $C/MacOS/${lib:t}
done
# The pipeline list (docs/compiling-shaders.md): a resource (NativeXRenderer looks in Contents/Resources in an .app;
# codesign takes nothing but code in Contents/MacOS). The game prepares it at its first start (src/startup.cpp).
LIST=$ROOT/tools/pipelines/41560883.pipelines.list
if [[ -f $LIST ]]; then
  cp $LIST $C/Resources/
else
  echo "make_app.sh: no pipeline list ($LIST): the game compiles at its draws" >&2
fi

# The controller mappings (res/gamecontrollerdb.txt; GHWoRRecomp issue #19): a resource too. The SDK reads them beside
# the executable today, so in the .app they are not read yet (to do: the SDK looking in Contents/Resources).
cp $ROOT/res/gamecontrollerdb.txt $C/Resources/

# The Vulkan loader (found by NativeXRenderer in Contents/Frameworks) and MoltenVK with its manifest (D-next-8: the
# library chooses it in Resources/vulkan/share/vulkan/icd.d; the path is from the manifest's folder).
cp -L $VULKAN_SDK_MACOS/lib/libvulkan.1.dylib $C/Frameworks/
cp -L $VULKAN_SDK_MACOS/lib/libMoltenVK.dylib $C/Frameworks/
python3 - $VULKAN_SDK_MACOS/share/vulkan/icd.d/MoltenVK_icd.json $C/Resources/vulkan/share/vulkan/icd.d/MoltenVK_icd.json <<'EOF'
import json, sys
manifest = json.load(open(sys.argv[1]))
manifest["ICD"]["library_path"] = "../../../../../Frameworks/libMoltenVK.dylib"
json.dump(manifest, open(sys.argv[2], "w"), indent=4)
EOF

# No rpath of the machine that built it (the SDK's libraries keep their build folder's).
for binary in $C/MacOS/GHWoRRecomp $C/MacOS/*.dylib $C/Frameworks/*.dylib; do
  for rpath in $(otool -l $binary | awk '/LC_RPATH/{getline; getline; print $2}'); do
    [[ $rpath == @* ]] || install_name_tool -delete_rpath $rpath $binary 2>/dev/null
  done
done

sed "s/{VERSION}/$VERSION/g" $ROOT/installer/macos/Info.plist.in > $C/Info.plist
printf 'APPL????' > $C/PkgInfo
cp $ROOT/res/icon.icns $C/Resources/icon.icns
sed "s/{VERSION}/$VERSION/g" $ROOT/installer/macos/README.txt > $STAGE/README.txt
printf 'Copy the files of your Guitar Hero: Warriors of Rock disc here, so that this folder holds default.xex.\n' \
  > $STAGE/assets/README.txt

# An ad-hoc signature (no Developer ID): every library, then the app. Players open it once through System Settings >
# Privacy & Security (README.txt).
for binary in $C/MacOS/*.dylib $C/Frameworks/*.dylib; do
  codesign --force --sign - --timestamp=none $binary
done
codesign --force --sign - --timestamp=none $APP
codesign --verify --strict --deep $APP

ZIP=$ROOT/out/release/GHWoRRecomp-v$VERSION-macos-arm64.zip
rm -f $ZIP $ZIP.sha256
(cd $OUT && ditto -c -k --sequesterRsrc --keepParent GHWoRRecomp $ZIP)
(cd ${ZIP:h} && shasum -a 256 ${ZIP:t} > ${ZIP:t}.sha256)
echo "$APP"
echo "$ZIP ($(du -h $ZIP | cut -f1)), SHA256 $(cut -d' ' -f1 $ZIP.sha256)"
