# Eddie's drill in Intruder / (Oh) Pretty Woman

**Symptom.** In GH Van Halen's "Intruder / (Oh) Pretty Woman", the guitarist works on his guitar with an empty right
hand twice in the intro (about 8-28 s and 34-47 s). In GH Van Halen he holds Eddie's drill there.

**Cause.** In GH Van Halen the drill is part of one of Eddie's looks (`EddieDrill`). It is three meshes held rigidly by
`bone_ik_hand_guitar_r`, a bone the song's motion capture moves. While Eddie drills, the clip keeps that bone 0.19 m
from the right hand's target. The rest of the time the clip leaves it on the drum riser, 0.5-4 m away. WoR has no such
look, and WoR's stages have no riser there, so the drill would float.

**Fix.**
- **The launcher.** It imports the drill with GH Van Halen's instruments (Mods > Import). The drill becomes a hidden
  part of the microphone slot (`CAS_Mic`, `MIC_GHVH_Drill`), and a `[song_prop]` block names it for the song.
- **Who gets it.** WoR builds every guitarist with a microphone and keeps it hidden. So in that song whoever plays guitar
  is built with the drill in that slot, in WoR's characters, created rockers and imported ones alike.
- **When it shows.** During the song's clips the game compares the drill's bone with the right hand's target every
  frame. The drill is shown only while it is within 0.3 m (`[song_prop]`'s `distance`). It is never shown during a
  transition (the band's intro before the song): its clips are WoR's own animations, whose strumming puts that bone by
  the hand too.
- **Verified offline.** Measured from the clips, that gives 8.2-27.6 s and 34.5-46.8 s, the hand's grabs and releases.
- **Unchanged.** No animation is changed.
- **When it is hidden.** At the song's setup, at the end of each clip, and in the win and lose animations.

The model is built again when the song comes or goes. Before the song, WoR compares the band member with what it
would build, and the drill is part of that comparison.

**Where it does not apply.**
- Quest and Party Play: Party Play builds no band again between songs.
- The band lobby and the Rocker Creator.
- Online play with someone else.

**Turning it off.** `ghwor_imported_song_props = false` in `ghwor.toml`: the guitarist is built as in any song. Without
GH Van Halen's instruments imported there is no drill either.

Details: `local_docs/182`. Based on shreddingvegeta's fix for v1.2.0, which showed the drill in the microphone slot
during fixed times of the song.
