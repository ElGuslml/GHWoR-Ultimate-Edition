// font_fallback.h.

#include "font_fallback.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

#include <algorithm>
#include <cstring>

namespace ghwor::font_fallback {

namespace {

struct Range {
  uint16_t first;
  uint16_t last;
};

// Unicode blocks missing from GH:WoR's native Latin-1 fontgrid_lyric_a1 atlas.
constexpr Range kFallbackRanges[] = {
    {0x0100, 0x017F},  // Latin Extended-A (Polish, Czech, Turkish, etc.)
    {0x0370, 0x03FF},  // Greek and Coptic
    {0x0400, 0x04FF},  // Cyrillic (Russian, Ukrainian, Serbian, Bulgarian, etc.)
};

}  // namespace

FallbackAtlas BuildArialFallbackAtlas(int pixel_height, int atlas_width) {
  FallbackAtlas atlas;
#ifdef _WIN32
  if (pixel_height <= 0 || atlas_width < 256) return atlas;

  HDC dc = CreateCompatibleDC(nullptr);
  if (!dc) return atlas;

  HFONT font = CreateFontW(
      -pixel_height, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_TT_PRECIS,
      CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Arial");
  if (!font) {
    DeleteDC(dc);
    return atlas;
  }
  HGDIOBJ prev_font = SelectObject(dc, font);

  TEXTMETRICW tm{};
  GetTextMetricsW(dc, &tm);
  const int row_h = std::max(pixel_height + 4, int(tm.tmHeight) + 4);
  const int pad = 2;

  // Estimate atlas height across all fallback codepoints.
  int pen_x = pad;
  int pen_y = pad;
  struct PendingGlyph {
    uint16_t cp;
    int x, y, w, h;
    GLYPHMETRICS gm;
    std::vector<uint8_t> gray;
  };
  std::vector<PendingGlyph> pending;
  pending.reserve(512);

  MAT2 identity{};
  identity.eM11.value = 1;
  identity.eM22.value = 1;

  for (const Range& r : kFallbackRanges) {
    for (uint32_t cp = r.first; cp <= r.last; ++cp) {
      GLYPHMETRICS gm{};
      const DWORD bytes = GetGlyphOutlineW(dc, UINT(cp), GGO_GRAY8_BITMAP, &gm, 0, nullptr, &identity);
      if (bytes == GDI_ERROR) continue;

      const int gw = int(gm.gmBlackBoxX);
      const int gh = int(gm.gmBlackBoxY);
      std::vector<uint8_t> gray;
      if (bytes > 0 && gw > 0 && gh > 0) {
        gray.resize(bytes);
        if (GetGlyphOutlineW(dc, UINT(cp), GGO_GRAY8_BITMAP, &gm, bytes, gray.data(), &identity) == GDI_ERROR) {
          continue;
        }
      }
      if (pen_x + gw + pad > atlas_width) {
        pen_x = pad;
        pen_y += row_h;
      }
      pending.push_back({uint16_t(cp), pen_x, pen_y, gw, gh, gm, std::move(gray)});
      pen_x += gw + pad;
    }
  }

  SelectObject(dc, prev_font);
  DeleteObject(font);
  DeleteDC(dc);

  if (pending.empty()) return atlas;

  // Round atlas height up to next power of two for GPU compatibility.
  int atlas_h = 64;
  const int needed_h = pen_y + row_h + pad;
  while (atlas_h < needed_h) atlas_h <<= 1;

  atlas.width = atlas_width;
  atlas.height = atlas_h;
  atlas.rgba.assign(size_t(atlas_width) * size_t(atlas_h) * 4u, 0);

  for (const PendingGlyph& pg : pending) {
    if (!pg.gray.empty() && pg.w > 0 && pg.h > 0) {
      const int pitch = (pg.w + 3) & ~3;  // GGO_GRAY8_BITMAP rows are 4-byte aligned
      for (int y = 0; y < pg.h; ++y) {
        for (int x = 0; x < pg.w; ++x) {
          const uint8_t level = pg.gray[size_t(y) * size_t(pitch) + size_t(x)];  // 0..64
          const uint8_t alpha = uint8_t(std::min(255, int(level) * 255 / 64));
          const size_t dst = (size_t(pg.y + y) * size_t(atlas_width) + size_t(pg.x + x)) * 4u;
          atlas.rgba[dst + 0] = 255;
          atlas.rgba[dst + 1] = 255;
          atlas.rgba[dst + 2] = 255;
          atlas.rgba[dst + 3] = alpha;
        }
      }
    }
    GlyphMetric m;
    m.codepoint = pg.cp;
    m.u0 = float(pg.x) / float(atlas_width);
    m.v0 = float(pg.y) / float(atlas_h);
    m.u1 = float(pg.x + pg.w) / float(atlas_width);
    m.v1 = float(pg.y + pg.h) / float(atlas_h);
    m.width = float(pg.w);
    m.height = float(pg.h);
    m.bearing_x = float(pg.gm.gmptGlyphOrigin.x);
    m.bearing_y = float(pg.gm.gmptGlyphOrigin.y);
    m.advance_x = float(pg.gm.gmCellIncX);
    atlas.glyphs.emplace(pg.cp, m);
  }
#endif
  return atlas;
}

const GlyphMetric* LookupFallbackGlyph(const FallbackAtlas& atlas, uint16_t codepoint) {
  const auto it = atlas.glyphs.find(codepoint);
  return it != atlas.glyphs.end() ? &it->second : nullptr;
}

}  // namespace ghwor::font_fallback
