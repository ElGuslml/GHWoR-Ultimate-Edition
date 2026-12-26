// ghwor - the host's files opened by path and read past 2 GB, by the system's own names.

#pragma once

#include <cstdint>
#include <cstdio>
#include <filesystem>

#ifndef _WIN32
#include <sys/types.h>
#endif

namespace ghwor {

#ifdef _WIN32
inline std::FILE* OpenHostFile(const std::filesystem::path& path) { return _wfopen(path.c_str(), L"rb"); }
inline int SeekHostFile(std::FILE* file, int64_t offset, int whence) { return _fseeki64(file, offset, whence); }
inline int64_t TellHostFile(std::FILE* file) { return _ftelli64(file); }
#else
inline std::FILE* OpenHostFile(const std::filesystem::path& path) { return std::fopen(path.c_str(), "rb"); }
inline int SeekHostFile(std::FILE* file, int64_t offset, int whence) { return fseeko(file, off_t(offset), whence); }
inline int64_t TellHostFile(std::FILE* file) { return ftello(file); }
#endif

}  // namespace ghwor
