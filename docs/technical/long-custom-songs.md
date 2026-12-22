# Very long custom songs

**Symptom.** The game crashed while loading some of the player's own songs: solo medleys of 15-30 minutes and whole
albums (a read of an unmapped guest address in `sub_8239EF28`, called from `sub_8218BF88`). Party Play hit them at
random.

**Cause.** The game keeps the notes of the part a player plays in arrays of 8,192 entries inside its note track object
(at +0x80C4 and +0x100C4; its own fields and an array pointer at +0x180FC come right after). A chart with more notes in
a part writes past them and overwrites that pointer. WoR's disc songs have at most 3,560 (Fury of the Storm's drums);
a library of Clone Hero songs had 16 over 8,192 (up to 19,630).

**Fix.** The launcher's converter keeps a part's notes to 8,191 a section (one under, in case the game adds an entry of
its own) and leaves out the star power phrases and tap spans that start after the last kept note
(`recomp_launcher/modules/guitar_hero/clonehero_import.cpp`, `CapNotes`). Such a song plays its first 8,191 notes; the rest of
it plays without notes. The beat lines have no such limit (an 80-minute album's 11,460 load). Converter version 8:
the next scan converts every song again.

**How to turn it off.** Not a setting.
