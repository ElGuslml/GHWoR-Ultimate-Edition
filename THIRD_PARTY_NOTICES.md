# Third-party notices

GHWoRRecomp's own code is under the GNU GPL version 3 (see `LICENSE` and `ADDITIONAL-TERMS.md`). The executables built from this
repository also contain the following software, each under its own license. Full license texts are in the
`thirdparty/rexglue-sdk` submodule at the paths given below; binary releases ship them in a `licenses/`
folder.

## NativeXRenderer

The renderer, [NativeXRenderer](https://github.com/ElGuslml/NativeXRenderer) (`native_x_renderer/`, a submodule),
is GPL 3.0 with additional terms. It brings DiligentCore (Apache 2.0), SPIRV-Cross (Apache 2.0), volk (MIT), NVIDIA DLSS and NGX (NVIDIA RTX
SDKs License; `nvngx_dlss.dll` is shipped only when the game offers a DLSS mode), SMAA (MIT-style), AMD FidelityFX
FSR 1 and CAS and NVIDIA Image Scaling (MIT), and the AMD FidelityFX API (MIT; `amd_fidelityfx_vk.dll` is shipped
only when the game offers AMD FSR 3.1). Their notices:
[`native_x_renderer/THIRD_PARTY_NOTICES.md`](https://github.com/ElGuslml/NativeXRenderer/blob/main/THIRD_PARTY_NOTICES.md).

NVIDIA and DLSS are trademarks or registered trademarks of NVIDIA Corporation in the U.S. and other countries.

## Steamworks API

`steam_api64.dll` (the Steamworks API, Copyright Valve Corporation) is shipped beside `rexsteam.exe`, the SDK's helper
for online play through Steam (`online_steam`, off by default), and loaded only then. It is redistributed under the
Steamworks SDK Access Agreement; it is not built from this repository (Valve's Steamworks SDK). Steam and the Steam
logo are trademarks and/or registered trademarks of Valve Corporation in the U.S. and/or other countries.

## Microsoft GameInput

The SDK and the launcher are built with GameInput's public header (`thirdparty/rexglue-sdk/thirdparty/gameinput`, from
Microsoft's NuGet package Microsoft.GameInput 3.5.283; Copyright Microsoft Corporation, MIT License, in the header
itself). `GameInputRedist.msi`, Microsoft GameInput's redistributable from the same package, is shipped beside the
launcher, which offers it to a PC without GameInput (Xbox One guitars are read through it); it is Microsoft's, under
its license terms (`licenses/Microsoft-GameInput-Redistributable.txt`), and is not built from this repository.

## GH Warriors of Rock Launcher

The launcher (the RecompLauncher submodule, `recomp_launcher/`, and this game's `launcher/`) uses SDL 3, Dear ImGui,
toml++ and stb_image's zlib decoder from the SDK (below), and JSON for Modern C++ from the SDK's inja
(https://github.com/nlohmann/json, Copyright 2013-2023 Niels Lohmann, MIT;
`thirdparty/rexglue-sdk/thirdparty/inja/third_party/include/nlohmann/LICENSE.MIT`) to read GitHub's answer about
updates. It also contains:
- **Oswald** (`recomp_launcher/fonts/Oswald-*.ttf`, embedded in `GH Warriors of Rock Launcher.exe`: the titles):
  https://github.com/googlefonts/OswaldFont, Copyright 2016 The Oswald Project Authors, SIL Open Font License 1.1
  (`recomp_launcher/fonts/OFL-Oswald.txt`). Static instances (weights 500, 600, 700) of Google Fonts' variable font.
- **Source Sans 3** (`recomp_launcher/fonts/SourceSans3-*.ttf`, embedded likewise: the text):
  https://github.com/adobe-fonts/source-sans, Copyright 2010-2020 Adobe, with Reserved Font Name 'Source', SIL Open
  Font License 1.1 (`recomp_launcher/fonts/OFL-SourceSans3.txt`). Adobe's own TTF files of release 3.052R, unmodified.
- **Unbounded**, **Manrope** and **JetBrains Mono** (`recomp_launcher/fonts/Unbounded-*.ttf`, `Manrope-*.ttf`, `JetBrainsMono-*.ttf`,
  embedded in the launcher, `gxnova.dll`): https://github.com/googlefonts/unbounded, Copyright 2022 The Unbounded Project
  Authors; https://github.com/googlefonts/manrope, Copyright 2018 The Manrope Project Authors;
  https://github.com/JetBrains/JetBrainsMono, Copyright 2020 The JetBrains Mono Project Authors. SIL Open Font License
  1.1 (`recomp_launcher/fonts/OFL-Unbounded.txt`, `OFL-Manrope.txt`, `OFL-JetBrainsMono.txt`). Static instances of Google Fonts'
  variable fonts, made with fontTools' instancer.
- **nanosvg** (`recomp_launcher/thirdparty/nanosvg/`): https://github.com/memononen/nanosvg, Copyright (c) 2013-14
  Mikko Mononen, zlib license (`recomp_launcher/thirdparty/nanosvg/LICENSE.txt`). It draws the launcher's icons and
  art.
- **meshoptimizer** (`recomp_launcher/thirdparty/meshoptimizer/`, version 1.3's simplifier):
  https://github.com/zeux/meshoptimizer, MIT License. It simplifies imported custom characters to Warriors of Rock's
  size limit. Its notice:

  > MIT License
  >
  > Copyright (c) 2016-2026 Arseny Kapoulkine
  >
  > Permission is hereby granted, free of charge, to any person obtaining a copy
  > of this software and associated documentation files (the "Software"), to deal
  > in the Software without restriction, including without limitation the rights
  > to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
  > copies of the Software, and to permit persons to whom the Software is
  > furnished to do so, subject to the following conditions:
  >
  > The above copyright notice and this permission notice shall be included in all
  > copies or substantial portions of the Software.
  >
  > THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
  > IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
  > FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
  > AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
  > LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
  > OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
  > SOFTWARE.

The audio of the player's own songs is decoded, in the launcher and in `GHWoRRecomp.exe`, by:
- **stb_vorbis** (`recomp_launcher/thirdparty/stb/stb_vorbis.c`, v1.25): https://github.com/nothings/stb, Sean Barrett
  and contributors, public domain (The Unlicense) or MIT License, at the user's choice (its notice is at the end of the
  file).
- **dr_libs** (`recomp_launcher/thirdparty/dr_libs/`: dr_mp3, dr_wav): https://github.com/mackron/dr_libs, David Reid,
  public domain (The Unlicense) or MIT No Attribution, at the user's choice (the notice is at the end of each file).
- **libopus** 1.5.2's decoder (`recomp_launcher/thirdparty/opus/`): https://opus-codec.org, BSD 3-Clause
  (`recomp_launcher/thirdparty/opus/COPYING`). Its notice:

  > Copyright 2001-2023 Xiph.Org, Skype Limited, Octasic,
  >                     Jean-Marc Valin, Timothy B. Terriberry,
  >                     CSIRO, Gregory Maxwell, Mark Borgerding,
  >                     Erik de Castro Lopo, Mozilla, Amazon
  >
  > Redistribution and use in source and binary forms, with or without
  > modification, are permitted provided that the following conditions
  > are met:
  >
  > - Redistributions of source code must retain the above copyright
  > notice, this list of conditions and the following disclaimer.
  >
  > - Redistributions in binary form must reproduce the above copyright
  > notice, this list of conditions and the following disclaimer in the
  > documentation and/or other materials provided with the distribution.
  >
  > - Neither the name of Internet Society, IETF or IETF Trust, nor the
  > names of specific contributors, may be used to endorse or promote
  > products derived from this software without specific prior written
  > permission.
  >
  > THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
  > ``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
  > LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
  > A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER
  > OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
  > EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
  > PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
  > PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
  > LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
  > NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
  > SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

## The sounds of custom songs' lyrics

- **The CMU Pronouncing Dictionary** (`recomp_launcher/modules/guitar_hero/lip_words.bin`, in the launcher):
  https://github.com/cmusphinx/cmudict, BSD 2-Clause. The launcher reads the lyrics' words with it to move the singer's
  mouth. Its notice:

  > Copyright (C) 1993-2015 Carnegie Mellon University. All rights reserved.
  >
  > Redistribution and use in source and binary forms, with or without
  > modification, are permitted provided that the following conditions
  > are met:
  >
  > 1. Redistributions of source code must retain the above copyright
  >    notice, this list of conditions and the following disclaimer.
  >    The contents of this file are deemed to be source code.
  >
  > 2. Redistributions in binary form must reproduce the above copyright
  >    notice, this list of conditions and the following disclaimer in
  >    the documentation and/or other materials provided with the
  >    distribution.
  >
  > This work was supported in part by funding from the Defense Advanced
  > Research Projects Agency, the Office of Naval Research and the National
  > Science Foundation of the United States of America, and by member
  > companies of the Carnegie Mellon Sphinx Speech Consortium. We acknowledge
  > the contributions of many volunteers to the expansion and improvement of
  > this dictionary.
  >
  > THIS SOFTWARE IS PROVIDED BY CARNEGIE MELLON UNIVERSITY ``AS IS'' AND
  > ANY EXPRESSED OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
  > THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
  > PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL CARNEGIE MELLON UNIVERSITY
  > NOR ITS EMPLOYEES BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
  > SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
  > LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
  > DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
  > THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
  > (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
  > OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

## Optional drummer AI for custom songs

- **Spleeter 4-stem drum weights**, Copyright (c) 2019-present, Deezer SA. The pretrained weights are MIT under the
  [Spleeter paper](https://doi.org/10.21105/joss.02154). [MIT text](licenses/drum-ai/spleeter/Deezer-MIT.txt).
- **Spleeter 4stems ONNX conversion**, Copyright 2026 Brendan Fitzpatrick, with work derived from
  sherpa-onnx (Xiaomi Corporation). Apache-2.0. [Converter source](https://github.com/madewith-bestpractice/spleeter-4stems-onnx),
  [LICENSE](licenses/drum-ai/spleeter/LICENSE), and [NOTICE](licenses/drum-ai/spleeter/NOTICE).
- **ONNX Runtime with DirectML 1.24.4**, Copyright (c) Microsoft Corporation, MIT.
  [NuGet package](https://www.nuget.org/packages/Microsoft.ML.OnnxRuntime.DirectML/1.24.4),
  [LICENSE](licenses/drum-ai/onnxruntime/LICENSE), and [ThirdPartyNotices](licenses/drum-ai/onnxruntime/ThirdPartyNotices.txt).
- **DirectML 1.15.4**, Copyright (c) Microsoft Corporation. The DLL ships under the Microsoft DirectML software terms.
  [NuGet package](https://www.nuget.org/packages/Microsoft.AI.DirectML/1.15.4),
  [LICENSE.txt](licenses/drum-ai/directml/LICENSE.txt), [LICENSE-CODE.txt](licenses/drum-ai/directml/LICENSE-CODE.txt),
  and [ThirdPartyNotices](licenses/drum-ai/directml/ThirdPartyNotices.txt).

The linked notices accompany the AI-enabled distribution. The ONNX Runtime headers also carry a
[copy of the MIT license](recomp_launcher/thirdparty/onnxruntime/LICENSE) in the launcher source.

## ReXGlue SDK

- **ReXGlue SDK**: https://github.com/rexglue/rexglue-sdk, BSD 3-Clause, Copyright (c) 2026 Tom Clay.
  License: `thirdparty/rexglue-sdk/LICENSE`. This project builds the SDK from source: the `recomp` branch of
  https://github.com/ElGuslml/rexglue-sdk, the official nightly of 2026-10-02 (after v0.10.0) with this
  project's changes as commits.
- **Xenia**: https://xenia.jp, BSD 3-Clause, Copyright (c) 2022 Ben Vanik and Xenia project contributors.
  Portions of the ReXGlue SDK are derived from Xenia (same license file).

## Components of the SDK (`thirdparty/rexglue-sdk/thirdparty/`)

| Component | License | License file (under `thirdparty/rexglue-sdk/thirdparty/`) |
|---|---|---|
| FFmpeg (configured without GPL or nonfree parts) | LGPL 2.1 or later | `FFmpeg/COPYING.LGPLv2.1`, `FFmpeg/LICENSE.md` |
| libmspack | LGPL 2.1 | `libmspack/libmspack/COPYING.LIB` |
| SDL 3 | zlib | `sdl3/LICENSE.txt` |
| {fmt} | MIT | `fmt/LICENSE` |
| spdlog | MIT | `spdlog/LICENSE` |
| toml++ | MIT | `tomlplusplus/LICENSE` |
| Dear ImGui | MIT | `imgui/LICENSE.txt` |
| inja | MIT | `inja/LICENSE` |
| o1heap | MIT | `o1heap/LICENSE` |
| SIMDe | MIT | `simde/COPYING` |
| aes_128 | MIT | `aes_128/LICENSE` |
| Vulkan Memory Allocator | MIT | `vulkan-memory-allocator/LICENSE.txt` |
| CLI11 | BSD 3-Clause | `cli11/LICENSE` |
| Tracy | BSD 3-Clause | `tracy/LICENSE` |
| glslang | BSD 3-Clause and others | `glslang/LICENSE.txt` |
| xxHash | BSD 2-Clause | `xxHash/LICENSE` |
| utfcpp | Boost Software License 1.0 | `utfcpp/LICENSE` |
| Vulkan-Headers | Apache 2.0 / MIT | `vulkan-headers/LICENSE.md` |
| Vulkan-Loader | Apache 2.0 | `vulkan-loader/LICENSE.txt` |
| SPIRV-Tools | Apache 2.0 | `spirv-tools/LICENSE` |
| SPIRV-Headers | MIT-style (Khronos) | `spirv-headers/LICENSE` |
| stb_image | MIT / public domain | header in `stb/stb_image.h` |
| RenderDoc in-application API | MIT | header in `renderdoc/renderdoc_app.h` |

- **Barlow** and Barlow Condensed, the fonts of the SDK's dialogs (the achievement toast and list, the quit prompt;
  `thirdparty/rexglue-sdk/resources/fonts/`, embedded in the executable): https://github.com/jpt/barlow, Copyright
  2017 The Barlow Project Authors, SIL Open Font License 1.1 (`resources/fonts/OFL.txt` in the SDK).

Components used only for tests or other platforms (Catch2, MoltenVK) are not part of the Windows executables.

### Only in the macOS app

- **MoltenVK** (`Contents/Frameworks/libMoltenVK.dylib`, from the Vulkan SDK, unmodified): Vulkan on Metal,
  https://github.com/KhronosGroup/MoltenVK, Copyright (c) The Brenwill Workshop Ltd., Apache License 2.0.
- **Vulkan Loader** (`Contents/Frameworks/libvulkan.1.dylib`, from the Vulkan SDK, unmodified):
  https://github.com/KhronosGroup/Vulkan-Loader, Apache License 2.0.
- **libusb** 1.0.30 (`Contents/MacOS/libusb-1.0.dylib`, a library apart that can be replaced): wired Xbox 360 controllers
  and guitars, https://libusb.info, LGPL 2.1 or later. Built unmodified from its release's source by
  `installer/macos/build_libusb.sh`.

### LGPL components

FFmpeg and libmspack are statically linked into `rexruntime.dll`. As required by the LGPL, the complete
source code needed to rebuild that library is available: this repository and the ReXGlue SDK submodule at the
pinned commit of its public `recomp` branch (https://github.com/ElGuslml/rexglue-sdk). You can modify those
components and rebuild `rexruntime.dll` with the instructions in `README.md`. In the macOS app FFmpeg
is in `librexkernel.dylib` and libmspack in `librexfilesystem.dylib`.
