// The load shaders that write into an image (rexglue-sdk/tools/texture-load-to-image.py) against the console's own ones
// that write into a buffer, which is then copied: every texel must be the same, whole and in parts.
#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>

inline uint32_t Bits(float f) { return std::bit_cast<uint32_t>(f); }
inline float Float(uint32_t u) { return std::bit_cast<float>(u); }

struct Buffer {
  std::vector<uint32_t> words;
  std::array<uint32_t, 4> Load(uint32_t i) const {
    if ((uint64_t(i) + 1) * 4 > words.size()) return {};  // robust buffer access
    return {words[i * 4], words[i * 4 + 1], words[i * 4 + 2], words[i * 4 + 3]};
  }
  void Store(uint32_t i, std::array<uint32_t, 4> v) {
    if ((uint64_t(i) + 1) * 4 > words.size()) std::printf("FAIL write out of the buffer: %u\n", i), std::exit(1);
    for (int k = 0; k < 4; ++k) words[i * 4 + k] = v[k];
  }
};
struct Image {
  uint32_t width, height;
  std::vector<uint32_t> texels;
  void Write(uint32_t x, uint32_t y, uint32_t v) {
    if (x < width && y < height) texels[size_t(y) * width + x] = v;  // Vulkan drops a write outside
  }
};
#include "shaders.h"

struct LoadConstants {  // TextureCache::LoadConstants
  uint32_t is_tiled_3d_endian_scale, guest_offset, guest_pitch_aligned, guest_z_stride_block_rows_aligned, size_blocks[3], host_offset,
      host_pitch, height_texels;
};

template <class Shader, class Dest>
static void Dispatch(Shader shader, const LoadConstants& c, const Buffer& source, Dest& dest) {
  const uint32_t groups_x = (c.size_blocks[0] + 31) >> 5, groups_y = (c.size_blocks[1] + 31) >> 5;
  for (uint32_t y = 0; y < groups_y * 32; ++y)
    for (uint32_t x = 0; x < groups_x * 4; ++x) {
      const uint32_t id[3] = {x, y, 0};
      shader(reinterpret_cast<const uint32_t*>(&c), id, source, dest);
    }
}

int main() {
  std::mt19937 random(61);
  const auto below = [&](uint32_t n) { return uint32_t(random() % n); };
  int failed = 0;
  const auto compare = [&](const char* name, auto old_way, auto new_way) {
    uint64_t texels = 0, different = 0, missed = 0;
    uint32_t parts = 0;
    for (int turn = 0; turn < 40; ++turn) {
      const uint32_t scale = 1 + below(3);
      const uint32_t width = turn == 0 ? 1280 : turn == 1 ? 1536 : 1 + below(300), height = turn == 0 ? 720 : turn == 1 ? 384 : 1 + below(200);
      const uint32_t pitch = ((width + 31) & ~31u) + 32 * below(3), rows = (height + 31) & ~31u;
      const uint32_t w = width * scale, h = height * scale;
      Buffer source;
      source.words.resize(size_t(pitch) * rows * scale * scale);
      for (uint32_t& word : source.words) word = random();
      LoadConstants c = {1 | below(4) << 2 | scale << 4 | scale << 7, 0, pitch, rows, {w, h, 1}, 0, 0, height};
      LoadConstants direct = c;
      const uint32_t host_pitch = (w + 31) & ~31u;
      c.host_pitch = host_pitch * 4, direct.host_pitch = 65536;
      Buffer scratch;
      scratch.words.assign(size_t(host_pitch) * ((h + 31) & ~31u), 0xDEADBEEF);
      Image image{w, h, std::vector<uint32_t>(size_t(w) * h, 0xDEADBEEF)};
      if (turn % 2) {  // in parts of whole tiles, as the loader does
        const uint32_t tile = 32 * scale, columns = w / tile, lines = h / tile;
        for (int n = 0; n < 6 && columns && lines; ++n, ++parts) {
          const uint32_t x = below(columns), y = below(lines), tw = 1 + below(columns - x), th = 1 + below(lines - y);
          const auto part = [&](LoadConstants p) {
            p.guest_offset += (y * (pitch / 32) + x) * 4096 * scale * scale;
            p.host_offset += y * tile * p.host_pitch + x * tile * 4;
            p.size_blocks[0] = tw * tile, p.size_blocks[1] = th * tile, p.height_texels = th * 32;
            return p;
          };
          Dispatch(old_way, part(c), source, scratch);
          Dispatch(new_way, part(direct), source, image);
        }
      } else {
        Dispatch(old_way, c, source, scratch);
        Dispatch(new_way, direct, source, image);
      }
      for (uint32_t y = 0; y < h; ++y)
        for (uint32_t x = 0; x < w; ++x) {
          const uint32_t a = scratch.words[size_t(y) * host_pitch + x], b = image.texels[size_t(y) * w + x];
          ++texels, different += a != b, missed += turn % 2 == 0 && b == 0xDEADBEEF;
        }
    }
    const bool good = !different && missed < 3 && parts > 50;
    std::printf("%s  %s: %llu texels, %llu differ, %llu not written, %u parts\n", good ? "ok" : "FAIL", name, (unsigned long long)texels,
                (unsigned long long)different, (unsigned long long)missed, parts);
    failed += !good;
  };
  compare("32 bits", Color, ColorImage);
  compare("depth, unorm", DepthUnorm, DepthUnormImage);
  compare("depth, float", DepthFloat, DepthFloatImage);
  std::puts(failed ? "FAILED" : "all checks passed");
  return failed != 0;
}
