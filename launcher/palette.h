// This game's palette, from Gustavo's mockup (local_docs/launcher_design): every color the launcher draws, by name (ui.h,
// the pages). Each game has its own, like game.h; the names are the same in every game. The mockup is GH5's with an
// orange accent: its neutrals, panels, header, footer and Donate are GH5's exactly.

#pragma once

#include "ui/color.h"

namespace ui::col {

inline constexpr ImU32 kBackground = Hex(0x060202);
inline constexpr ImU32 kCard = Hex(0x17171A);
inline constexpr ImU32 kCardRaised = Hex(0x1D1D21);
inline constexpr ImU32 kChip = Hex(0x222227);
inline constexpr ImU32 kField = Hex(0x222227);
inline constexpr ImU32 kFieldBorder = Hex(0x2E2E35);
inline constexpr ImU32 kTrack = Hex(0x2A2A30);
inline constexpr ImU32 kOutline = Hex(0x2E2E35);
inline constexpr ImU32 kDashed = Hex(0x3A3A42);
inline constexpr ImU32 kGlyph = Hex(0x1D1D21);
inline constexpr ImU32 kText = Hex(0xF4EEE8);
inline constexpr ImU32 kTextSoft = Hex(0xC9C9D0);
inline constexpr ImU32 kTextMuted = Hex(0xA9A9B2);
inline constexpr ImU32 kLabel = Hex(0x93939C);
inline constexpr ImU32 kTextDim = Hex(0x80808A);
inline constexpr ImU32 kAccent = Hex(0xF26B3A);
inline constexpr ImU32 kAccentLight = Hex(0xFFA066);
inline constexpr ImU32 kOnAccent = Hex(0x1A0703);
inline constexpr ImU32 kGlyphOnAccent = kOnAccent;  // a button's disc inside an accent button (RecompLauncher 3.2)
inline constexpr ImU32 kAccentTint = Hex(0x301B11);     // the accent at 0.14 over kBackground
inline constexpr ImU32 kDonate = Hex(0xEF5B4C);
inline constexpr ImU32 kOnDonate = Hex(0x1F0605);
inline constexpr ImU32 kDonateIcon = kOnDonate;      // Donate's heart (RecompLauncher 3.2)
inline constexpr ImU32 kSuccess = Hex(0x5BC489);
inline constexpr ImU32 kSuccessTint = Hex(0x1B3A2A);
inline constexpr ImU32 kError = Hex(0xF07B6B);
inline constexpr ImU32 kErrorTint = Hex(0x3A1F1C);
inline constexpr ImU32 kGlyphA = Hex(0x5BC489);
inline constexpr ImU32 kGlyphB = Hex(0xF07B6B);
inline constexpr ImU32 kGlyphX = Hex(0x6AA6F2);
inline constexpr ImU32 kGlyphY = Hex(0xE8C547);

// The colors of a single place each.
inline constexpr ImU32 kNoticeTint = Hex(0x17281F);        // a success notice's background (the Play page)
inline constexpr ImU32 kScrollbarActive = Hex(0x4A4A54);   // a scrollbar's thumb while dragged


// The shell of launcher 3.0 (Gustavo's 2026-10-28 mockup): the header and the footer over the art, the panels and their
// chips over it, the controller's keys in the hints.
// The header and the footer: blue 13, not the mockup's 12. Over this art's brown glow 12 gives exactly #0D0B0C, which
// something outside the launcher turns black on Gustavo's PC (the header had a black patch over the emblem's top; see
// kGhostFill and local_docs/10-launcher-design.md).
inline constexpr ImU32 kHeader = Hex(0x0A0A0D, 224);         // rgba(10, 10, 12, 0.88)
inline constexpr ImU32 kFooter = Hex(0x0A0A0D, 240);         // rgba(10, 10, 12, 0.94)
inline constexpr ImU32 kHairline = Hex(0xFFFFFF, 20);        // their borders, the panels' (0.08)
inline constexpr ImU32 kPanel = Hex(0x121215, 237);          // a card over the art (rgba(18, 18, 21, 0.93))
inline constexpr ImU32 kPanelChip = Hex(0xFFFFFF, 26);       // a chip in it (0.10)
inline constexpr ImU32 kPanelTrack = Hex(0xFFFFFF, 31);      // a bar's track in it (0.12)
inline constexpr ImU32 kBumper = Hex(0xFFFFFF, 31);          // the header's LB and RB (0.12)
inline constexpr ImU32 kOnBumper = Hex(0xC9C9D0);
inline constexpr ImU32 kTabText = Hex(0xA9A9B2);
inline constexpr ImU32 kTabActive = Hex(0xFFFFFF);
inline constexpr ImU32 kFocus = Hex(0xFFFFFF);               // the focus outline, 3 dp, 4 dp out
inline constexpr ImU32 kDim = Hex(0x0A0908);                 // over the art under a page (0.55 or 0.9; the mockup's)
inline constexpr ImU32 kHintBumper = Hex(0xFFFFFF, 36);      // the hints' LB RB and arrows (0.14)
inline constexpr ImU32 kOnHintBumper = Hex(0xE6E6EA);
inline constexpr ImU32 kOnGlyphA = Hex(0x06210F);
inline constexpr ImU32 kOnGlyphB = Hex(0x2A0B06);
inline constexpr ImU32 kOnGlyphX = Hex(0x061A33);
inline constexpr ImU32 kOnGlyphY = Hex(0x2A2205);
// A dark button over the art (0.7). Blue 13, not the mockup's 12, as GH5: on Gustavo's PC something outside the launcher
// turns exactly #0D0B0C black (GH5Recomp's local_docs/11-launcher-design.md).
inline constexpr ImU32 kGhostFill = Hex(0x0A0A0D, 179);
inline constexpr ImU32 kGhostBorder = Hex(0xFFFFFF, 46);     // its border (0.18)

// GXNova's screens (Gustavo's redesign, local_docs/gxnova_launcher_design): the panels over the background, dark with the
// game's own tint.
inline constexpr ImU32 kGlass = Hex(0x0E0605, 158);          // the header's pills (0.62)
inline constexpr ImU32 kGlassCard = Hex(0x100706, 204);      // the cards (0.8)
inline constexpr ImU32 kGlassPanel = Hex(0x100706, 209);     // the panels over the blurred background (0.82)
inline constexpr ImU32 kGlassDark = Hex(0x060202, 102);      // an outlined button (0.4)
inline constexpr ImU32 kVeil = Hex(0x060202, 184);           // under a dialog (0.72)
inline constexpr ImU32 kAvatar = Hex(0x1C0E0B);

// Every corner's radius is the mockup's times this (ui.cpp): 1, the launcher's own corners.
inline constexpr float kRoundness = 1.0f;

}  // namespace ui::col
