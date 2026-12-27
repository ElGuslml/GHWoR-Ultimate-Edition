#!/bin/zsh
# Packages the macOS build as GHWoRRecomp.app and a zip for players (Gustavo's choices, 2026-12-09: the game files in
# assets/ beside the .app, the name GHWoRRecomp.app, an ad-hoc signature and a zip):
#
#   out/release/macos/GHWoRRecomp/GHWoRRecomp.app   the game, its libraries, the Vulkan loader and MoltenVK
#   out/release/macos/GHWoRRecomp/assets/          where the player copies the disc's files (README.txt inside)
#   out/release/macos/GHWoRRecomp/README.txt       installer/macos/README.txt
#   out/release/macos/GHWoRRecomp/recomplauncher.json   the repository's, with the choices a Mac has
#   out/release/macos/GHWoRRecomp/LICENSE.txt, ADDITIONAL-TERMS.md, THIRD_PARTY_NOTICES.md, licenses/   as the
#                                                  Windows packages
#   out/release/GHWoRRecomp-v<version>-macos-arm64.zip (that folder's contents), and its .sha256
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

LIBUSB=$($ROOT/installer/macos/build_libusb.sh)   # built for this .app's oldest macOS; the build's is Homebrew's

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
cp -fL $LIBUSB/lib/libusb-1.0.dylib $C/MacOS/
# The pipeline list (docs/compiling-shaders.md): a resource (NativeXRenderer looks in Contents/Resources in an .app;
# codesign takes nothing but code in Contents/MacOS). The game prepares it at its first start (src/startup.cpp).
LIST=$ROOT/tools/pipelines/41560883.pipelines.list
if [[ -f $LIST ]]; then
  cp $LIST $C/Resources/
else
  echo "make_app.sh: no pipeline list ($LIST): the game compiles at its draws" >&2
fi

# The controller mappings (res/gamecontrollerdb.txt; GHWoRRecomp issue #19): a resource too, read when the player has no
# file of the same name beside the .app.
cp $ROOT/res/gamecontrollerdb.txt $C/Resources/

# The Vulkan loader (found by NativeXRenderer in Contents/Frameworks) and MoltenVK with its manifest (D-mac-3: the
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

# RecompLauncher's file, beside the .app (docs/technical/recomplauncher.md). It has no choices per system: the ones that
# do nothing on a Mac (DLAA, DLSS and FSR 3.1) are taken out, and a setting not written yet means the Mac's default.
python3 - $ROOT/recomplauncher.json $STAGE/recomplauncher.json <<'EOF'
import json, sys
data = json.load(open(sys.argv[1], encoding="utf-8"))
settings = {setting["id"]: setting for setting in data["settings"]}
aa = settings["antialiasing"]
aa["choices"] = [c for c in aa["choices"] if c["label"] in ("Off", "FXAA", "SMAA")]
aa["help"] = "SMAA smooths the edges best; FXAA costs less."
assert len(aa["choices"]) == 3
settings["resolution"]["help"] = "What the game draws at. 720p is the console's own."
window = settings["window"]
window["help"] = "Exclusive, the Mac's default, draws at your screen's own pixels. Fullscreen lets you switch apps quickly. Windowed: its size is chosen in GXNova Launcher."
window["defaults"]["fullscreen_exclusive"] = "true"
del data["system"]["notes"], data["system"]["windows"]
json.dump(data, open(sys.argv[2], "w", encoding="utf-8"), indent=2, ensure_ascii=False)
EOF

# The licenses, as recomp-tools' Package-Release.ps1 puts them in the Windows packages, and those of what only this one
# has (MoltenVK, the Vulkan loader, libusb). A file that is missing stops the packaging.
cp $ROOT/LICENSE $STAGE/LICENSE.txt
cp $ROOT/ADDITIONAL-TERMS.md $ROOT/THIRD_PARTY_NOTICES.md $STAGE/
mkdir -p $STAGE/licenses
SDK=$ROOT/thirdparty/rexglue-sdk
NXR=$ROOT/native_x_renderer
typeset -A LICENSES=(
  ReXGlue-SDK-and-Xenia.txt             $SDK/LICENSE
  FFmpeg-LGPL-2.1.txt                   $SDK/thirdparty/FFmpeg/COPYING.LGPLv2.1
  FFmpeg-LICENSE.md                     $SDK/thirdparty/FFmpeg/LICENSE.md
  libmspack-LGPL-2.1.txt                $SDK/thirdparty/libmspack/libmspack/COPYING.LIB
  libusb-LGPL-2.1.txt                   $LIBUSB/COPYING
  SDL3.txt                              $SDK/thirdparty/sdl3/LICENSE.txt
  spdlog.txt                            $SDK/thirdparty/spdlog/LICENSE
  tomlplusplus.txt                      $SDK/thirdparty/tomlplusplus/LICENSE
  Dear-ImGui.txt                        $SDK/thirdparty/imgui/LICENSE.txt
  inja.txt                              $SDK/thirdparty/inja/LICENSE
  nlohmann-json.txt                     $SDK/thirdparty/inja/third_party/include/nlohmann/LICENSE.MIT
  SIMDe.txt                             $SDK/thirdparty/simde/COPYING
  excrypt.txt                           $SDK/thirdparty/excrypt/LICENSE
  Vulkan-Memory-Allocator.txt           $SDK/thirdparty/VulkanMemoryAllocator/LICENSE.txt
  CLI11.txt                             $SDK/thirdparty/cli11/LICENSE
  Tracy.txt                             $SDK/thirdparty/tracy/LICENSE
  glslang.txt                           $SDK/thirdparty/glslang/LICENSE.txt
  xxHash.txt                            $SDK/thirdparty/xxHash/LICENSE
  Vulkan-Headers.md                     $SDK/thirdparty/Vulkan-Headers/LICENSE.md
  Barlow-fonts.txt                      $SDK/resources/fonts/OFL.txt
  GHWoRRecomp-MIT-up-to-2.1.0.txt       $ROOT/licenses/MIT-up-to-2.1.0.txt
  NativeXRenderer.txt                   $NXR/LICENSE
  NativeXRenderer-ADDITIONAL-TERMS.md   $NXR/ADDITIONAL-TERMS.md
  GXNova-Launcher-ADDITIONAL-TERMS.md   $ROOT/recomp_launcher/ADDITIONAL-TERMS.md
  NativeXRenderer-THIRD_PARTY_NOTICES.md $NXR/THIRD_PARTY_NOTICES.md
  DiligentCore.txt                      $NXR/thirdparty/diligent-core/License.txt
  SPIRV-Cross.txt                       $NXR/thirdparty/diligent-core/ThirdParty/SPIRV-Cross/LICENSE
  volk.md                               $NXR/thirdparty/diligent-core/ThirdParty/volk/LICENSE.md
  SMAA.txt                              $NXR/thirdparty/smaa/LICENSE.txt
  XeGTAO.txt                            $NXR/thirdparty/xegtao/LICENSE
  nanosvg.txt                           $ROOT/recomp_launcher/thirdparty/nanosvg/LICENSE.txt
  meshoptimizer.md                      $ROOT/recomp_launcher/thirdparty/meshoptimizer/LICENSE.md
  opus.txt                              $ROOT/recomp_launcher/thirdparty/opus/COPYING
)
for font in $ROOT/recomp_launcher/fonts/OFL-*.txt; do LICENSES[Launcher-${font:t}]=$font; done
# The SDK's own list of the libraries without a license file in their folder; GameInput and dxc are Windows' only.
for file in $SDK/docs/licenses/**/*(.); do
  [[ $file == */(gameinput|dxc)/* ]] || LICENSES[${${file#$SDK/docs/licenses/}//\//-}]=$file
done
for name file in ${(kv)LICENSES}; do cp $file $STAGE/licenses/$name; done

# Nothing of the builder's own: this machine's paths, logs, settings, saves.
for binary in $C/MacOS/* $C/Frameworks/*.dylib; do
  [[ $(strings -a $binary) != *$HOME/* ]] || { echo "make_app.sh: ${binary:t} names a folder of this machine" >&2; exit 1; }
done
[[ -z $(find $STAGE -name '*.log' -o -name '*.toml' -o -name 'userdata' -o -name 'default.xex') ]] ||
  { echo "make_app.sh: logs, settings, saves or game files in the package" >&2; exit 1; }

# An ad-hoc signature (no Developer ID): every library, then the app. Players open it once through System Settings >
# Privacy & Security (README.txt).
for binary in $C/MacOS/*.dylib $C/Frameworks/*.dylib; do
  codesign --force --sign - --timestamp=none $binary 2>/dev/null
done
codesign --force --sign - --timestamp=none $APP 2>/dev/null
codesign --verify --strict --deep $APP

ZIP=$ROOT/out/release/GHWoRRecomp-v$VERSION-macos-arm64.zip
rm -f $ZIP $ZIP.sha256
# The .app and recomplauncher.json at the top of the zip, as RecompLauncher asks, and no __MACOSX folder of extended
# attributes beside them. The Finder extracts it into a folder with the zip's name: a later version's never has the name
# of the folder the player already has, whose saves "Replace" would delete.
(cd $STAGE && ditto -c -k --norsrc --noextattr . $ZIP)
(cd ${ZIP:h} && shasum -a 256 ${ZIP:t} > ${ZIP:t}.sha256)
echo "$APP"
echo "$ZIP ($(du -h $ZIP | cut -f1)), SHA256 $(cut -d' ' -f1 $ZIP.sha256)"
