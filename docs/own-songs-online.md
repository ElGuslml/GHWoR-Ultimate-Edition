# The player's own songs and online play

**What it does.** With someone else in the game, Clone Hero's and Rock Band's songs are not offered: only the game's
own and the downloaded ones both machines have. Alone, with online play on too, they are all there.

**Cause.** The game asks the other machine for the songs that are not on the disc, but only by the downloads' names
(`dlcNNN`): it takes any other as there. A friend without the song could be sent into it.

**How.** `issongavailable`, which every song list, the random songs and the saved setlists ask, says no to them while a
player in the game is another machine's (`src/clonehero_online.cpp`, a hook in `hooks/clonehero.toml`).
