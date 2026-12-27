# 🐞 Troubleshooting

## 📣 Reporting a problem

Tell us on [Discord](https://discord.gg/XQtM5TmNs8) or open an [issue](https://github.com/ElGuslml/GHWoR-Ultimate-Edition/issues).
Please include:
- where in the game it happened, and a screenshot if you can;
- the latest files in the `logs` folder next to the game: `ghwor_NNN.log` (the highest number is the latest), and
  `launcher_NNN.log` if the launcher misbehaved (with its `.dmp` file if there is one).

## 🔀 Try the other renderer

If something looks wrong, switch **Settings → Graphics → Renderer** to **Xenos**, try again, and tell us whether it
happens there too. It helps a lot to find the cause.

## 💾 Your saves

Your progress is backed up each time you press Play, when it changed since the last backup (**Settings → Saves**).
If something goes wrong, restore a backup there: your current saves are backed up first. Pin a backup to keep it.

## 🛠️ Common problems

- **"Windows protected your PC":** the programs are not signed by a company. Click **More info**, then **Run anyway**.
- **The notes don't match the music:** run the game's audio and video calibration again (after changing your audio
  device or turning on Low latency audio).
- **The sound cuts for an instant, crackles or mutes:** play a song or two while it happens, close the game and send us
  the latest `ghwor_NNN.log`. Since 2.1.0 the log says where the cut comes from (the game, your PC being busy, or the
  audio device), and it stores no sound. Tell us also what you listen with: the monitor's HDMI, headphones, Bluetooth,
  an audio interface.
- **The game stutters the first time something appears:** let the launcher finish "Compiling shaders" at the first
  Play.
- **World Tour's DLC songs (Metallica's Death Magnetic, for one) are grey and ask for an update:** their notes for
  Warriors of Rock come in another package, the "Guitar Hero World Tour DLC Patch". The launcher tells you when it is
  missing: put it in your DLC folder, or press **Convert** and it makes them from the packages you have.
- **A song doesn't load, or closes the game:** its name is in `broken_songs.txt`, in your user data folder, with what
  happened. Party Play and the other random picks leave it out. Get the song again, or delete its line to let it back
  in; a song that loads again is taken off by itself.
- **A custom song is missing:** look in **DLC → Custom → Custom songs → Can't be used**: it gives the reason.
- **Uneven motion:** pick a frame rate your monitor shows evenly with V-Sync (80 on 160 Hz, not 90), or use G-Sync /
  FreeSync.

## ⚠️ Known issues

- The music store and the leaderboards needed Activision's servers, which are gone.
- AMD and Intel graphics cards have been tested less.
- Highway pictures, custom textures, ambient occlusion and texture detail need NativeXRenderer.
