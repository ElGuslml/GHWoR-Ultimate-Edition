// The Windows C runtime's file functions, for clonehero_songs.cpp and RecompLauncher's audio reader (a submodule, left
// as it is: this is force-included there). It opens only for reading; a path here is already a narrow string.
#pragma once
#ifdef __cplusplus
#include <cstdio>
#define _wfopen(path, mode) std::fopen((path), "rb")
#define _fseeki64 fseeko
#define _ftelli64 ftello
#endif
