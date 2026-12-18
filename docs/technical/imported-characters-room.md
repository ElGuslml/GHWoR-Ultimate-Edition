# Room for many imported characters

**Symptom.** With about a thousand imported looks switched on (a stress pack of GH III's cast fifteen times,
`local_docs/112`), the game's main region lost 8.8 MB at the start (19.0 MB free at the main menu against 27.8), the
script objects' pool (`Script::CScript`, 600) filled up at the boot, the band lobby's "Elige un rockero" stopped
drawing rows at about 187 in one level, and the Rocker Creator crashed when it opened a game with 188 characters.

**Causes.**
- The game's `register_initial_character_profiles` registers each array of profiles with
  `agora_character_id_callback`, which adds the profile's id to `g_agora_character_id_array` and assigns the array
  again: the whole array is copied once a profile, and the copies stay in the main region. The array is read only by
  `agora_output_checksums`, which no script calls.
- A menu level of a few hundred rows runs out of the UI's fixed pools. In the lobby that is `CSpriteElement` (768).
  In the creator each row holds one of the game's 96 `WindowElement`s, and the crash at 188 rows was that pool
  (`lr=82581DD8`; corrected 2026-12-14, `docs/technical/quickplay-first-entry.md`). `Small Pool(016)` (4,000) and
  `Small Pool(028)` (3,000) were full as well.

**Fix.**
- Our `register_initial_character_profiles` (`src/imported_scripts.cpp`) registers the imported characters'
  arrays without that callback; the game's own 129 profiles are registered as before. 1,024 looks now cost about
  150 KB of the main region, the script pool's peak stays at 135, and a song (Hit The Lights in Meadowlands) keeps
  8.9 MB free.
- The imported profiles live in 18 arrays of 64 (`imported_scripts::kProfileArrays`), the game's profile list of
  `CharacterProfileGetList` has room for them (`kProfileListRoom`), and the archive manager is made with room for
  the files our archives' indexes list (`GHWoRImportedArchiveRoomHook`).
- **At most 1,024 looks switched on at once** (`imported_scripts::kMaxLooks`): past it the game leaves out the last
  ones, in the packs' order, and logs a warning. The launcher's Mods > Characters counts the looks on in the packs
  that are on against it ("152 of 1024 looks on") and says past it how many the game leaves out
  (`game::kCharacterImportMaxLooks`).
- **Pages.** A game with more than 50 characters shows its pages first in "Elige un rockero" and in the Rocker
  Creator, 50 characters each, named by their numbers and their first and last characters: "51-100 (Grim Ripper #3 -
  Slash #7)" (`SetRockerMenu` in `src/imported_characters.cpp`; the scripts `imported_build_rocker_pages` and the
  creator's `page` level). A game with 50 or fewer opens its characters as before.
- The game's fonts have no middle dot: a look's name such as "Traje 1 · Estilo 2" is written into the game as
  "Traje 1, Estilo 2" (`GuestWideString`).

**Turn it off.** `ghwor_imported_characters = false` (no imported character at all). Switching looks off in the
launcher brings a library under the limit.
