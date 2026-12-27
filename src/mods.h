// ghwor - the launcher's Mods page (src/mods.cpp).

#pragma once

#include <rex/ppc/context.h>

#include <cstdint>

namespace ghwor::mods {

// The mods' changes of the game's script data, from their cvars (src/script_globals.h); once, before the script
// interpreter's hooks first run (src/debug_menu.cpp).
void Configure();

// The highway's shape and look made again from the settings while the game runs (the in-game menu): its script
// globals put back to the console's and changed again. The highways on screen take them when they are made again
// (src/ingame_menu.cpp asks for that). False before the scripts are loaded.
bool ReapplyHighway();

// The game's cut-out of the venue under each highway on screen, there or left out as the opacity asks now. On the
// game's main thread, from a hook that takes r1 (GHWoRMainFrameHook).
void UpdateHighwayCutout(PPCRegister& r1);

// The highway's scale (ghwor_highway_scale, 1 = the console's) and the strike line's y with it (of 720): the whole
// picture shrinks or grows toward the middle of the screen's bottom edge, the console's strike line being at 655.
double HighwayScale();
double HighwayPlayline();
// Its width (ghwor_highway_width, 1 = the console's), on top of the scale: the lanes and what sits in them.
double HighwayWidth();

// src/highway_effects.cpp: the sizes of the strike line's effects at the highway's scale, in the params struct of a
// particle system the scripts create (src/note_effects.cpp's hook at Create2DParticleSystem) and of a hit's burst
// (NoteFX).
void ScaleHighwayParticles(uint8_t* base, uint32_t params);
void ScaleHitBurst(uint8_t* base, uint32_t params);

}  // namespace ghwor::mods
