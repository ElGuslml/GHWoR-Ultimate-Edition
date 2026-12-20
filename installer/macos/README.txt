GHWoRRecomp {VERSION} - Guitar Hero: Warriors of Rock (Xbox 360), for Mac
=========================================================================

The Xbox 360 game, recompiled to run natively on Apple silicon Macs. Nothing to compile and no emulator to set up.
You do need your own copy of the game: this package contains no game files.

Not affiliated with Microsoft, Activision or the game's developers.


WHAT YOU NEED

- A Mac with Apple silicon (M1 or newer) and macOS 14 Sonoma or newer.
- Your Guitar Hero: Warriors of Rock disc, its files copied out of the disc or its ISO.


GETTING STARTED

1. Keep this folder together: GHWoRRecomp.app and the "assets" folder next to it. You can move the whole folder
   anywhere, for example into your Applications folder.

2. Copy the files of your disc into "assets", so that assets/default.xex exists. To get them out of an ISO, use
   extract-xiso (https://github.com/XboxDev/extract-xiso/releases).

3. Open GHWoRRecomp.app. The first time, macOS says it cannot check the developer: open System Settings > Privacy &
   Security, scroll down and click "Open Anyway" next to GHWoRRecomp (or right-click the app and choose Open). You
   only do this once.
   If the folder is in Documents, Desktop or Downloads, macOS also asks whether GHWoRRecomp may read that folder:
   click Allow (the game reads its files from "assets").
   The first start also compiles the game's shaders for your Mac (a notice says so, about half a minute).

4. Calibrate once: in the game's options, calibrate the audio and video lag, so the notes match what you hear.

The game opens full screen on the Mac's display. Your saves and settings are kept in
~/Library/Application Support/ghwor (ghwor.toml there holds the settings).


PLAYING WITH THE KEYBOARD

The keyboard is a guitar, played as in Guitar Hero III: pressing a fret strums it.
- Frets: D, F, J, K, L (green, red, yellow, blue, orange).
- Start (pause): Return. Star Power: Space. Whammy bar: Right arrow.
- In the menus: D to choose, F to go back, the arrow keys to move.
- Quit: Cmd+Q.


KNOWN LIMITS OF THIS FIRST MAC BUILD

- No launcher yet: the options are in ghwor.toml.
- Controllers, guitars, drum kits and microphones have not been tested on the Mac yet.
- The picture is 16:9 with black bars on 16:10 Mac displays.
