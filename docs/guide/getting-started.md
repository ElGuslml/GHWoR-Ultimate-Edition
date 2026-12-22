# 🚀 Getting started

## 💿 What you need

- Your own Xbox 360 copy of *Guitar Hero: Warriors of Rock*, as a disc image (ISO). Nothing of the game comes with
  this project.
- Windows 10 or 11, 64-bit, and a graphics card with up-to-date drivers that support Vulkan.
- The [Microsoft Visual C++ Redistributable](https://aka.ms/vs/17/release/vc_redist.x64.exe) (most PCs already have it).
- Something to play with: a guitar, a drum kit, a controller or the keyboard (see [Controls](controls.md)).

## 📥 Installing

1. Download the latest version from [Releases](https://github.com/ElGuslml/GHWoR-Ultimate-Edition/releases). Pick one:
   - the **installer** (`...-setup.exe`): no administrator rights needed, adds a Start menu shortcut;
   - the **zip** (`...-win64.zip`): extract it into any folder you can write to (not `Program Files`).
2. Open **GH Warriors of Rock Launcher**.
3. The first time, the launcher asks for your ISO, checks it and installs the game (about 5.9 GB).
4. Create your profile: a name and a picture. Your saves, achievements and playtime go with it.

> 🛡️ **"Windows protected your PC"?** The programs are not signed by a company. Click **More info**, then
> **Run anyway**.

## ▶️ Playing

Press **Play** on the launcher's Home page. The very first time, the launcher prepares the game's shaders for your
graphics card ("Compiling shaders"), so that songs don't stutter later. It only takes a moment, and happens again only
after an update.

In the main menu, the red button (B) quits the game: the red **QUIT GAME** hint at the bottom shows it. When you quit,
the launcher comes back.

## 🎯 Calibrate once

In the game's options, run the audio and video calibration once. It makes the notes match what you hear on your own
speakers or headphones. Do it again if you change your audio device or turn on **Low latency audio**
(**Settings → Audio**).

You can also set both values by hand on that screen, up to 1000 ms either way. Hold the orange fret to move 10 ms at a
time.

Both values go from -1000 to +1000 ms. Hold the orange fret while you strum up or down to move 10 ms at a time (LB on a
controller).

## 🎥 Streaming

Turn on **Settings → General → Streamer mode** and the game writes the song you are playing to `currentsong.txt` (the
row under it opens its folder). In OBS, add a **Text** source with "Read from file" pointing at it.
It is empty between songs. The **Text** row sets what it says, with placeholders (`%s` song, `%a` artist,
`%c` charter, `%n` new line, and more), plus `%i` for the path of the song's cover.

## 🔄 Updates

The launcher checks for new versions and offers to install them (**Settings → Updates**). You can also get the betas
there, or go back to an older version. Your saves are backed up before.

## 🚀 With RecompLauncher

You can also get the game from [RecompLauncher](https://recomplauncher.com/game/ghworrecomp). There you choose your ISO
(or the folder with `default.xex`), it sets the game up and keeps it updated, and it backs your saves up after each
session. Press Play and GXNova Launcher opens as always, for your DLC, imports, custom songs and settings; its own
updates and save backups are left to RecompLauncher.

Everything the game makes then lives in RecompLauncher's folder for it (`recompdata` inside the game's folder), with
profiles of its own. Already played the game from this folder before? GXNova offers to bring your settings, DLC, mods,
imports and profiles in (or **Settings → Saves → Bring my data from before**). Started again from its own program, the
same folder uses the data of before.

## 📁 Where things are

Everything lives in the game's folder:
- `userdata\` holds your mod packs (`Mods`), highway pictures (`Highways`) and imported content;
- `logs\` holds the logs to send when something goes wrong (see [Troubleshooting](troubleshooting.md));
- `ghwor_options.toml` holds the launcher's settings.

Your profiles are shared by all the ElGus Recomps launchers, so another recompiled game finds them too.

**Next:** [import your other Guitar Hero games](import-your-games.md) or [add your custom songs](custom-songs.md).
