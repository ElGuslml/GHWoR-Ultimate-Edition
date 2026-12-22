# The notes' colours: profiles

**Status: built, Gustavo's second test to come (2026-12-22, branch `feat/gem-colors`).** Off by default: the game's colours.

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

One profile applies to every player. The game reads it when it starts.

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

## Turning it off

Choose **Original** in the list, or set `ghwor_gem_colors = ""` in `ghwor_options.toml`.
