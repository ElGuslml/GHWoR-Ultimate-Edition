GHWoR: Ultimate Edition {VERSION} - Guitar Hero: Warriors of Rock (Xbox 360), for Windows
====================================================================================

A static recompilation of the Xbox 360 game to native Windows. The game's code is already translated and
compiled into GHWoRRecomp.exe: you do not need to compile anything. You do need your own copy of the game,
because this package contains no game files.

Not affiliated with Microsoft, Activision or the game's developers.

https://github.com/ElGuslml/GHWoR-Ultimate-Edition


REQUIREMENTS

- Windows 10 or 11, 64-bit.
- A GPU with up-to-date drivers that support Vulkan (NativeXRenderer, the default renderer) or
  Direct3D 12 (the Xenos renderer).
- A CPU with SSE4.2 (practically any 64-bit CPU from 2009 on).
- Microsoft Visual C++ Redistributable 2015-2022 (x64). Most PCs already have it. If Windows says that
  MSVCP140.dll or VCRUNTIME140.dll is missing, install it from:
  https://aka.ms/vs/17/release/vc_redist.x64.exe
- Your Guitar Hero: Warriors of Rock disc as an ISO file (tested with the disc sold in the USA; about 5.9 GB
  once installed).
- An Xbox 360 guitar. Any other controller works as a guitar too, and so does the keyboard. An Xbox One
  guitar (such as the PDP Riffmaster for Xbox) needs Microsoft GameInput: the installer offers it, and so does
  the launcher's Controls page while it is missing (Windows asks for permission to install it).
- To sing: any microphone connected to the PC, and a controller for the singer.


INSTALLATION

1. Either run the installer (GHWoR-Ultimate-Edition-{VERSION}-setup.exe: it installs for your Windows user, without
   administrator rights), or extract this zip to any folder, for example C:\Games\GHWoR-Ultimate-Edition.

2. Run "GH Warriors of Rock Launcher.exe". The first time, it asks for your Xbox 360 ISO, checks that it is
   the right game and extracts its files next to the launcher, then asks you to create your profile (your
   saves, achievements and playtime, shared with the other ElGus Recomps launchers). You only do this once.

   You can also copy the game files yourself instead: put the contents of the disc into the "assets"
   folder, so that assets\default.xex exists (extract-xiso, https://github.com/XboxDev/extract-xiso/releases,
   gets them out of an ISO).

3. Choose your options and press PLAY. GHWoRRecomp.exe and "GH Warriors of Rock Launcher.exe" both open the
   launcher. A shortcut to GHWoRRecomp.exe with --gxnova_play after it starts the game at once, with the
   options you saved.

4. Calibrate: in the game's options, run the audio and video calibration once, so that the notes match what
   you hear on your own speakers or headphones.

If your default.xex is not the version this build was made from (CRC32 62201F03), the game warns you: a
different version will most likely crash.


"WINDOWS PROTECTED YOUR PC" / UNKNOWN PUBLISHER

The executables are not code-signed, so Windows SmartScreen warns about an unknown publisher the first time
you run them. To avoid it with the zip, unblock it before you extract it: right-click it, Properties, tick
"Unblock" at the bottom of the General tab, OK, and then extract it. Otherwise click "More info" and then
"Run anyway" in the warning (once for each program).


GH WARRIORS OF ROCK LAUNCHER

The launcher works with the mouse, the keyboard, a controller or a guitar. Changes are saved automatically and
apply when you press PLAY. The guide has every option with more detail:
https://github.com/ElGuslml/GHWoR-Ultimate-Edition/tree/main/docs/guide

- Home: starts the game, with your hours, achievements and display at a glance. The first time, and after an
  update of the game or of your graphics driver, it first shows "Compiling shaders" for a moment: it prepares
  the game's graphics for your graphics card, so that the game does not stutter the first time it shows
  something. Skip starts the game at once; it then compiles them as you play.
- Your profile (your picture at the top right): hours played, streaks, your games and your favorite
  achievements; edit your name, picture and color, or switch profiles. In the game, F7 shows the achievements.
- DLC:
  - Official DLC: choose the folder where you keep your Xbox 360 packages (LIVE, PIRS or CON files, in it or its
    subfolders). The game reads them from there: nothing is copied, and the other ElGus Recomps launchers can
    use the same folder. Each package has a switch; those the game cannot read come turned off. World Tour's
    songs also need the "Guitar Hero World Tour DLC Patch" package: without it the launcher offers to convert
    them.
  - Import: your other Guitar Hero games (Guitar Hero III, Aerosmith, World Tour, Metallica, Smash Hits, Van
    Halen, Guitar Hero 5 and Band Hero), from your own discs' ISO files: their songs, characters, stages,
    instruments and note highways. A game that says Update has fixes for something you imported: Import again
    brings them.
  - Custom: the community's characters of Guitar Hero World Tour: Definitive Edition (GHWT:DE), and your Clone
    Hero, Rock Band and GHWT:DE songs, read from the folders you choose (the audio is never copied).
  - Setlist Manager, by Jazzverso: your downloaded songs under the game each one comes from, in Quickplay+'s
    song list. Choose a folder or a package, then its game, and press Move the songs.
- Customize:
  - Highway: your own pictures on the note highway (a gallery with favorites, or a random one at each song), its
    scale, width, length, perspective, style and opacity, the note effects, and Note colors: profiles with the
    color of every note, button, flame and spark. The preview draws it as the game does.
  - Hit window: how the game judges your notes. Default is Warriors of Rock's own; Casual and Precise are
    centered on the buttons; Custom lets you set each value. The window can be drawn on the highway.
  - Gameplay: the lyrics on screen, the sustain drop leniency, the whammy bar's sound, how much of your
    instrument stays when you miss a note, and World Tour's Star Power sound.
  - Stage: the crowd, and the game's own stages you do not want to see.
  - Packs: the community's mods, each a folder of files the game reads in place of its own (your game files are
    never changed). Add a mod's .zip or its mod.toml, or drop it on the window. When two mods replace the same
    file, the one whose folder comes later by name wins. Online, a mod may not work with players who do not have
    it.
  - Custom textures (no row in the launcher): an image in the "textures" folder next to GHWoRRecomp.exe, named by
    a texture's hash (16 hexadecimal digits, then anything; .dds, .png, .jpg, .bmp or .tga), replaces that texture.
    A mod may bring them in its own "textures" folder. To find the hashes, add native_x_renderer_texture_log = true
    to ghwor.toml (each one in the log) or native_x_renderer_texture_dump = true (each texture as a DDS file in
    texture_dump).
- Controls: your guitars, drum kits, controllers, the keyboard and the microphone. Each device has its page:
  what it plays (guitar, drums on 5 or 4 lanes, or vocals) and what each button does. An electronic (MIDI) drum
  kit shows there too, to play with the keyboard for the menus (being tested).
  - A controller plays as in Guitar Hero III by default: the frets on LT, LB, RB, RT and A, the open note on B, no
    strum, Star Power on the D-pad or Back, the whammy bar on either stick. Play style changes it to an Xbox 360
    guitar's layout (for a guitar Windows sees as a controller, through an adapter).
  - The keyboard: the frets on D F J K L, the open note on 3, Star Power on Space, the whammy bar on the Right
    arrow, Start on Enter. Its Play style can strum with the Up and Down arrows instead.
  - A guitar whose whammy bar reads pressed at rest, or whose tilt does nothing: press Assign on its page and
    follow the steps there.
- Settings:
  - General: the launcher's language and the game's, Skip the intro videos, Players on the main menu (see MORE THAN
    ONE CONTROLLER), the streamer mode (the song you are playing in a text file for OBS), the game's debug menu,
    and online play (see ONLINE PLAY).
  - Display: the monitor, fullscreen, borderless or window, the resolution, the image format (fill a screen wider
    than 16:9 or keep 16:9), the frame rate (60 FPS as on the console, or up to 240 and beyond), V-Sync, and Venue
    at the full frame rate (smoother, for about twice the work: leave it off on a slower PC).
  - Graphics: the renderer, the graphics card, upscaling (NVIDIA DLSS, AMD FSR 3.1, AMD FSR 1 or NVIDIA NIS),
    antialiasing, sharpness, the shadows' quality, ambient occlusion and texture detail. If something looks wrong
    with NativeXRenderer, choose Xenos and tell us where.
  - Effects: the game's screen effects, each with its own switch.
  - Audio: the output device, the channels, the volume, mute while another window is in front, and Low latency
    audio (the game takes your audio device for itself and the sound comes sooner; calibrate the audio again after
    changing it).
  - Saves: automatic backups of your saves, and how to go back to one.
  - Updates: the launcher checks for a new version when it starts (you can turn that off) and installs it for you,
    keeping your saves, settings and game files. Get beta versions (off by default) offers the betas too.


THE SETTINGS INSIDE THE GAME

Hold START + BACK for a second (or press F1, or Options > Ultimate Edition): the highway, the gameplay, the songs'
bands and the graphics, without leaving the game. In a song's pause menu, BACK opens the highway's options, and the
paused highway changes as you go. In Quickplay+, press green on a song and choose Custom Settings for its modifiers
and its speed.


SINGING

Any microphone connected to the PC works as the game's Xbox 360 USB microphone:
1. In the launcher's Controls tab, choose Microphone (under the keyboard) and pick your microphone, or the
   Windows default. With an audio interface, pick the channel of the input your microphone is on.
2. Sing as loud as you will in a song and watch the Level bar: it should reach the yellow without touching
   the red. Change the Gain if it does not (it starts at -12 dB).
3. Choose the controller that sings and set its Instrument to Vocals. In Quickplay+, that controller sings.
If the pitch line jumps around, lower the Gain; if the game does not hear you, raise it. Headphones help: with
speakers, the microphone hears the song too. While a microphone is chosen, Windows shows that the game is using
it.


ONLINE PLAY (EXPERIMENTAL)

The game's online modes with your Steam friends (Quickplay+ bands, the competitive modes and the rest),
without Xbox Live. Everyone needs Steam running and signed in, and this same version of the game.
1. In the launcher's Settings > General, turn on Online play, on every PC.
2. In the game, every band lobby is online, as on a console signed in to Xbox Live. Your Steam friends who
   have the game open are in the lobby's FRIENDS LIST: invite them from there.
3. An invite shows at the top of the screen: hold START (or Enter) for 2 seconds to join.
You can also invite a friend from Steam's friends list (Invite to game), or join a friend there (Join game):
the game takes you to their party. No port needs opening: Steam carries the game between you. Steam shows you
playing "Spacewar" (Valve's test app, which games without a Steam page of their own use). The music store,
leaderboards, Rock Record and Facebook / Twitter sharing needed Activision's servers, which are gone.


MORE THAN ONE CONTROLLER

The first controller to press a button once the game starts plays with your profile and its saves. The other
controllers join as its guests, as on the Xbox 360 ("Name (1)", "Name (2)"): they play without saves of their
own. They join at the bottom of the main menu with START, and everyone comes into the band lobby and Party Play
together. BACK held for a second opens a player's own panel: their hit window, note colors and highway picture,
and the way to leave. To join on the game's own screens as on the console, turn off Settings > General > Players on
the main menu.


QUITTING THE GAME

In the main menu, press B (the red fret): the game asks whether to quit. A (the green fret, or Enter) quits, B
(or Escape) goes back.


STEAM BIG PICTURE

Add GHWoRRecomp.exe as a non-Steam game: it opens the launcher, which you can use with a controller. To start
straight into the game with the options you saved, put --gxnova_play in its launch options.


FILES

- ghwor.toml                Base settings. Created with the defaults this game needs if it is missing.
- ghwor_options.toml        What GH Warriors of Rock Launcher saves. Loaded after ghwor.toml.
- logs\                     Log files: the game's (ghwor_NNN.log) and the launcher's (launcher_NNN.log,
                            with a .dmp file when it stopped responding). Attach the latest ones when you report
                            a problem.
- userdata\                 The shader cache. Keep this folder if you move the game to another folder. If the
                            game folder cannot be written (for example under Program Files), it goes to
                            Documents\ghwor instead.
- Your saves, achievements and playtime are in your profile: %APPDATA%\ElGuslml Recomps.

Command line options (--name=value, for example in Steam launch options) win over both files, e.g.
--user_language=1 (English), --ghwor_frame_rate=120, --native_x_renderer=false (the Xenos renderer) or
--gpu_adapter=10DE:2782 (a graphics card by its PCI IDs, vendor:device in hexadecimal, as the launcher's
Settings > Graphics writes it).


REPORTING A PROBLEM

Tell us on Discord (https://discord.gg/XQtM5TmNs8) or open an issue on the project's page, with where in the
game it happened, a screenshot if you can, and the latest files in the logs folder (the game's and, if the
launcher misbehaved, the launcher's).


KNOWN ISSUES

- Above 60 FPS is experimental: something may still run too fast. Tell us what and where.
- The community's custom songs for Warriors of Rock need its "GH:WoR Customs Database" package in your DLC folder
  too: without it the number of songs can change from one start to the next.
- The first time an effect appears, it may show up a few frames late.
- Xbox One guitars (PDP Riffmaster, PDP Jaguar, Mad Catz Stratocaster) have not been played with yet: tell us
  how yours goes, with the game's latest log.
- The music store, leaderboards and Rock Record needed Activision's servers, which are gone.


MORE INFORMATION

{MORE_INFO}

GHWoRRecomp's own code is under the GNU GPL version 3 with additional terms (LICENSE.txt and ADDITIONAL-TERMS.md).
It is built on the ReXGlue SDK and other components under their own licenses: see THIRD_PARTY_NOTICES.md and the
"licenses" folder.
