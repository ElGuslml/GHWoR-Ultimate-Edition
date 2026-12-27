// ghwor - Unicode font fallback (docs/technical/unicode-font-fallback.md).
//
// GH:WoR's pre-baked bitmap font atlases (fontgrid_lyric_a1.fnt.xen) only contain Latin-1 glyphs.
// This module rasterizes missing Unicode blocks (Cyrillic U+0400..U+04FF, Greek U+0370..U+03FF,
// Latin Extended-A U+0100..U+017F) from the system Arial font into an auxiliary RGBA8 glyph atlas
// at startup so custom songs in non-Latin scripts render cleanly instead of missing-glyph bars.

#pragma once

#include <cstdint>
#include <unordered_map>
#include <vector>

namespace ghwor::font_fallback {

struct GlyphMetric {
  uint16_t codepoint = 0;
  float u0 = 0.0f;
  float v0 = 0.0f;
  float u1 = 0.0f;
  float v1 = 0.0f;
  float width = 0.0f;
  float height = 0.0f;
  float bearing_x = 0.0f;
  float bearing_y = 0.0f;
  float advance_x = 0.0f;
};

struct FallbackAtlas {
  int width = 0;
  int height = 0;
  std::vector<uint8_t> rgba;
  std::unordered_map<uint16_t, GlyphMetric> glyphs;
};

// Build the auxiliary Arial Unicode glyph atlas (Cyrillic, Greek, Latin Extended-A).
// Safe to call once at startup; returns an empty atlas if GDI/Arial is unavailable.
FallbackAtlas BuildArialFallbackAtlas(int pixel_height = 40, int atlas_width = 1024);

// Return the cached fallback glyph metric for a UTF-16 codepoint, or nullptr if not in the fallback atlas.
const GlyphMetric* LookupFallbackGlyph(const FallbackAtlas& atlas, uint16_t codepoint);

}  // namespace ghwor::font_fallback
