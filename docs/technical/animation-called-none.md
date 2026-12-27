# The game ending in Wilted Orchid and Rock Brigade

**Status: fixed, played in both venues.**

**Symptom.** In Guitar Hero World Tour's venues Wilted Orchid and Rock Brigade the game ended a few seconds into a song
of Guitar Hero 5 or Band Hero (Just A Girl, 4.5 s after the music started). The log's crash report says
`unhandled title read of 0x806FFF38`. The same song in another venue plays, and so do those venues with other songs.
Versions 2.0.0 to 2.2.0.

**Cause.** A song tells each of the band when to change its animation (`band_playloop`). An event without one sends the
member back to its usual animations: the script asks for the animation `none`, which should not exist. The game looks for
that name in every loaded resource and does not check what kind of resource it finds. Those two venues bring a **texture**
called `none`. The game took it as an animation and read its length from the texture's own name. Nearly every song of GH5
and Band Hero has such an event.

**Fix.** `GHWoRAnimationByNameHook` (`src/imported_venues.cpp`, `hooks/imported_venues.toml`), in the lookup that only
`Anim_AnimExists` and `Anim_GetAnimLength` use: a resource that is not an animation counts as not found, so the member
goes back to its usual animations as in any other venue. The log says `an animation 806FFF30 asked for: the resource with
that name ... is another kind`. Nothing has to be imported again.

**Turn it off.** No switch.
