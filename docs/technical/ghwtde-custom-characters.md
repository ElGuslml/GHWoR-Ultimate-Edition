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
- A character is fitted to the game's limits (1200 KB of model, 7850 KB of textures) by simplifying its triangles
  (meshoptimizer) and reducing its textures.

The result is one pack, `Mods/imported-ghwtde`. A mod that cannot be converted is left out and shows **Not compatible**
with the reason (the pack's `left_out.txt`).

## Lists

The player's lists are the setting `imported_character_lists`; each is a group in **Choose a rocker** and the Rocker
Creator, after the games. A character in none is under **GHWT:DE**. The game reads them at its start.

## Limits

- No hair or cloth physics.
- Characters with very different proportions may animate oddly, and their drumsticks may sit a little off.
- Online, a player without the character sees a random rocker.
- At most 1,024 imported looks on at once, counting every source ([the room](imported-characters-room.md)).

## Turning it off

A character's switch, **Delete** (removes the pack), the pack's switch in **Mods > Packs**, or
`imported_characters = false` (every imported character).

## Credit

The formats were learned with [KleitonMustaine's
research](https://github.com/KleitonMustaine/Guitar-Hero-WoR-Character-conversion); the code is our own.
