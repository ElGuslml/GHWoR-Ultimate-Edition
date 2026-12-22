# The band's shadows in the imported venues

**Status: played (2026-12-22): the band casts its shadows. Open: in Meadowlands the grates in the floor show a yellow light.**

**Symptom.** In the venues imported from Guitar Hero World Tour, GH Metallica, GH Van Halen and GH Smash Hits nothing cast
a shadow, and the spotlights left no light on the stage. The shadows painted in the venue's textures were there.

**Cause.** WoR draws the moving shadows as part of its spotlights' projectors: the light a spot adds to the stage's floor
is taken away where the band stands in it. The game reads each spot's projector from the venue's light snapshots (`.snp`),
with an intensity and a shadow switch. The intensity came with Guitar Hero 5: in the older games the projector's color is the
whole light. The launcher's importer wrote the missing intensity as 0 and did not take the shadow switch from the
venue's light nodes, so every projector was off. GH5's and Band Hero's venues carry both.

**Fix.** The launcher's importer (`recomp_launcher/modules/guitar_hero/venue_import.cpp`, `HousingRecord`): for those four
games both intensities are 1.0 (`projectorintensity`, `hotspotintensity`; GH5's own value for nearly every spot), and
`projectorshadow` is the node's. **The venues have to be imported again** (DLC > Import says so).

**Checked** without the game: the new venues differ from the old ones in those three fields only, GH5's venues not at all.

**Turn it off.** No switch: it is in the imported files.
