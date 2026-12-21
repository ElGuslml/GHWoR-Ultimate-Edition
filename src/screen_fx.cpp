// ghwor - the game's post-processing effects, each of which can be turned off.
//
// The engine's screen effects (the scripts' ScreenFX_AddFXInstance and ScreenFX_UpdateFXInstanceParams; the
// instances are made by sub_82530A08) are created once per scene and then given new parameters by the scripts. All of
// them work on the 3D scene: the note highway and the HUD are drawn after them.
//
// The composite, sub_82641110, has GH5's two passes of the shader _Uber_ScreenFX (Pass0: _motionblur1, _bloom1, _dof1,
// _tonemap1, _color1; Pass1: _motionblur1, _noise1, _vignette1 and _inkblot1, where GH5 had _visualizer1), chosen from
// a word of flags with one bit per effect type that is on (+4 of the effects manager, rebuilt from the active
// instances by sub_8252FBE0: 0x1 MotionBlur, 0x2 Bloom2, 0x4 Godray (the bloom's variant too), 0x8 DOF3, 0x10 Tonemap,
// 0x20 Bright_Sat (the color), 0x40 Noise2 (the grain), 0x80 Vignette, 0x100 the type of GH5's visualizer (no variant
// here), 0x400 InkBlotch, 0x800 AmbientOcclusion, 0x200 and 0x1000 unnamed, 0x10000 the composite's gate). GH5's
// composite read that word itself, three times; this game's tests it through sub_8252F3E8 ((flags & a global mask the
// scripts set & the bits asked) != 0) for both passes' variants and for each pass's way of drawing (taking the scene
// and replacing it, or blending over it), and the effects' own passes test it the same way (the depth of field's and
// the bloom's among them). The hook takes the bits of the effects turned off out of the word in every test: the passes
// are then the variants without them, drawn the way the remaining effects need, and the passes that test an effect's
// bit run as when none of its instances is on (its constants are still set). The word itself and the global mask are
// left alone, so an effect turned back on is applied from the next frame.
//
// GH Van Halen's ink blotches are part of this game's composite again (InkBlotch, 0x400, Pass1's _inkblot1), which GH5
// did not have; no switch for them yet (GH Van Halen's ghvanhalen_fx_ink would be kInk = 0x400 here).
//
// The game's own ambient occlusion (AmbientOcclusion, 0x800: the stage's depth at 640x360 in the split render's first
// frame, before the band is drawn) has a switch, and is left out while NativeXRenderer's own (native_x_renderer_ao)
// is on. Unlike the other effects it is applied by its own passes, not by the composite: sub_8263FEE8 (its vtable +28
// through sub_8252E810) computes it into a 640x360 RG16 target and draws one full-screen quad on the scene that reads
// it, and it never tests the flags. So taking its bit out of the flags left it on (both drawn with NativeXRenderer's,
// local_docs/179): off, its passes are skipped (REX_HOOK_RAW(sub_8263FEE8) below), 0.4-0.6 ms a frame of a MacBook
// Air M5's GPU at 2560x1440.
//
// The flags only choose the composite's variants: an effect's own passes (its vtable +28, run by sub_8252F450 for
// every instance whose type bit the scripts' global mask [0x8285904C] allows; the debug menu's engineConfig
// disablescreenfx clears a bit there) still run with its switch off, their result unused (local_docs/105).
//
// Each frame the scene's effects are copied for the render thread (sub_82530580 through each type's clone, vtable +4,
// into the frame's allocator 0x82A81CF8), and the render side reads only those copies: the hooks below change a copy's
// field for one call and put it back after it, so the scripts' values, their blends (each type's Update, vtable +8)
// and what the scripts read back are never changed (local_docs/105-dof-motion-blur.md).
//
// The depth of field (DOF3, type key dof3; its fields: +24 on, +28 strength, +32 nearblurbegin, +36 nearblurend, +40
// farblurbegin, +44 farblurend, set by SetParams sub_8252BA48 from the camera shots' DOF_*_tod_manager, the menus'
// DOF_UIblur and the pause menu's DOF_PauseMenuBlur): its passes (sub_8263A080) blur a 320x180 copy of the scene with a
// separable 7-tap blur (weights 0.25, 0.2, 0.1, 0.075; c1 = (1 / 320, 0) across, then (0, 1 / 180) down) into the
// texture the composite reads (0x8436000 in local_docs/09's trace), and the composite mixes it in by the depth:
// sub_82639ED0 sets c9 = (nearblurend, 1 / near range, farblurbegin, 1 / far range) and c10 = (strength, 0, 0, 1).
// ghwor_fx_depth_of_field_strength scales the strength, the blurred copy's share at most (the scripts' 56 settings: 1
// in half of them, 0.5-0.98 in most others, 0.9 behind the menus): the point in focus stays where the shot puts it. And
// on a screen wider than 16:9 the 3D views are widened (src/widescreen.cpp) into the same 16:9 image, so the blur's
// taps, a fixed share of that image across, covered the widening factor more of the scene across than down (1.34 times
// at 3440x1440, as in Rock Band 2): GHWoRDofBlurWidthHook divides the horizontal pass's step by the factor
// (ghwor_fx_depth_of_field_ultrawide). A strength of 0 % turns the effect off, as ghwor_fx_depth_of_field = false.
//
// The motion blur (MotionBlur, type key motionblur; on in Default_TOD_Manager and the band lobby's, so in the venues
// and the menus' 3D scenes: cameramotion 1, skinmotionblur currentpos, samples 9, spacing 5, both multipliers 1.25; the
// debug menu's "turn off motion blur" is engineConfig disablescreenfx = motionblur). Its passes (sub_8263F230) skip a
// frame whose camera moved more than 2 units or turned more than 60 degrees since the last one (a camera cut) or that
// is its first (+72, the frames since it was turned on, 0); otherwise they draw the scene's movement into a 320x180
// copy (the camera's: sub_8263DDB8; the skinned objects' alone: sub_8263D8D8), which the composite's _motionblur1
// samples along. Its fields: +24 on, +25 highresolution, +26 cameramotion, +28 samples, +32 threshold, +36 nearplane,
// +40 alpha, +44 alphaclamp, +48 spacing, +52 forwardextrusion, +56 backwardextrusion, +60 shellsize, +64
// objectmotionblurmultiplier, +68 cameramotionblurmultiplier, +72 the frames, +76 skinmotionblur. Off
// (ghwor_fx_motion_blur): its bit out of the flags, and its passes take their camera cut's way (+72 read as 0: no
// copy of the movement drawn, the previous frame's matrices still kept). ghwor_fx_motion_blur_strength scales both
// multipliers, each sample's step along the movement (0 % is the effect off). The movement is the camera's and the
// band's since the last frame the effect ran, so above 60 FPS its streaks are shorter than the console's (read from
// the code, not measured).

#include "settings.h"
#include <rex/ppc/hook.h>
#include <rex/logging/log_category.h>
#include <rex/ppc/context.h>

#include "widescreen.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <string>


namespace {

constexpr uint32_t kMotionBlur = 0x1;
constexpr uint32_t kBloom = 0x2;
constexpr uint32_t kDepthOfField = 0x8;
constexpr uint32_t kColor = 0x20;
constexpr uint32_t kGrain = 0x40;
constexpr uint32_t kVignette = 0x80;
constexpr uint32_t kAmbientOcclusion = 0x800;

// NativeXRenderer's own ambient occlusion (native_x_renderer_ao, its D178), read once: it replaces the game's, which
// is computed before the band is drawn (the stage's corners at 640x360) and would darken the stage a second time.
bool NativeAmbientOcclusion() {
  static const bool on = ghwor::SettingValue<bool>("native_x_renderer.enabled", false) &&
                         ghwor::SettingValue<std::string>("native_x_renderer.ao", std::string()) != "off" &&
                         !ghwor::SettingValue<std::string>("native_x_renderer.ao", std::string()).empty();
  return on;
}

uint32_t EffectsOff() {
  uint32_t off = 0;
  // A strength of 0 % is the effect off (GXNova's Effects: the strength rows replace the two switches).
  off |= ghwor::GetSettings().fx_motion_blur.Get() && ghwor::GetSettings().fx_motion_blur_strength.Get() > 0
             ? 0
             : kMotionBlur;
  off |= ghwor::GetSettings().fx_bloom.Get() ? 0 : kBloom;
  off |= ghwor::GetSettings().fx_depth_of_field.Get() && ghwor::GetSettings().fx_depth_of_field_strength.Get() > 0
             ? 0
             : kDepthOfField;
  off |= ghwor::GetSettings().fx_grain.Get() ? 0 : kGrain;
  off |= ghwor::GetSettings().fx_color.Get() ? 0 : kColor;
  off |= ghwor::GetSettings().fx_vignette.Get() ? 0 : kVignette;
  off |= ghwor::GetSettings().fx_ambient_occlusion.Get() && !NativeAmbientOcclusion() ? 0 : kAmbientOcclusion;
  // In GH Van Halen the color pass also toned the grain down, and without it the grain was far stronger, so the grain
  // goes with the color (the launcher's rule). Here, as in GH5, the grain is in the other pass: kept the same until it
  // is seen.
  if (off & kColor) {
    off |= kGrain;
  }
  return off;
}

}  // namespace

// [[midasm_hook]] 0x8252F428 (sub_8252F3E8, the effects' test), right after "lwz r10,4(r31)" and the global mask's
// "lwz r11,-28596(r11)" ([0x8285904C]): r10 = the effects' flags, before "and r9,r10,r11". Every test of the flags
// comes here: the composite's 14 (its variants and its ways of drawing) and 18 in 15 other render functions (the
// effects' own passes among them).
void GHWoRScreenFxFlagsHook(PPCRegister& flags) {
  const uint32_t off = EffectsOff();
  if (!off) {
    return;
  }
  static std::atomic<uint32_t> logged{0};
  if (logged.exchange(off) != off) {
    REXLOG_INFO("[screen fx] effects turned off: flags 0x{:03X} (ghwor_fx_*)", off);
  }
  flags.u32 &= ~off;
}

// [[midasm_hook]] 0x826382D0 (sub_82638158, the bloom2 effect's passes: rlwinm r9,r10,0,28,28 after "lwz r10,4(r20)"):
// r10 = the effects' flags read without sub_8252F3E8. The bloom chooses its fullscreen pass by the test (0x82638640:
// with the depth of field, one sample of the depth of field's 320x180 copy; without, four samples of a 640x360 copy
// added, not averaged), and its color matrix's scale by this raw word (1.0 with the depth of field's bit, 0.25 without,
// the four samples' average). With the depth of field turned off here the test said "no" and the word "yes": four
// samples added at scale 1.0, a bloom four times as strong, almost the whole scene above its threshold (read in the
// code, scratchpad re_wor_bloom/NOTES.md; local_docs/168 section 14). The word here loses the same bits.
void GHWoRBloomScaleFlagsHook(PPCRegister& flags) { flags.u32 &= ~EffectsOff(); }

namespace {

// DOF3's strength in its copy for the render thread (above).
constexpr uint32_t kDofStrength = 28;
// MotionBlur's fields in its copy (above): the frames since it was turned on (0: its first, skipped as a camera cut),
// and its two multipliers (the skinned objects' and the camera's).
constexpr uint32_t kMotionBlurFrames = 72;
constexpr uint32_t kObjectMotionBlurMultiplier = 64;
constexpr uint32_t kCameraMotionBlurMultiplier = 68;

float LoadFloat(const uint8_t* base, uint32_t address) {
  uint32_t bits;
  std::memcpy(&bits, base + address, 4);
  bits = __builtin_bswap32(bits);
  float value;
  std::memcpy(&value, &bits, 4);
  return value;
}

void StoreFloat(uint8_t* base, uint32_t address, float value) {
  uint32_t bits;
  std::memcpy(&bits, &value, 4);
  bits = __builtin_bswap32(bits);
  std::memcpy(base + address, &bits, 4);
}

// Words of an effect's copy changed for one call; their values put back when it returns.
class SavedWords {
 public:
  explicit SavedWords(uint8_t* base) : base_(base) {}
  ~SavedWords() {
    while (count_ > 0) {
      --count_;
      std::memcpy(base_ + saved_[count_].address, &saved_[count_].bits, 4);
    }
  }
  SavedWords(const SavedWords&) = delete;
  SavedWords& operator=(const SavedWords&) = delete;

  void ScaleFloat(uint32_t address, double scale) {
    if (Save(address)) {
      StoreFloat(base_, address, float(LoadFloat(base_, address) * scale));
    }
  }
  void SetZero(uint32_t address) {
    if (Save(address)) {
      std::memset(base_ + address, 0, 4);
    }
  }

 private:
  bool Save(uint32_t address) {
    if (count_ == saved_.size()) {
      return false;
    }
    saved_[count_].address = address;
    std::memcpy(&saved_[count_].bits, base_ + address, 4);
    ++count_;
    return true;
  }

  struct Saved {
    uint32_t address;
    uint32_t bits;  // as in guest memory (big-endian)
  };
  uint8_t* base_;
  std::array<Saved, 4> saved_{};
  size_t count_ = 0;
};

// The depth of field's strength (0-100 % in the launcher, 0 = off through EffectsOff; at most 100: the game's strengths are 0-1, the share of the
// blurred copy).
double DofStrength() {
  const int32_t percent = std::clamp(ghwor::GetSettings().fx_depth_of_field_strength.Get(), 0, 100);
  static std::atomic<int32_t> logged{-1};
  if (logged.exchange(percent) != percent) {
    REXLOG_INFO("[screen fx] depth of field at {} % of its strength (ghwor_fx_depth_of_field_strength)", percent);
  }
  return percent / 100.0;
}

}  // namespace

REX_EXTERN(__imp__sub_8263A080);
REX_EXTERN(__imp__sub_82639ED0);
REX_EXTERN(__imp__sub_8263F230);
REX_EXTERN(__imp__sub_8263FEE8);

// DOF3's passes (its vtable +28 through sub_8252BBE8; r3 = its copy for this frame): the CoC, the 320x180 copy and its
// blur. The strength is read there only on the way without the composite (the composite's gate 0x10000 off: the depth
// of field blends itself over the screen, c1.x = the strength).
REX_HOOK_RAW(sub_8263A080) {
  const double strength = DofStrength();
  if (strength == 1.0) {
    __imp__sub_8263A080(ctx, base);
    return;
  }
  SavedWords saved(base);
  saved.ScaleFloat(ctx.r3.u32 + kDofStrength, strength);
  __imp__sub_8263A080(ctx, base);
}

// DOF3's constants for the composite (its vtable +36 through sub_8252BBF0, called by sub_8252F5B8 from the composite
// sub_82641110 for each active instance; r3 = its copy): c10.x = the strength.
REX_HOOK_RAW(sub_82639ED0) {
  const double strength = DofStrength();
  if (strength == 1.0) {
    __imp__sub_82639ED0(ctx, base);
    return;
  }
  SavedWords saved(base);
  saved.ScaleFloat(ctx.r3.u32 + kDofStrength, strength);
  __imp__sub_82639ED0(ctx, base);
}

// [[midasm_hook]] 0x8263A690 (hooks/screen_fx.toml; sub_8263A080, the depth of field's passes), stfs f0,6032(r11): f0 =
// c1.x of its 7-tap blur's horizontal pass, 1 / the width of its 320x180 copy (sub_8255AE70's size of render target 17,
// read at 0x8263A67C); the vertical pass's c1 is (0, 1 / 180). On a screen wider than 16:9 the copy holds the widened
// view, so the step across is divided by the factor: the blur as wide across as down in the scene, as on the console.
void GHWoRDofBlurWidthHook(PPCRegister& f0) {
  if (!ghwor::GetSettings().fx_depth_of_field_ultrawide.Get()) {
    return;
  }
  const double factor = ghwor::AspectFactor();
  if (factor <= 1.0) {
    return;
  }
  static std::atomic<bool> logged{false};
  if (!logged.exchange(true)) {
    REXLOG_INFO("[screen fx] depth of field: its blur across narrowed by {:.4f}, the 3D views' widening "
                "(ghwor_fx_depth_of_field_ultrawide)",
                factor);
  }
  f0.f64 /= factor;
}

// MotionBlur's passes (its vtable +28 through sub_8252DF38; r3 = its copy for this frame). Off: its first frame's way,
// as at a camera cut (no movement drawn, the bit cleared for the composite, the previous frame's matrices kept). A
// strength other than 100 %: both multipliers scaled for the call.
REX_HOOK_RAW(sub_8263F230) {
  const uint32_t blur = ctx.r3.u32;
  const int32_t percent = std::clamp(ghwor::GetSettings().fx_motion_blur_strength.Get(), 0, 400);
  const bool on = ghwor::GetSettings().fx_motion_blur.Get() && percent > 0;
  static std::atomic<int32_t> logged{-1};
  const int32_t state = on ? percent : -2;
  if (logged.exchange(state) != state) {
    if (on) {
      REXLOG_INFO("[screen fx] motion blur at {} % of its length (ghwor_fx_motion_blur_strength)", percent);
    } else {
      REXLOG_INFO("[screen fx] motion blur off: its passes skipped as at a camera cut (ghwor_fx_motion_blur or a "
                  "strength of 0 %)");
    }
  }
  if (on && percent == 100) {
    __imp__sub_8263F230(ctx, base);
    return;
  }
  SavedWords saved(base);
  if (!on || percent == 0) {
    saved.SetZero(blur + kMotionBlurFrames);
  } else {
    saved.ScaleFloat(blur + kObjectMotionBlurMultiplier, percent / 100.0);
    saved.ScaleFloat(blur + kCameraMotionBlurMultiplier, percent / 100.0);
  }
  __imp__sub_8263F230(ctx, base);
}

// AmbientOcclusion's own passes (its vtable +28 through sub_8252E810, r3 = its copy for this frame): the 640x360 RG16
// occlusion and the full-screen quad that multiplies it into the scene. Off (ghwor_fx_ambient_occlusion false, or
// NativeXRenderer's own ambient occlusion on): not run, so the scene is left as drawn.
REX_HOOK_RAW(sub_8263FEE8) {
  const bool off = (EffectsOff() & kAmbientOcclusion) != 0;
  static std::atomic<int> logged{-1};
  if (logged.exchange(off ? 1 : 0) != (off ? 1 : 0)) {
    REXLOG_INFO("[screen fx] the game's ambient occlusion {}", off ? "off: its passes skipped (ghwor_fx_ambient_occlusion, "
                                                                     "or NativeXRenderer's own on)"
                                                                   : "on");
  }
  if (off) {
    return;
  }
  __imp__sub_8263FEE8(ctx, base);
}
