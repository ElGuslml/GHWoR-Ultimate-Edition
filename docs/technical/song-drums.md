# Drums in the player's own songs

**What it does.** The drum charts of Clone Hero's and Rock Band's songs are played. A song whose drums have four lanes
(every Rock Band song, most of Clone Hero's) is on the game's four-lane highway with any kit, a five-lane one too; its
orange pad then plays the green. A song charted on five lanes, and the game's own songs, stay on the kit's lanes (the
launcher's Drum kit row).

**Cause.** The game takes the lanes from the kit, when a player joins and before a song is chosen; a four-lane chart on
its five-lane highway would leave the orange lane empty.

**How.** The launcher marks each song (`drum_lanes=4`); at each song's start the game asks for the lanes again and gets
four for a marked one (`src/drums.cpp`).

**Turning it off.** `ghwor.song_drum_lanes = false`: every song on the kit's lanes.
