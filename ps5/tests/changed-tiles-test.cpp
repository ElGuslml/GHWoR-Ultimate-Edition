// Loading only the changed 32x32 tiles of a big texture (rexglue-sdk/src/gpu/xenos/pipeline/texture/changed_tiles.h)
// against loading the whole, with the console's own load shader.
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <set>
#include <vector>

#include "gpu/xenos/pipeline/texture/changed_tiles.h"

struct Buffer {
  std::vector<uint32_t> words;
  std::array<uint32_t, 4> Load(uint32_t i) const {
    if ((uint64_t(i) + 1) * 4 > words.size()) std::printf("FAIL read out of the buffer: %u\n", i), std::exit(1);
    return {words[i * 4], words[i * 4 + 1], words[i * 4 + 2], words[i * 4 + 3]};
  }
  void Store(uint32_t i, std::array<uint32_t, 4> v) {
    if ((uint64_t(i) + 1) * 4 > words.size()) std::printf("FAIL write out of the buffer: %u\n", i), std::exit(1);
    for (int k = 0; k < 4; ++k) words[i * 4 + k] = v[k];
  }
};
#include "load-shader.h"

using namespace rex::gpu;

// rexglue-sdk/src/xenos/texture_layout.cpp
static int32_t GetTiledOffset2D(int32_t x, int32_t y, uint32_t pitch, uint32_t log2) {
  pitch = (pitch + 31) & ~31u;
  int32_t macro = ((x >> 5) + (y >> 5) * int32_t(pitch >> 5)) << (log2 + 7);
  int32_t micro = ((x & 7) + ((y & 0xE) << 2)) << log2;
  int32_t offset = macro + ((micro & ~0xF) << 1) + (micro & 0xF) + ((y & 1) << 4);
  return ((offset & ~0x1FF) << 3) + ((y & 16) << 7) + ((offset & 0x1C0) << 2) + (((((y & 8) >> 2) + (x >> 3)) & 3) << 6) +
         (offset & 0x3F);
}

// TextureCache::LoadConstants
struct LoadConstants {
  uint32_t is_tiled_3d_endian_scale, guest_offset, guest_pitch_aligned, guest_z_stride_block_rows_aligned, size_blocks[3], host_offset,
      host_pitch, height_texels;
};

constexpr uint32_t kScale = 2;
static void Dispatch(const LoadConstants& c, const Buffer& source, Buffer& dest) {
  // 8 host texels a thread, 4 threads a group along X
  const uint32_t groups_x = (c.size_blocks[0] + 31) >> 5, groups_y = (c.size_blocks[1] + 31) >> 5;
  for (uint32_t y = 0; y < groups_y * kGroupY; ++y)
    for (uint32_t x = 0; x < groups_x * kGroupX; ++x) {
      const uint32_t id[3] = {x, y, 0};
      LoadShader(reinterpret_cast<const uint32_t*>(&c), id, source, dest);
    }
}

static int failed = 0;
static void Check(bool good, const char* what) {
  std::printf("%s  %s\n", good ? "ok" : "FAIL", what);
  failed += !good;
}

int main() {
  std::mt19937 random(25);
  auto below = [&](uint32_t n) { return uint32_t(random() % n); };

  {  // The pages a resolve's rectangle names are those its texels are in.
    bool same = true;
    for (int turn = 0; turn < 60 && same; ++turn) {
      const uint32_t pitch = 32 * (1 + below(48));
      const uint32_t x0 = 8 * below(pitch / 8), y0 = 8 * below(90);
      const uint32_t x1 = x0 + 8 * (1 + below((pitch - x0) / 8)), y1 = y0 + 8 * (1 + below(60));
      std::set<uint32_t> written, named;
      for (uint32_t y = y0; y < y1; ++y)
        for (uint32_t x = x0; x < x1; ++x) written.insert(100 + (GetTiledOffset2D(x, y, pitch, 2) >> 12));
      for (uint32_t y = y0 / 32; y < (y1 + 31) / 32; ++y)
        for (uint32_t x = x0 / 32; x < (x1 + 31) / 32; ++x) named.insert(100 + y * (pitch / 32) + x);
      same = written == named;
    }
    Check(same, "the pages of a resolve's rectangle are those of its tiles");
  }
  {  // Take: every changed tile is in a rectangle, once at most, and few rectangles come.
    bool good = true, exact = true;
    std::vector<TileRect> rects;
    for (int turn = 0; turn < 4000; ++turn) {
      const uint32_t columns = 1 + below(48), pitch = columns + below(5), rows = 1 + below(48), first = 1000;
      ChangedTiles tiles(first, pitch, columns, rows);
      good = good && !tiles.Take(rects);  // nothing was loaded yet
      std::set<uint32_t> want;
      for (uint32_t n = below(turn % 7 ? 4 : 40); n; --n) {
        const uint32_t a = first - 20 + below(pitch * rows + 40), b = a + below(turn % 3 ? 6 : 200);
        tiles.MarkPages(a, b);
        for (uint32_t p = a; p <= b; ++p)
          if (p >= first && p < first + pitch * rows && (p - first) % pitch < columns) want.insert(p - first);
      }
      if (!tiles.Take(rects)) continue;  // all of it
      std::set<uint32_t> got;
      size_t area = 0;
      for (const TileRect& r : rects) {
        good = good && r.width && r.height && r.x + r.width <= columns && r.y + r.height <= rows;
        area += r.width * r.height;
        for (uint32_t y = r.y; y < r.y + r.height; ++y)
          for (uint32_t x = r.x; x < r.x + r.width; ++x) got.insert(y * pitch + x);
      }
      good = good && got.size() == area && rects.size() <= ChangedTiles::kMaxRects;
      for (uint32_t p : want) good = good && got.count(p);
      if (rects.size() > 1) exact = exact && got == want;
      good = good && tiles.Take(rects) && rects.empty();
    }
    Check(good, "every changed tile is taken once, in 64 rectangles at most, and then forgotten");
    Check(exact, "several rectangles hold no other tile");
  }
  {  // A person of the crowd, 384x768 of 1536x1536, asks for an eighth of it.
    ChangedTiles tiles(0x630B, 48, 48, 48);
    std::vector<TileRect> rects;
    tiles.Take(rects);
    tiles.MarkTiles({true, 0x630B, 48, 12, 24, 24, 48});
    Check(tiles.Take(rects) && rects == std::vector<TileRect>{{12, 24, 12, 24}}, "one person of the crowd is one rectangle, an eighth of it");
    tiles.MarkTiles({true, 0x630B, 20, 0, 0, 20, 12});  // the 640x360 picture at the same place
    uint32_t area = 0;
    Check(tiles.Take(rects), "a smaller picture in the same memory changes a part");
    for (const TileRect& r : rects) area += r.width * r.height;
    Check(area == 240, "which is as many tiles as that picture has");
    tiles.MarkTiles({true, 0x9000, 48, 0, 0, 48, 24});
    Check(tiles.Take(rects) && rects.empty(), "a write elsewhere changes nothing");
    tiles.MarkPages(0, 0x1FFFF);
    Check(!tiles.Take(rects), "a write of all memory asks for the whole");
    tiles.MarkAll();
    Check(!tiles.Take(rects), "so does a load that failed");
  }
  {  // Guitarhenge's crowd as build 59 listed it: 4 strips of a 1536x1536 picture, the 4 smaller levels drawn one from
    // another, and their memory begins inside of the base's. One image serves the versions of 0 to 4 levels.
    struct Event {
      int levels;  // -1: a resolve
      uint32_t page, pitch, x0, y0, x1, y1;
    };
    const Event frame[] = {
        {-1, 0x03DE8, 16, 0, 0, 16, 16}, {-1, 0x03CE8, 16, 0, 0, 16, 16}, {-1, 0x0630B, 8, 0, 0, 8, 8},
        {-1, 0x06473, 4, 0, 0, 4, 4}, {-1, 0x06563, 2, 0, 0, 2, 2}, {-1, 0x06563, 2, 0, 0, 2, 2},
        {-1, 0x06473, 4, 0, 0, 4, 4}, {-1, 0x06527, 4, 0, 0, 4, 4}, {-1, 0x03DE8, 16, 0, 0, 16, 16},
        {-1, 0x0632F, 48, 0, 0, 12, 48}, {0, 0, 0, 0, 0, 0, 0}, {-1, 0x0679D, 32, 0, 0, 6, 24},
        {1, 0, 0, 0, 0, 0, 0}, {-1, 0x06B94, 16, 0, 0, 3, 12}, {2, 0, 0, 0, 0, 0, 0},
        {-1, 0x06C8F, 8, 0, 0, 2, 6}, {3, 0, 0, 0, 0, 0, 0}, {-1, 0x06CCD, 4, 0, 0, 1, 3},
        {-1, 0x06323, 48, 0, 0, 12, 48}, {0, 0, 0, 0, 0, 0, 0}, {-1, 0x06797, 32, 0, 0, 6, 24},
        {1, 0, 0, 0, 0, 0, 0}, {-1, 0x06B91, 16, 0, 0, 3, 12}, {2, 0, 0, 0, 0, 0, 0},
        {-1, 0x06C8E, 8, 0, 0, 2, 6}, {3, 0, 0, 0, 0, 0, 0}, {-1, 0x06CCC, 4, 0, 0, 2, 3},
        {-1, 0x06317, 48, 0, 0, 12, 48}, {0, 0, 0, 0, 0, 0, 0}, {-1, 0x06791, 32, 0, 0, 6, 24},
        {1, 0, 0, 0, 0, 0, 0}, {-1, 0x06B8E, 16, 0, 0, 3, 12}, {2, 0, 0, 0, 0, 0, 0},
        {-1, 0x06C8C, 8, 0, 0, 2, 6}, {3, 0, 0, 0, 0, 0, 0}, {-1, 0x06CCB, 4, 0, 0, 2, 3},
        {-1, 0x0630B, 48, 0, 0, 12, 48}, {0, 0, 0, 0, 0, 0, 0}, {-1, 0x0678B, 32, 0, 0, 6, 24},
        {1, 0, 0, 0, 0, 0, 0}, {-1, 0x06B8B, 16, 0, 0, 3, 12}, {2, 0, 0, 0, 0, 0, 0},
        {-1, 0x06C8B, 8, 0, 0, 2, 6}, {3, 0, 0, 0, 0, 0, 0}, {-1, 0x06CCB, 4, 0, 0, 1, 3},
        {4, 0, 0, 0, 0, 0, 0}, {-1, 0x06DCE, 40, 0, 0, 40, 23}, {-1, 0x07166, 20, 0, 0, 20, 12},
        {-1, 0x07256, 10, 0, 0, 10, 6}, {-1, 0x0630B, 20, 0, 0, 20, 12}, {-1, 0x0630B, 20, 0, 0, 20, 12},
        {-1, 0x00000, 0, 0, 0, 0, 0}, {-1, 0x06A36, 40, 0, 0, 40, 23}, {-1, 0x0583B, 40, 0, 0, 40, 23},
    };
    struct Level {
      uint32_t page, pitch, size;
    };
    const Level levels[] = {{0x630B, 48, 48}, {0x678B, 32, 24}, {0x6B8B, 16, 12}, {0x6C8B, 8, 6}, {0x6CCB, 4, 3}};
    std::vector<ChangedTiles> marks;
    std::vector<std::vector<uint32_t>> image;
    for (const Level& l : levels) marks.emplace_back(l.page, l.pitch, l.size, l.size), image.emplace_back(l.size * l.size);
    std::vector<uint32_t> memory(0x20000);
    uint32_t version = 0, loads = 0, loaded = 0, loaded_whole = 0;
    bool same = true, base_outdated = true, mips_outdated = true;
    std::vector<TileRect> rects;
    for (int turn = 0; turn < 3; ++turn) {
      loads = loaded = loaded_whole = 0;
      for (const Event& e : frame) {
        if (e.levels < 0) {
          const ResolvedTiles r{true, e.page, e.pitch, e.x0, e.y0, e.x1, e.y1};
          for (ChangedTiles& m : marks) m.MarkTiles(r);
          ++version;
          for (uint32_t y = e.y0; y < e.y1; ++y)
            for (uint32_t x = e.x0; x < e.x1; ++x) memory[e.page + y * e.pitch + x] = version;
          // the watches see the whole range of pages
          const uint32_t first = e.page + e.y0 * e.pitch + e.x0, last = e.page + (e.y1 - 1) * e.pitch + e.x1 - 1;
          base_outdated |= first < 0x630B + 0x900 && last >= 0x630B;
          mips_outdated |= first < 0x6CCB + 12 && last >= 0x678B;
          continue;
        }
        for (int l = 0; l < 5; ++l) {
          const Level& at = levels[l];
          if (l <= e.levels) loaded_whole += at.size * at.size;
          if (!(l ? mips_outdated : base_outdated)) continue;
          if (!marks[l].Take(rects)) rects.assign(1, marks[l].whole());
          for (const TileRect& r : rects)
            for (uint32_t y = r.y; y < r.y + r.height; ++y)
              for (uint32_t x = r.x; x < r.x + r.width; ++x, ++loaded) image[l][y * at.size + x] = memory[at.page + y * at.pitch + x];
        }
        base_outdated = mips_outdated = false;
        ++loads;
        for (int l = 0; l <= e.levels; ++l)
          for (uint32_t y = 0; y < levels[l].size; ++y)
            for (uint32_t x = 0; x < levels[l].size; ++x)
              same = same && image[l][y * levels[l].size + x] == memory[levels[l].page + y * levels[l].pitch + x];
      }
    }
    std::printf("      the crowd's picture: %u loads, %u tiles instead of %u\n", loads, loaded, loaded_whole);
    Check(same, "the crowd's picture: each version of the shared image holds what the memory holds");
    Check(loads == 17 && loaded * 4 < loaded_whole, "and its loads are less than a quarter of the whole ones");
  }
  // Images: after any row of writes the image loaded in parts is the one loaded whole.
  for (const auto& [width, height, pitch] : {std::array<uint32_t, 3>{256, 192, 256}, {192, 256, 320}, {1536, 1536, 1536}}) {
    const bool big = width == 1536;
    const uint32_t pitch_tiles = pitch / 32, pages = pitch_tiles * (height / 32), host_pitch = width * kScale;
    Buffer source{std::vector<uint32_t>(size_t(pages) * 1024 * kScale * kScale)}, scratch{std::vector<uint32_t>(size_t(host_pitch) * height * kScale)};
    for (uint32_t& word : source.words) word = random();
    std::vector<uint32_t> image(scratch.words.size());
    LoadConstants whole{1u | kScale << 4 | kScale << 7, 0, pitch_tiles * 32, 0, {width * kScale, height * kScale, 1}, 0, host_pitch * 4, height};
    whole.guest_pitch_aligned = pitch;
    Dispatch(whole, source, scratch);
    image = scratch.words;
    if (!big) {  // the shader reads what the tiled address names
      bool right = true;
      for (uint32_t y = 0; y < height; ++y)
        for (uint32_t x = 0; x < width; x += 4)
          for (uint32_t sy = 0; sy < kScale; ++sy) {
            // 16 bytes of the guest's are kScale x kScale times 16 bytes: which order they have is the shader's own affair
            std::multiset<uint32_t> a, b;
            const uint32_t at = GetTiledOffset2D(x, y, pitch, 2) / 4 * kScale * kScale;
            for (uint32_t k = 0; k < 4 * kScale * kScale; ++k) a.insert(source.words[at + k]);
            for (uint32_t k = 0; k < 4 * kScale * kScale; ++k) b.insert(image[(y * kScale + k / (4 * kScale)) * host_pitch + x * kScale + k % (4 * kScale)]);
            right = right && a == b;
          }
      Check(right, "the whole load reads each 4 texels from their tiled address");
    }
    ChangedTiles tiles(500, pitch_tiles, width / 32, height / 32);
    std::vector<TileRect> rects;
    tiles.Take(rects);
    bool same = true, less = false;
    for (int turn = 0; turn < (big ? 6 : 60) && same; ++turn) {
      for (uint32_t n = 1 + below(3); n; --n) {  // resolves, of this pitch or of another picture's
        const uint32_t p = below(2) ? pitch_tiles : 1 + below(pitch_tiles);
        ResolvedTiles r{true, 500 + (below(3) ? 0 : below(pages)), p, below(p), below(height / 32), 0, 0};
        r.x1 = r.x0 + 1 + below(p - r.x0), r.y1 = r.y0 + 1 + below(height / 32 - r.y0);
        for (uint32_t y = r.y0; y < r.y1; ++y)
          for (uint32_t x = r.x0; x < r.x1; ++x) {
            const uint32_t page = r.first_page - 500 + y * p + x;
            if (page < pages)
              for (uint32_t k = 0; k < 1024 * kScale * kScale; ++k) source.words[size_t(page) * 1024 * kScale * kScale + k] = random();
          }
        tiles.MarkTiles(r);
      }
      std::fill(scratch.words.begin(), scratch.words.end(), 0xDEADBEEF);
      if (tiles.Take(rects)) {  // as VulkanTextureCache::LoadHostTextureDataFromResidentMemory does
        uint32_t loaded = 0;
        for (const TileRect& rect : rects) {
          LoadConstants part = whole;
          part.guest_offset += (rect.y * (whole.guest_pitch_aligned / 32) + rect.x) * 4096 * kScale * kScale;
          part.host_offset += rect.y * 32 * kScale * whole.host_pitch + rect.x * 32 * kScale * 4;
          part.size_blocks[0] = rect.width * 32 * kScale, part.size_blocks[1] = rect.height * 32 * kScale;
          part.height_texels = rect.height * 32;
          Dispatch(part, source, scratch);
          loaded += rect.width * rect.height;
        }
        for (const TileRect& rect : rects)
          for (uint32_t y = rect.y * 32 * kScale; y < (rect.y + rect.height) * 32 * kScale; ++y)
            for (uint32_t x = rect.x * 32 * kScale; x < (rect.x + rect.width) * 32 * kScale; ++x)
              image[size_t(y) * host_pitch + x] = scratch.words[size_t(y) * host_pitch + x];
        less = less || loaded < tiles.tile_count();
      } else {
        Dispatch(whole, source, scratch);
        image = scratch.words;
      }
      Dispatch(whole, source, scratch);
      same = image == scratch.words;
    }
    char what[120];
    std::snprintf(what, sizeof what, "%ux%u, pitch %u: the image loaded in parts is the one loaded whole", width, height, pitch);
    Check(same && less, what);
  }
  std::puts(failed ? "FAILED" : "all checks passed");
  return failed != 0;
}
