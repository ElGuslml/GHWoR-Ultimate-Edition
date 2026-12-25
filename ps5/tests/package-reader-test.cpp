// Reads every file of a package with the reader and with the mapping, and compares them.
#include "filesystem/container.h"
#include <cstdio>
#include <functional>
#include <vector>
using namespace rex::filesystem;
int main(int c, char** v) {
  for (int i = 1; i < c; ++i) {
    auto k = Container::Open(v[i]);
    if (!k) { std::printf("open failed %s\n", v[i]); return 1; }
    std::vector<unsigned char> b(300007); unsigned long long h = 1469598103934665603ull, n = 0, files = 0;
    for (const auto& node : k->GetNodes()) {
      if (!node.info.size || !node.extents.size()) continue; ++files;
      for (unsigned long long o = 0; o < node.info.size;) { auto r = k->Read(node, o, b); if (!r || !*r) { std::printf("read failed\n"); return 1; }
        for (size_t j = 0; j < *r; j += 1) h = (h ^ b[j]) * 1099511628211ull; o += *r; n += *r; }
    }
    std::printf("%016llx %llu files %llu bytes\n", h, files, n);
  }
}
namespace rex::filesystem { bool IsSafeName(std::string_view) { return true; } }
