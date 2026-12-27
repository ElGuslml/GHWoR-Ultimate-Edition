// Replaces a small file of the player's (scores, playlists, choices) without ever leaving half of it: the new text goes
// next to it, on the drive, and only then takes its place. Any error on the way leaves the old file as it was.
#pragma once

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>

#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

namespace ghwor::safe_file {

/** The calls that can fail, for ps5/tests/safe-file-test.cpp to make them. */
struct Calls {
  size_t (*write)(const void*, size_t, size_t, std::FILE*) = [](const void* p, size_t s, size_t n, std::FILE* f) {
    return std::fwrite(p, s, n, f);
  };
  int (*sync)(std::FILE*) = [](std::FILE* f) {
#ifdef _WIN32
    return std::fflush(f) != 0 ? -1 : _commit(_fileno(f));
#else
    return std::fflush(f) != 0 ? -1 : ::fsync(::fileno(f));
#endif
  };
  int (*close)(std::FILE*) = [](std::FILE* f) { return std::fclose(f); };
  void (*rename)(const std::filesystem::path&, const std::filesystem::path&, std::error_code&) =
      [](const std::filesystem::path& from, const std::filesystem::path& to, std::error_code& ec) {
        std::filesystem::rename(from, to, ec);
      };
};
inline Calls calls;

inline std::filesystem::path With(std::filesystem::path path, const char* end) {
  path += end;
  return path;
}

/** The file before the last Replace that kept it. */
inline std::filesystem::path Previous(const std::filesystem::path& path) { return With(path, ".bak"); }

/** What went wrong, empty when the file now holds `text`. `keep_previous`: the old file becomes Previous(path). Between
 *  the two renames there is only that one, so such a file must be read with Read. */
[[nodiscard]] inline std::string Replace(const std::filesystem::path& path, std::string_view text, bool keep_previous) {
  const auto why = [] { return std::string(errno ? std::strerror(errno) : "not written in full"); };
  const std::filesystem::path temporary = With(path, ".new");
  std::error_code ec;
  std::filesystem::create_directories(path.parent_path(), ec);
  errno = 0;
#ifdef _WIN32
  std::FILE* const file = _wfopen(temporary.c_str(), L"wb");
#else
  std::FILE* const file = std::fopen(temporary.c_str(), "wb");
#endif
  if (!file) {
    return why();
  }
  std::string error;
  if (calls.write(text.data(), 1, text.size(), file) != text.size() || calls.sync(file) != 0) {
    error = why();
  }
  if (calls.close(file) != 0 && error.empty()) {
    error = why();
  }
  // What the drive says it has, once the file is closed.
  if (error.empty() && (std::filesystem::file_size(temporary, ec) != text.size() || ec)) {
    error = "its size is wrong";
  }
  const bool had = std::filesystem::exists(path, ec);
  bool moved = false;
  if (error.empty() && keep_previous && had) {
    calls.rename(path, Previous(path), ec);
    if (ec) {
      error = ec.message();
    }
    moved = !ec;
  }
  if (error.empty()) {
    calls.rename(temporary, path, ec);
    if (ec) {
      error = ec.message();
      if (moved) {
        calls.rename(Previous(path), path, ec);
      }
    }
  }
  if (!error.empty()) {
    std::filesystem::remove(temporary, ec);
  }
  return error;
}

/** The file's text, or the previous one's when it is gone (the power went between the two renames). */
inline std::optional<std::string> Read(const std::filesystem::path& path) {
  for (const std::filesystem::path& from : {path, Previous(path)}) {
    if (std::ifstream in(from, std::ios::binary); in) {
      return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
  }
  return std::nullopt;
}

}  // namespace ghwor::safe_file
