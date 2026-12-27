# GHWT:DE custom characters

Characters made by the community for Guitar Hero World Tour: Definitive Edition, played in Warriors of Rock. The
launcher converts them from the player's own folder of mods (**Custom > Characters**); nothing of any mod or game ships.

## What a mod needs

An unpacked folder with its `character.ini` (`Name=`, `Mesh=`), its `.skin` and `.tex`, and its `.ske` when it has its
own skeleton. Folders may be nested; the launcher remembers the chosen one.

## What the import does

- Several meshes become one body, in the layout of Warriors of Rock's characters; translucent hair is drawn last.
- Pictures (DDS or PNG) become Xbox 360 textures.
- The mod's skeleton is kept (or the game's stock one); a T-pose is brought to the game's A-pose.
- The size its mod gives it (`Scale=`, which GHWT:DE adds to 1: `-0.5` is half) goes in the definitions as `scale=`. The
  game puts it in the character's appearance as `Model_Scale`, which its own `create_band_member` applies. From 0.1 to
  4; `ScaleX`, `ScaleY` and `ScaleZ` are not read. Characters imported before this have to be imported again, and
  **Custom > Characters** says so.
- That size is the body's only. The game's own scale takes the whole model, and the instrument is a part of it: a SpongeBob
  at half size, 1 m wide, played a kit of half size and still looked like a giant. `src/character_size.cpp` puts the size in
  each pose instead: the drum kit, the sticks, the guitar and the microphone stay as the game has them; the microphone's
  stand follows the body.
- Heels and platforms (`DiffAnim=`): one of the six animations World Tour has for them, written as `diff_anim=` by its
  name here (`HighPlat` is `Plat`). Without one, `none`: up to 2.2.0 a character had the heels of the one it is based on
  (Pandora's, for some).
- A character is fitted to the game's limits (1200 KB of model, 7850 KB of textures) by simplifying its triangles
  (meshoptimizer) and reducing its textures.

The result is one pack, `Mods/imported-ghwtde`. A mod that cannot be converted is left out and shows **Not compatible**
with the reason (the pack's `left_out.txt`).

## Lists

The player's lists are the setting `imported_character_lists`; each is a group in **Choose a rocker** and the Rocker
Creator, after the games. A character in none is under **GHWT:DE**. The game reads them at its start.

## Limits

- No hair or cloth physics.
- On a very wide body (SpongeBob's) part of the guitar is inside it.
- Characters with very different proportions may animate oddly, and their drumsticks may sit a little off.
- Online, a player without the character sees a random rocker.
- At most 1,024 imported looks on at once, counting every source ([the room](imported-characters-room.md)).

## Turning it off

A character's switch, **Delete** (removes the pack), the pack's switch in **Mods > Packs**, or
`imported_characters = false` (every imported character).

## Credit

The formats were learned with [KleitonMustaine's
research](https://github.com/KleitonMustaine/Guitar-Hero-WoR-Character-conversion); the code is our own. The characters'
size is aleximberdata's idea ([#53](https://github.com/ElGuslml/GHWoR-Ultimate-Edition/issues/53)), who found where the
game takes it.
