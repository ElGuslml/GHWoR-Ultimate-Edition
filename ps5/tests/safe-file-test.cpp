// src/safe_file.h with every call that can fail made to fail, and the title stopped between any two steps.
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>

#include "safe_file.h"

namespace fs = std::filesystem;
namespace safe = ghwor::safe_file;

int g_failed = 0;
void Check(bool ok, const char* what) {
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
  g_failed += !ok;
}
int g_rename = 0, g_fail_rename = 0;
struct Stopped {};

int main() {
  const fs::path folder = fs::temp_directory_path() / ("safe-file-test-" + std::to_string(::getpid()));
  const fs::path file = folder / "deep" / "scores.txt";
  const std::string old(5000, 'o'), fresh(9000, 'n');
  const auto start = [&] {
    fs::remove_all(folder);
    safe::calls = {};
    g_rename = 0;
    return safe::Replace(file, old, true).empty();
  };
  const auto only_old = [&] { return safe::Read(file) == old && !fs::exists(safe::With(file, ".new")); };

  Check(start() && safe::Read(file) == old, "the first file, in a folder not there yet");
  Check(safe::Replace(file, fresh, true).empty() && safe::Read(file) == fresh, "a new one takes its place");
  fs::remove(file);
  Check(safe::Read(file) == old, "and the one before is kept");
  Check(start() && safe::Replace(file, "", false).empty() && safe::Read(file) == "", "an empty text is a text");

  for (const bool keep : {false, true}) {
    start();
    safe::calls.write = [](const void* p, size_t, size_t n, std::FILE* f) { errno = ENOSPC; return std::fwrite(p, 1, n / 2, f); };
    Check(!safe::Replace(file, fresh, keep).empty() && only_old(), "the drive is full: the old one stays");
    start();
    safe::calls.sync = [](std::FILE*) { errno = EIO; return -1; };
    Check(!safe::Replace(file, fresh, keep).empty() && only_old(), "the drive does not take it: the old one stays");
    start();
    safe::calls.close = [](std::FILE* f) { std::fclose(f); errno = EIO; return -1; };
    Check(!safe::Replace(file, fresh, keep).empty() && only_old(), "closing fails: the old one stays");
    for (int which = 1; which <= 1 + keep; ++which) {
      start();
      g_rename = 0, g_fail_rename = which;
      safe::calls.rename = [](const fs::path& from, const fs::path& to, std::error_code& ec) {
        if (++g_rename == g_fail_rename) ec = std::make_error_code(std::errc::io_error);
        else fs::rename(from, to, ec);
      };
      Check(!safe::Replace(file, fresh, keep).empty() && only_old() && fs::exists(file), "a rename fails: the old one stays");
      // The power goes before that rename.
      start();
      g_rename = 0;
      safe::calls.rename = [](const fs::path& from, const fs::path& to, std::error_code& ec) {
        if (++g_rename == g_fail_rename) throw Stopped{};
        fs::rename(from, to, ec);
      };
      try {
        (void)safe::Replace(file, fresh, keep);
      } catch (const Stopped&) {
      }
      Check(safe::Read(file) == old, "the power goes before a rename: the old one is read");
      safe::calls = {};
      Check(safe::Replace(file, fresh, keep).empty() && safe::Read(file) == fresh, "and the next save works");
    }
  }
  fs::remove_all(folder);
  std::printf("%d failed\n", g_failed);
  return g_failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
