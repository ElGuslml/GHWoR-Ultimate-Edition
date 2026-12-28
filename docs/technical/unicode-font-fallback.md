# Unicode Font Fallback (`arial.ttf` Auxiliary Atlas)

## Problem
*Guitar Hero: Warriors of Rock* renders all in-game lyrics, song titles, and UI text using pre-baked Xbox 360 bitmap font atlases (`fontgrid_lyric_a1.fnt.xen` + `.img.xen`) that only contain **Latin-1 / Western European** codepoints. Custom songs in **Cyrillic** (Russian, Ukrainian, Serbian), **Greek**, or **Latin Extended-A** (Polish, Czech, Turkish) fall back to the missing-glyph slot (`-` or blank).

## Design (`src/font_fallback.h`, `src/font_fallback.cpp`)
1. **Zero External Dependencies (Windows GDI `GetGlyphOutlineW`):**
   - At startup, `ghwor::font_fallback::BuildArialFallbackAtlas()` rasterizes missing Unicode blocks (`U+0100..U+017F`, `U+0370..U+03FF`, `U+0400..U+04FF`) from the system `Arial` bold font into a power-of-two RGBA8 atlas (`1024 × H`, white RGB with 65-level antialiased alpha).
   - Stores normalized UV rects and typographic metrics (`bearing_x`, `bearing_y`, `advance_x`) in `FallbackAtlas::glyphs`.
2. **Runtime Lookup & Renderer Integration:**
   - When `CFont` / lyric rendering encounters a UTF-16 codepoint absent from `fontgrid_lyric_a1`, `LookupFallbackGlyph()` returns the pre-rasterized `Arial` glyph metrics and UV coordinates on the auxiliary texture page, leaving all native Latin-1 glyphs 100% untouched.
3. **100% BYO-Assets Compliant:**
   - Uses the user's OS `Arial` font at runtime; zero copyrighted font binaries are bundled in the repository.
