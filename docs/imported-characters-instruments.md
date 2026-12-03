# Imported characters in the Rocker Creator

**What.** The Rocker Creator (main menu > Create) lists the imported characters by game, as the band lobby's "Elige
un rockero" does. Its first level has CREAR ROCKERO, the created rockers, then GH WoR (the game's own Guitar Heroes,
as the creator listed them) and one entry per game with imported characters; a game opens its characters, a
character its looks. A look opens the game's editor as for a Guitar Hero: the name, Instrument, Save and exit. The
lobby's "Aceptar / Editar rockero" works for them too (offline, as for the game's heroes).

**Why not in the save.** The imported characters are constant profiles, so a save is the same with or without their
packs. Making them saved profiles crashed the game (a fixed pool sized for the game's own heroes, and existing saves
have no entry for ours; `local_docs/101`). A constant profile's `CharacterProfileSetStruct` does nothing, so the
editor's choice was lost.

**How.** `src/imported_edits.cpp`, `hooks/imported_characters.toml` (`GHWoRImportedProfileSetHook`, at
`CharacterProfileSetStruct`'s call of the profile's Set, `0x821CE230`): when the editor saves an imported character,
each instrument (guitar, bass, drums, microphone) that differs from the character's own is written to
`<profile>\41560883\imported_character_instruments.txt` (the launcher profile's folder; the user data folder without
one) and the character gets it at once; at the next start it is built with it. Restablecer gives back its own
instruments and removes its entry. One set per launcher profile, shared by every savegame (a constant profile has
one appearance). An entry of a character whose pack is off stays in the file for when it comes back. The scripts:
`src/imported_scripts.cpp` (`imported_creator_*`, `imported_is_editable`; seven of the game's scripts patched).

**Turn it off.** `ghwor_imported_characters = false` (no imported character at all). Deleting the file gives every
imported character its own instruments again.
