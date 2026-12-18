# The drum kit's cymbals during the drummer's capture clips

**Symptom.** In GH Metallica's songs imported with their motion capture, Lars plays from his capture clips. The cymbals
and the hi-hat of the kit stayed still for the whole clip. Outside a clip they swing when hit.

**Cause.** WoR swings a cymbal by a difference animation added to the kit's bones (`hit_drumkit_piece` adds a branch to
one of the four blends of `Drum_Kit_Branch`). That node is the first input of an `applydifference` inside
`drumdroid_tree`, the drummer's procedural tree. The drummer's static tree has a switch (`moment_blend`) that plays either
a clip or `drumdroid_tree`. So while a clip played, the kit's node was not evaluated. The hits still reached it, but
nothing showed them. WoR's own songs never give the drummer a clip, so the game never showed this.

**Fix.** At startup (`src/imported_characters.cpp`, `MoveDrumKitAboveClips`) the kit's `applydifference` node is moved
above the switch. Three pointers in the two trees' arrays change and no node is copied, so every blend id stays
unique. `drumdroid_tree` keeps the drummer alone. The kit's difference is added to whichever branch plays, the clip or
the drummer from the notes. The log says `the drum kit's cymbals move during the drummer's clips too`.

**Turning it off.** It runs only with the drummer's capture (`ghwor_imported_song_drummer_mocap`, on, and
`ghwor_imported_song_mocap`). `ghwor_imported_song_drummer_mocap = false` in `ghwor.toml` gives the drummer the notes'
animation again, with the tree as WoR ships it.

In a song without GH Metallica's kit notes, the cymbal that swings is the one WoR's layout gives the note. With
them, see below.

## The cymbals Lars hits in his clips

**Symptom.** During Lars's clips the cymbals swung, but not the ones he hit: WoR swings them from its own drummer's
notes (the chart), not from the capture. Lars's kit's fourth cymbal never moved.

**Cause.** GH Metallica moved its kit from the song's own kit notes (73-85 in `<song>_drums_notes`,
`Drumkit_anim_iterator`). The official import kept only the drummer's notes, so the kit notes were gone. WoR's kit tree
has four blends (cymbals 1-3, the hi-hat) and none for a fourth cymbal.

**Fix.**
- The converter puts GH Metallica's kit notes (78-85: the hi-hat, cymbals 1-4) into the song's scriptevents as
  `imported_kit_note` and writes `kit_notes` in `songs.txt`.
- At startup the game adds `imported_kit_note` to `g_valid_script_events` (the game drops other scriptevents). It also
  adds a fifth blend, `db_drum_cymbal_4`, to `Drum_Kit_Branch`.
- While the drummer plays a clip (`handle_drummer_moment_anim_blending` sets a tag on it), WoR's own hits leave the
  kit (`hold_drumkit_piece` goes through `imported_kit_wor_hit`; `hit_drumkit_piece` is one of the game's compiled
  scripts). The kit notes swing the pieces as GH Metallica did. Outside a clip WoR's hits move the kit as before.
- Cymbal 4 swings only on Lars's own kit; on WoR's kit its bone is a tom's.

**Turning it off.** It runs only with the drummer's capture on, as above, and not online.

## Lars's own kit in his songs

**What.** In a GH Metallica song whose drummer plays a capture (`drummer_capture` in the imported songs' `songs.txt`),
a drummer playing one of Lars's imported looks plays it at GH Metallica's own kit (`GHM_Lars_Drumkit`), laid out as his
capture expects. His hands land on the pieces he hits. Elsewhere he plays WoR's kit. The kit is not in the kit list
(`hidden=1`).

**How.** Each Lars look with `kit=` and `kit_skeleton=` in the imported definitions gets a hidden variant: the same
look with that kit and a drummer skeleton whose kit bones are GH Metallica's. At `change_band_for_song`'s end,
`imported_kit_apply` gives a drummer (a player or the band's bot) the variant for that song, and
`imported_band_restore` gives the look back. Not online.

**Turning it off.** `ghwor_imported_song_drummer_mocap = false` (no capture songs are listed then).
