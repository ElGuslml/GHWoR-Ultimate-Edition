# Discord: the song playing on your profile

**What it does.** With **Settings > General > Discord** on, as it is by default (`ghwor_discord = true`), your Discord
profile shows "GHWoR - Ultimate Edition" with the song you are playing: its title, its artist and its time. Paused, it
says so, and between songs it says that you are in the menus. The words are in the game's language.

**How** (`src/discord.cpp`).
- Discord's program on the same PC listens on a local pipe (`\\.\pipe\discord-ipc-0` to `9`; on Linux a socket of the
  same name, [linux.md](linux.md)). The game connects to it with the application's id, which is public, and sends
  `SET_ACTIVITY`. There is no library, account, password or token.
- It starts where the streamer mode does (`src/song_sync.cpp`), with the same texts (`src/song_texts.cpp`). The length
  is the song list's.
- A thread of its own does it all. Each second it reads the notes' clock, so a pause, a rewind, a practice section or
  another song speed moves the time shown. It sends only what changed, once every 4 s at most: Discord takes five in 20 s.
- Discord closed: it is looked for every 15 s. The game never waits for it. When the game closes, Discord takes the
  activity away by itself.

**What it sends.** The title, the artist, the start and end times and the game's process number, to Discord's program
and nowhere else. Discord shows them to whoever can see your activity, by its own privacy settings.

**If nothing shows:** Discord has to be running on this PC, not only in the browser, with **Settings > Activity Privacy**
sharing on. The game's log says `[discord] connected` once it has answered.

**Turning it off.** The switch (`ghwor_discord = false`): no pipe is opened and no thread runs.
