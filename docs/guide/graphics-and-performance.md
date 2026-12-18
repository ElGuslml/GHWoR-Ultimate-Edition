# 🖥️ Graphics and performance

The game is drawn by your graphics card at your screen's resolution. The defaults suit most PCs; here is what each
choice does.

## 📺 Display (**Settings → Display**)

- **Monitor**, **Display mode** (borderless, fullscreen or window) and **resolution**.
- **Image format:** fill a wide or ultrawide screen (16:9, 21:9 and wider), or keep 16:9. The highway, the HUD and the
  menus keep their shape either way.
- **Frame rate:** 60 FPS as on the console, or 72 up to 240 FPS (experimental), and more with V-Sync off. Songs keep
  their speed and stay in sync at any rate.
- **V-Sync:** on by default, no tearing. Leave it on with a G-Sync or FreeSync monitor too. Pick a frame rate your
  monitor shows evenly (80 on a 160 Hz monitor, not 90).
- **Venue at the full frame rate:** the game draws the stage at half your frame rate, as on the console. This draws it
  every frame: smoother, but about twice the work for the stage.

## 🎨 Graphics (**Settings → Graphics**)

- **Renderer:** NativeXRenderer (the default, recommended) or Xenos (closer to the console's hardware, without the
  extra features below; useful to tell whether a problem comes from the renderer).
- **Upscaling:** draw at a lower resolution and enlarge it. NVIDIA DLSS (RTX cards) and AMD FSR 3.1 rebuild the image
  from several frames; AMD FSR 1 and NVIDIA NIS work on any card. You can also lower the resolution of the 3D stage only,
  keeping the highway and the HUD sharp.
- **Antialiasing:** SMAA (the default), FXAA, or NVIDIA DLAA.
- **Shadow quality:** shadows at up to four times the console's resolution.
- **Ambient occlusion:** soft shadows in corners and where the band touches the stage (Low to Ultra).
- **Texture detail** and **sharpness**.

## ✨ Effects (**Settings → Effects**)

Bloom, color correction, film grain, vignette, depth of field and motion blur, each with its own switch or strength.
All on by default, as on the console.

## 🐢 Tips for slower PCs

1. Keep the frame rate at **60** and **Venue at the full frame rate** off.
2. Turn **Ambient occlusion** off or to Low, and **Shadow quality** to the console's.
3. Use **upscaling** (FSR 1, NIS, or DLSS / FSR 3.1 if your card supports them), or lower the 3D stage's resolution.
4. Turn off the screen effects you don't miss (depth of field and bloom cost the most).

**Next:** [online play](online.md) · [troubleshooting](troubleshooting.md)
