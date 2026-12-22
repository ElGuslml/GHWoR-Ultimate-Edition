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

The launcher works with the mouse, the keyboard or a controller. Changes are saved automatically and apply
when you press PLAY.

- Play: starts the game, with your current settings, achievements and updates at a glance. The first time,
  and after an update of the game or of your graphics driver, it first shows "Compiling shaders" for a
  moment: it prepares the game's graphics for your graphics card, so that the game does not stutter the
  first time it shows something (with NativeXRenderer). Skip starts the game at once; it then compiles
  them as you play.
- Your profile (your picture at the top right): hours played, streaks, the week's activity, your games
  and your favorite achievements; edit your name, picture and color, or switch profiles.
- DLC: choose the folder where you keep your Xbox 360 packages (LIVE, PIRS or CON files, in it or its
  subfolders). The game reads them from there: nothing is copied, and the other ElGus Recomps launchers can
  use the same folder. The packages are listed by the game they were made for, each with a switch; those
  the game cannot read come turned off (with one on, the game would say a package is damaged). Guitar
  Hero 5's packages add their songs to Quickplay+'s song list too. World Tour's songs also need the "Guitar
  Hero World Tour DLC Patch" package: without it the launcher offers to convert them. DLC installed by an
  earlier version keeps working; if your folder has the same packages, "Remove copies" deletes the installed
  copies to free space (it asks first, and never touches your folder).
- Achievements: the game's 50 achievements, unlocked or not. In the game, F7 shows the same list.
- Controls: your guitars, controllers, the keyboard and the microphone.
  - A guitar or a controller: what each of its buttons does. A guitar's frets are A, B, Y, X and LB of an
    Xbox controller, strum is the D-pad, the whammy bar the right stick (a controller's, pushed to either
    side) and Star Power Back. A controller's Instrument: Guitar, Drums, or Vocals for the singer (see
    SINGING). With Drums, Drum kit chooses 5 lanes (Guitar Hero) or 4 lanes (the game's Rock Band highway, as
    with a Rock Band drum kit on the console); a real drum kit has the same choice.
    Play style, each controller its own: "Controller · GH III" (the default) plays songs as in Guitar Hero III, with the
    frets on LT, LB, RB, RT and A and the open note (bass) on B, no strum (pressing a fret plays its note),
    Star Power on the D-pad or Back, and the whammy bar on either stick; the game plays it with Guitar Hero
    III's own controller rules. Its buttons in a song are its own ("In a song": each fret, the open note,
    Star Power and the whammy bar on up to two buttons; a whammy bar on a button is all or nothing), apart
    from the menus' ("Navigation"). "Guitar · Xbox 360" plays it as an Xbox 360 guitar (for a guitar Windows
    sees as a controller, through an adapter), and "Strum when a fret is
    pressed" makes its frets strum as you press them, in songs. Each controller keeps its own assignments. Whammy bar: how far the game reads the bar.
    If it reads pressed with the bar at rest, or does nothing (some third-party guitars), press Assign,
    push the bar all the way and hold it, then let it go; X clears the assignment. Tilt: the same, if tilting
    gives you no Star Power (a Wii or PS3 guitar): press Assign, tilt the neck up as for Star Power and hold it,
    then go back to your playing position.
  - Keyboard: turn on "Play with keyboard and mouse" to play with the keyboard as a guitar
    (frets D F J K L, Star Power with Space, Start with Enter), and change any key. Play style:
    "Controller · GH III" (the default) plays songs as in Guitar Hero III: no strum (pressing a fret key plays
    its note), the open note (bass) on 3, the whammy bar on the Right arrow; the arrows do nothing in a song.
    "Guitar · Xbox 360" strums with the Up and Down arrows, and "Strum when a fret is pressed" makes each
    fret strum as you press it, in songs. Shift, Ctrl
    and Alt can be keys of their own (press and release one alone): each side is a separate key, so Left
    Alt can be Star Power. F1 to F12 can be assigned too: a key on a control only presses that control.
    Instrument: Drums plays the keyboard as a drum kit with keys of its own (5 lanes: D red, F yellow,
    J blue, K orange, L green; 4 lanes: K green; Space the kick pedal, Backspace Star Power); your guitar
    keys stay as they were.
  - Microphone: the microphone you sing with, its channel and gain, and its level (see
    SINGING).
- Mods (changes to the game itself; each applies when the game starts):
  - Highway: your own pictures on the note highway (NativeXRenderer only). Folder: where they are (PNG, JPEG,
    BMP or TGA, any size, stretched over the highway; by default Highways in the game's user data folder);
    A opens it in Explorer or changes it.
    Image: A opens the gallery of that folder: Original (the game's own), Random (a different picture at
    each song) and your pictures; X marks a favorite, Y gives a bright picture a darkening of its own, LB
    and RB show All, Favorites (Random among them) or Recent, A uses the picture. Random among: All or
    Favorites. Dim bright pictures (Off by default): darkens every picture toward black so that the notes
    stand out (Automatic: as much as each one is bright). The preview at the right draws the highway with
    the game's own textures, read from your game files: an approximation of the game's look.
    Highway scale (100 % by default): the note highway smaller or larger, 40 to 120 %, all of it in
    proportion, toward the bottom of the screen, with its gems and meters (the smaller it is, the slower the notes
    look); every player gets it. Highway width (100 % by default): the highway narrower or wider at the
    same height, 50 to 120 %, its gems and buttons with it. Highway length (100 % by default): each
    note shown that much earlier (125, 150 or 170 %): the highway continues beyond its
    far end in its own perspective, and the notes reach the strike line at the same speed; the timing to
    hit them does not change; every player gets it; if it does not fit the screen it is shortened.
    Highway perspective (100 % by default): 25 to 150 %, flatter (as seen from higher, the far notes
    larger, the longer highway taller) or steeper; below 100 % the notes move slower near the strike
    line (about a fifth slower at 75 %), above it faster. Notes at the console's speed (off by default,
    under the perspective): they reach the strike line as fast as at 100 % whatever the perspective, so
    below 100 % each note shows for less time (1.18 s on Expert at 75 % instead of 1.5); the game's
    Hyperspeed works on top of it.
    Highway style (Original by default): Dark is the community's black highway. Highway opacity (100 % by default): below it the
    venue shows through the highway (the notes and lines stay solid).
    Note effects (all on by default, as on the console): Hit burst (the flames and sparks of each note you
    hit), Star Power burst (the blue one while your Star Power is on), Sustain sparks (while you hold a long
    note, and a bass's open sustains' glow), Open note and kick wave; off hides each one, nothing else changes.
  - Gameplay: Infinite front-end (off by default): hammer-on, pull-off and tap notes fretted before they
    reach the strike line count as they enter the hit window; a miss clears it.
    Show the hit window (off by default): a gray band under the notes where they can be hit.
    Center the window on the buttons (off by default): the game judges a note 16 ms after
    it crosses the buttons; on, as it crosses them.
    Sustain drop leniency (Off by default, as on the console): 5 to 200 ms; a long note's fret
    let go is still held for that long, so letting go a moment early to reach the next note, or lifting a
    finger for an instant, does not cut the note; it keeps scoring meanwhile.
  - Stage: Crowd (on by default): off hides the crowd during
    songs (the game's Soundcheck cheat); its cheering stays.
  - Sound: Whammy sound effect (on by default): off, the
    whammy bar no longer bends your sustained notes' pitch (it still wobbles them and fills Star Power).
    Lower the track on a miss (on by default, as on the console), and under it
    Instrument volume on a miss (Muted by default, as on the console): how much of your guitar's or bass's
    track stays when you miss a note or strum without one, 10 to 100 %; with two players on the same part
    only 100 % changes it.
    World Tour's Star Power sound (off by default): Star Power puts your instrument through Guitar Hero
    World Tour's echo, reverb and high pass instead of the venue's reverb. Two more settings in ghwor.toml
    raise it: ghwor_star_power_reverb_send_db (dB added to its send, 0 by default) and
    ghwor_star_power_reverb_multi_preset (true: World Tour's settings for several players, a large reverb
    with no echo, for one player too).
  - Tools: Game debug menu (off by default): the debug menu its developers used,
    in the main menu and the pause menu (its texts in English; Unlock All and Add 100 Quickplay Stars change
    your save). Debug keys (off by default): F3, F4 and ` open the developer's windows in the game (frame
    times, settings, console).
  - Custom textures (NativeXRenderer only, no launcher row): an image in the "textures" folder next to
    GHWoRRecomp.exe, named by a texture's hash (16 hexadecimal digits, then anything; .png, .jpg or .jpeg;
    subfolders too), replaces that texture. The note highway's is 38E266C86DB5FC0C (512x1024; it repeats
    along the highway, so its top and bottom should join), for example "38E266C86DB5FC0C my highway.png".
    To find others, add to ghwor.toml native_x_renderer_texture_log = true (each texture's hash in the log)
    or native_x_renderer_texture_dump = true (each one as a DDS file in texture_dump). The
    Highway's pictures win over this folder for the highway.
  - Packs: the community's mods, each a folder of files the game reads in place of its own (your game
    files are never changed). Add mod... takes a mod's .zip, or its mod.toml for a folder (you can also
    drop either on the window); a newer version replaces the one installed once you say so. Each mod has
    its switch, and applies from the game's next start; a mod made of patches is prepared once, as you
    switch it on, from your own game files (it needs the files it was made for). When two mods on replace
    the same file, the one whose folder comes later by name wins. Delete (or X) removes a mod and all its
    files, once you confirm. Open folder shows the Mods folder (in the game's user data folder). Online, a
    mod may not work with players who do not have it.
- Custom (what the community made):
  - Characters: the custom characters of Guitar Hero World Tour: Definitive Edition. Choose... the folder
    that holds your mods (unpacked: each a folder with its character.ini, at any depth), then Import. Each
    row shows the mod's author and version and whether it is in the game; the preview at the right draws the
    chosen one in 3D (it turns by itself; drag it with the mouse). Lists: the button with the "+" on a row (or X)
    moves a character to a list of your own or makes a new one; A on a list's name renames, moves or deletes
    it. Subfolders holding two or more characters become lists when you import. In the game each list is a
    group of "Choose a rocker" and the Rocker Creator; characters in no list are under GHWT:DE. A mod that
    cannot be converted shows "Not compatible" and why. Their hair and clothes do not move, and characters
    with very different proportions may animate oddly. Online, players without the character see a random
    rocker.
  - Songs: your Clone Hero, Rock Band and GHWT: Definitive Edition songs, read from the folders you choose.
- Settings:
  - Display: the monitor, fullscreen, borderless or window, the resolution, the image format (fill a screen
    wider than 16:9, where the stage is seen wider while the note highway, the HUD and the menus stay 16:9
    in the center, or keep 16:9 with bars). Smoothness: the frame rate, 60 FPS (original), and 72, 75, 90, 100, 120,
    144, 160, 165 or 240 FPS (experimental; the songs keep their speed and stay in sync at every frame rate), and 300,
    360, 480 or Unlimited (experimental, with V-Sync off: with V-Sync on the game runs at your monitor's rate), V-Sync (on by default: no tearing, and no extra delay; leave it on with a G-Sync or
    FreeSync monitor too), and Venue at the full frame rate (off by default): the game draws its venue and its
    band in turns, each at half the frame rate (30 times a second on the console), while the note highway uses
    the full rate; on, the whole scene is drawn in every frame, for about twice the work for the processor and
    the graphics card: at 160 FPS even a fast PC can drop to about 130 in busy songs, while 120 FPS or lower
    leaves it room.
  - Graphics: the renderer and the graphics card. NativeXRenderer (the default) draws the game natively with
    Vulkan; Xenos emulates the Xbox 360 GPU instead (DirectX 12 or Vulkan): choose it if something looks wrong
    with NativeXRenderer, and tell us where. Graphics card: on a PC with two (a laptop's integrated and
    dedicated ones), the one the game draws with. Upscaling: AMD FSR 1 or NVIDIA NIS, down to 360 lines on a
    1080p screen, or AMD FSR 3.1 and NVIDIA DLSS, which rebuild the 3D from several frames (DLSS with its
    Transformer model, Transformer K, the first Transformer model in every mode, lighter in Performance and
    Ultra Performance, or the lighter CNN); under it its quality, the internal resolution the game is drawn at
    (down to 360 lines), and "Lower resolution for": the stage, the band and the crowd only, keeping the note
    highway, the HUD and the menus at the screen's resolution, or the whole image, the lightest. Two more
    switches there, each shown where it does something. Screen effects before the upscaler (off by default):
    with DLSS, DLAA, FSR 3.1 or a lower resolution on the 3D scene only, the glow and the blurred backgrounds
    are drawn at the upscaler's input resolution, faster at a high resolution and a little softer. Even frame
    times with DLSS (off by default): DLSS runs at the start of the next frame, so the venue's frames take
    about the same time, and the venue shows a pair of frames later (the note highway and the HUD are not
    delayed); DLSS upscaling only, not with DLAA, frame generation or the venue at the full frame rate. Image:
    antialiasing, sharpness, anisotropic filtering, the shadows' quality (up to four times the original
    resolution), Ambient occlusion (Original, the game's own; Low to Ultra, soft shadows in the corners and folds
    of the whole scene, the band included, for some work of the graphics card) and Texture detail (the venue's
    textures half a level or a whole one sharper; with DLSS or FSR 3.1, Extra texture detail adds one more).
  - Effects: the game's screen effects (bloom, depth of field, color correction, film grain, vignette), each
    on by default; off, the grain goes with the color correction.
  - Audio: the output device (Windows default, or another one), the channels (Automatic: 5.1 on surround
    speakers, stereo on the rest; 5.1; Stereo; Mono: the same sound on both sides; the game is told its speakers,
    and the notes' timing stays the same with each), the volume (0 to 200 %: above 100 % the game is louder than its own
    mix and its loudest moments can distort), mute while another window is in front, and Low latency audio
    (off by default): the game takes your audio device in exclusive mode and the sound comes sooner (about
    55 ms on a USB audio interface); other programs cannot play on that device while the game runs.
    Calibrate the audio again after changing it.
  - Game: the launcher's language and the game's (English, French, German, Italian or Spanish; the game
    has no language menu of its own). Skip the intro videos (off by default): at the start the logos end as
    soon as the game has loaded and the intro movie is not played, so the main menu comes sooner.
  - Online (experimental): online play with your Steam friends (see ONLINE PLAY).
  - Updates: the launcher checks for a new version when it starts (you can turn that off) and installs it
    for you, keeping your saves, settings and game files. Get beta versions (off by default) offers the betas
    too. Play shows a new version as a button when there is one.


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
1. In the launcher's Settings > Online, turn on Online play, on every PC (Through Steam turns on with it).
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
- Downloadable content: Guitar Hero 5's packages add their songs to Quickplay+; Warriors of Rock's own
  packages and the community's are read, but their songs have not been played yet. The community's custom
  songs need its "GH:WoR Customs Database" package in your DLC folder too: without it the number of songs can
  change from one start to the next.
- The first time an effect appears, it may show up a few frames late.
- Xbox One guitars (PDP Riffmaster, PDP Jaguar, Mad Catz Stratocaster) have not been played with yet: tell us
  how yours goes, with the game's latest log.
- The music store, leaderboards and Rock Record needed Activision's servers, which are gone.


MORE INFORMATION

{MORE_INFO}

GHWoRRecomp's own code is under the GNU GPL version 3 (LICENSE). It is built on the ReXGlue SDK and other
components under their own licenses: see THIRD_PARTY_NOTICES.md and the "licenses" folder.
