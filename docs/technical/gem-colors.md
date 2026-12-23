# The notes' colours: profiles

**Status: the profiles played by Gustavo (2026-12-22); each player's own seen working in unattended runs, not yet played
by him.** Off by default: the game's colours.

## What it does

**Customize > Highway > Note colors** in the launcher opens the colour profiles. The list has the game's own colours,
the player's profiles, and the twelve colour sets that are on the game's disc and that it never uses (pink, pastel,
dark, outline, black, stealth, gold, platinum, diabolic, toxic waste, old glory, eggs and bacon). The game's and the
disc's are not changed: editing one makes a copy.

A profile has a colour for:
- each lane's note, its rim, and its button at rest and lit (the button follows the note until it has its own);
- the open note, with the drums' kick;
- a star phrase's edge, and the notes, sustains and highway light in Star Power;
- the flame of a hit, the same in Star Power, and the sparks.

The editor works on a draft: **Save profile** asks the name, writes the file and puts the profile in use. Saving under
another name renames it; a name that another profile has is refused. Leaving with changes not saved asks first.

One profile applies to every player, and the game reads it when it starts. With
[the players on the main menu](player-slots.md) (on by default), each player can have their own instead (below).

## The files

One `.toml` per profile, in `GemColors` in the game's user data folder. A profile is shared by copying its file there;
the launcher sees it within a second. What a file leaves out is the game's colour:

```toml
name = "My colors"
version = 1
[gems]                     # green, red, yellow, blue, orange, open: [red, green, blue], 1 = full, up to 4 = a glow
green = [1.2, 0, 1]
[rims]                     # the same names
yellow = [1, 0.2, 0.2]
[buttons]                  # a lane without a line here follows its note
blue = { rest = [1, 1, 0], lit = [2, 2, 0] }
[stars]
edge = [1, 1, 0]
star_power = [1, 0.25, 0]
[effects]
flame = [0.2, 1, 0.2]
flame_star_power = [1, 0.2, 1]
sparks = [0.2, 0.4, 1]
```

The option is `ghwor_gem_colors` in `ghwor_options.toml`: `""` (the game's), a file's name, or a set of the disc
(`"<pink>"`, `"<gold>"`...).

## How

The game's scripts keep the colours in three sets (`standard_gems`, `standard_fx`, `standard_stars`), and make every
highway material from them once, while the game starts. `src/gem_colors.cpp` changes the sets in memory just before
that, so that the game itself makes the materials with the profile's colours. It works with both renderers and costs
nothing while playing.

A few colours are not in the sets and are changed where they are:
- the flame of a hit and the Star Power lightning: their materials;
- the flame of a held note: its material takes its colour from `col_white`, which others share, so it is pointed at a
  colour that no material uses;
- the sparks, and the open note's wave: the particles' own values;
- Star Power's rails and light: `Default_SP_FX_Color`, `highway_starpower`, and the red `Pandora_SP_FX_Color` that the
  Quest's stronger Star Power uses (with a Star Power colour of the profile's own only).

The disc's sets have their values read from the player's own files; none of them ships.

The launcher and the game share the two headers that know the format and what follows from each choice
(`gem_color_profile.h` and `gem_color_file.h`, in the launcher's `include/`), so the launcher's preview shows what the
game will draw.

A file that is missing or cannot be read leaves the game's colours, with a warning in the log. The log's
`[gem colors]` line says how many values were changed.

## Each player's own

With `ghwor_player_slots` on (the default), the panel of each player on the main menu has a **Note colors** row, and so has the
highway menu of a song's pause (BACK) for whoever opened it: as in the launcher, the game's own colours, the player's
profiles, and the disc's sets, each with a small picture of its lanes. A change shows at once, on the paused highway too.
The choice is kept with the player's others (`note_colors` in `player_choices.toml`).

It covers the notes, their rims, the strike line's buttons, the sustains, the open note, the star phrases and the notes in
Star Power. **The flames, the sparks, and Star Power's rails and light are one for everybody**: the launcher's profile's.
A player without a controller here (online) has the launcher's colours.

**A player alone chooses for the launcher** ([player-slots.md](player-slots.md)), and then the whole profile changes at
once, in the middle of a song too (`gem_colors::Reapply`, from the main thread's frame):
- the scripts' values are written again, as at the start: Star Power's lights, the open note's wave;
- the materials of the flames and of Star Power's bolts, noted by name as the game makes them, get their colours where
  the notes' copies do;
- `NoteFX` reads the sparks of a hit again when its byte `0x8281AA9C` is set, as the game does after each song; a
  sustain's were read once at the start, so their two colours are written in its struct (`0x828B2310`, +64 and +68).

Before this the flames and the sparks kept the colours of the profile the game had started with.

`src/player_gem_colors.cpp`:
- **Copies of the materials.** The scripts name each player's materials lane by lane (`button_models`,
  `button_up_models`), the same names for all four. The first time a player has a highway, our script
  `ghwor_gem_copies` (the first line of `setup_highway`) makes that player's copies with the game's own
  `create_materials_from_list` and `SetMaterialPass`, and the player's lanes are given the copies' names. A drummer's lanes
  have other materials than a guitar's or a bass's: only the ones for the player's instrument are copied. The textures are
  shared. The drums' kick is drawn in two layers, and the game finds the second by adding `_overlay` to the first one's
  name, so that one is copied under that name too (without it the game crashed at the first kick).
- **Made once, coloured in place.** The copies stay until the game closes. Where each one keeps its colours is noted when
  it is made (found as the game's `SetMaterialProperty` finds it), and a choice is written straight there, between two
  frames. While playing nothing is computed. (Destroying the copies and making them again for each song filled the
  game's heap by the second song.)
- **A heap of their own.** The two heaps where the game makes its materials have little left, so the copies go to
  `heap_ghwor_colors`, 2 MiB of the guest's unused virtual memory ([game-memory.md](game-memory.md)), made with the
  first copy. While copies are made, `CreateMaterial` picks that heap by its number (`hooks/player_gem_colors.toml`), and
  the engine's small pools are off for them.

If anything is not as expected (the lanes not found, a copy not made), the log's `[gem colors]` line says so and the
player keeps the launcher's colours.

## Turning it off

Choose **Original** in the list, or set `ghwor_gem_colors = ""` in `ghwor_options.toml`.
