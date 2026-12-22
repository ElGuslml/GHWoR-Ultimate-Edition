// Force-included into RecompLauncher's audio reader (a submodule, left as it is), which opens files with the Windows
// C runtime's functions. It opens only for reading; a path here is already a narrow string.
#pragma once
#ifdef __cplusplus
#include <cstdio>
#define _wfopen(path, mode) std::fopen((path), "rb")
#define _fseeki64 fseeko
#define _ftelli64 ftello
#endif
