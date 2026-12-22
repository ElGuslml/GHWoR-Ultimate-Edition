GHWoRRecomp {VERSION} - Guitar Hero: Warriors of Rock (Xbox 360), for Mac
=========================================================================

The Xbox 360 game, recompiled to run natively on Apple silicon Macs. Nothing to compile and no emulator to set up.
You do need your own copy of the game: this package contains no game files.

Not affiliated with Microsoft, Activision or the game's developers.


WHAT YOU NEED

- A Mac with Apple silicon (M1 or newer) and macOS 14 Sonoma or newer.
- Your Guitar Hero: Warriors of Rock disc as a disc image (.iso), or its files.


GETTING STARTED

1. Keep this folder together: GHWoRRecomp.app and the "assets" folder next to it. You can move the whole folder
   anywhere, for example into your Applications folder.

2. Open GHWoRRecomp.app. The first time, macOS says it cannot check the developer: open System Settings > Privacy &
   Security, scroll down and click "Open Anyway" next to GHWoRRecomp (or right-click the app and choose Open). You
   only do this once.
   If the folder is in Documents, Desktop or Downloads, macOS also asks whether GHWoRRecomp may read that folder:
   click Allow (the game reads its files from "assets").

3. The launcher opens and asks for your disc image: choose it, and the launcher copies the game's files into "assets"
   (about 6 GB). If you have the files already, put them in "assets" yourself, so that assets/default.xex exists.
   Then press Play. The first time, and after an update, the launcher compiles the game's shaders for your Mac, about
   half a minute.

4. Calibrate once: in the game's options, calibrate the audio and video lag, so the notes match what you hear.

The game opens full screen on the Mac's display; when you quit it, the launcher is back. Your settings, DLC, mods and
songs are kept in ~/Library/Application Support/ghwor, and your profiles with their saves in
~/Library/Application Support/ElGuslml Recomps.


PLAYING WITH THE KEYBOARD

The keyboard is a guitar, played as in Guitar Hero III: pressing a fret strums it.
- Frets: D, F, J, K, L (green, red, yellow, blue, orange).
- Start (pause): Return. Star Power: Space. Whammy bar: Right arrow.
- In the menus: D to choose, F to go back, the arrow keys to move.
- Quit: Cmd+Q.


KNOWN LIMITS OF THIS FIRST MAC BUILD

- The launcher does not update the game yet: new versions are downloaded by hand.
- No online play, DLSS or FSR 3.1 on the Mac. Charts for drums made by AI are not included.
- Drum kits and microphones have not been tested on the Mac yet (a DualSense and a wired Xbox 360 guitar work).
- The picture is 16:9 with black bars on 16:10 Mac displays.

GHWoRRecomp.app/Contents/MacOS/libusb-1.0.dylib is libusb (https://libusb.info, LGPL 2.1), unchanged, used to read
wired Xbox 360 controllers and guitars. You may replace it with your own build of libusb.
