# 🧩 Making mods

GHWoR: Ultimate Edition is open source, and made to be modded. Here are the ways in, from the simplest.

> ⚖️ **Share your own work only:** charts, pictures, settings, tools. Never share files of Guitar Hero: Warriors of
> Rock or of the other Guitar Hero games, or links to them. And credit the people whose work you build on.

## 🖼️ Highway pictures

The easiest mod: any PNG, JPEG, BMP or TGA picture in the highway folder (`userdata\Highways` by default) shows up in
the launcher's highway gallery. A tall picture (1:2, like 512x1024) fits the highway best. Share them as image files.

## 🎨 Custom textures

Any game texture can be replaced (with NativeXRenderer, the default renderer):
1. Put an image (`.png`, `.jpg`, `.dds`, `.bmp` or `.tga`) in the `textures` folder next to the game.
2. Name it after the texture's hash: 16 hexadecimal digits, then anything. The note highway's is `38E266C86DB5FC0C`,
   for example `38E266C86DB5FC0C my highway.png`.
3. To find other textures, add `native_x_renderer_texture_log = true` to `ghwor.toml` (the log lists each texture's
   hash as it loads), or `native_x_renderer_texture_dump = true` (each texture saved as a DDS file in `texture_dump`).
4. To see your changes with the game open, add `native_x_renderer_texture_reload = true`: an image you save again shows
   up in about a second.

To share them, make a mod pack with a `textures` folder (below). For many or large images, DDS files (BC1, BC3 or BC7,
with mips) load faster and take much less video memory than PNG.

## 📦 Mod packs

A mod pack replaces any of the game's files without changing them: the game reads the pack's files in their place.
Players add a pack in **Customize → Packs** (a `.zip` or a folder, also dropped on the launcher's window), and switch it
on or off there.

A pack is a folder with:
- `mod.toml`: its name and identity, for example

  ```toml
  format = 1
  id = "my-pack"
  name = "My pack"
  version = "1"
  author = "You"
  description = "What it changes, in a line."
  title_id = "41560883"
  ```

- `files\<path>`: whole files, at the game data's own path (for example `files\data\compressed\PAK\qb.pak.xen`);
- and/or `patches\<path>.delta`: patches that turn the player's own file into yours, so your pack ships only what you
  changed, never the game's files;
- and/or `textures\`: images named after the textures they replace, as above. A pack can have only this.

The full format (names in other languages, how patches are prepared, limits) is in
[the technical note](../technical/mods.md#mod-packs-launcher-3360).

## 🔧 Changing the game itself

The game's code is open: fixes and new features are welcome as pull requests. Start with
[CONTRIBUTING.md](../../CONTRIBUTING.md) and [building and developing](../technical/development.md).

## 💬 Share it

Show what you made on [Discord](https://discord.gg/XQtM5TmNs8)!
