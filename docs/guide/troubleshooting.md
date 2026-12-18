# 🐞 Troubleshooting

## 📣 Reporting a problem

Tell us on [Discord](https://discord.gg/XQtM5TmNs8) or open an [issue](https://github.com/ElGuslml/GHWoRRecomp/issues).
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
- **The game stutters the first time something appears:** let the launcher finish "Compiling shaders" at the first
  Play.
- **A custom song is missing:** look in **DLC → Custom → Custom songs → Can't be used**: it gives the reason.
- **Uneven motion:** pick a frame rate your monitor shows evenly with V-Sync (80 on 160 Hz, not 90), or use G-Sync /
  FreeSync.

## ⚠️ Known issues

- The music store and the leaderboards needed Activision's servers, which are gone.
- Above 60 FPS is experimental.
- AMD and Intel graphics cards have been tested less.
- Highway pictures, custom textures, ambient occlusion and texture detail need NativeXRenderer.
