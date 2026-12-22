# A controller plays as in Guitar Hero III

**Before.** Warriors of Rock gives a plain controller the vocals, so this port reports every controller as a guitar.
A controller then played as an Xbox 360 guitar does: frets on A, B, Y, X and LB, strumming on the D-pad. On a
controller that is awkward, since the thumb that strums is also needed for the frets.

**Now** (SDK change 112, `gamepad_guitar_layout = "gh3"`, the default). In a song, a controller plays as it did in
Guitar Hero III, which had a layout of its own for one, and **the game itself plays it**: Guitar Hero III's controller
code is still in Warriors of Rock (World Tour's engine kept it), unused while the game takes a controller for a guitar.
Seven hooks make the gameplay take it for a controller (`src/controller_layout.cpp`): the frets and their strum, the
note-hit rules, Star Power, the whammy bar and the frets lit on the highway. The menus and the lobby still see a
guitar, so the controller can choose one. GH III's code was read through Guitar Hero: Aerosmith's recompilation.

| | Controller |
|---|---|
| Green, red, yellow, blue, orange | LT, LB, RB, RT, A |
| Strum | None: pressing a fret plays (a chord's second fret a frame later still makes the chord: the game's own tolerance). Releasing a fret never plays. |
| Open note (bass) | B |
| Star Power | The D-pad (any direction) or Back |
| Whammy bar | Either stick, by how far it is pushed from the centre |
| Tilt | None |
| Pause | Start |

**Chords and extended sustains.** As in Guitar Hero III, a chord counts only once its frets have been let go since
the last note hit, so a chord held on into the next one does not count. Guitar Hero III asked for every fret to be let
go. Warriors of Rock also has extended sustains: a long note held while a chord is played over it. Guitar Hero III's
rule never counted those chords, because the held fret was never let go. Three more hooks ask only that the chord's
own frets were let go. A guitar's chord already leaves a sustained fret out, and so does the controller's now.

Keeping the long note was a second problem. When only some of the current note's frets are held, the game ends the
whole sustain, the long note under it too. A guitar keeps the chord held and strums it again. A controller has to let
the chord go and press it again, and a trigger and a button are never let go in exactly the same frame. That one frame
ended the long note. On the controller, while an earlier note still sustains, holding some of the current note's frets
counts as holding all of them. A fret that is let go ends its own sustain, and the long note goes on. Pressing a fret
that is not in the note still ends everything.

**In the menus and the pause menu** nothing changes: A selects, B goes back, and the D-pad moves.

**Not affected:** real guitars and drum kits, a controller or the keyboard set to Drums or Vocals, and a controller
whose whammy bar was calibrated in the launcher (the SDK takes it for a guitar).

**The launcher** (3.23): each controller playing guitar has a **Play style** selector on its Controls page, its own
(SDK change 115, `gamepad_device_guitar_layout`): **Controller · GH III** (the default) or **Guitar · Xbox 360**. As a
controller, the strum switch and the whammy bar's and tilt's rows are hidden, and the page has two groups:
- **In a song**: the five frets, the open note, Star Power and the whammy bar. Each can go on up to two of the
  controller's buttons, triggers, D-pad directions or sticks. A whammy bar on a button is either all the way or not at
  all. These are the SDK's `gamepad_song_binds` (change 113), used only while a song plays.
- **Navigation**: the Xbox 360 buttons of the menus and the pause menu, as before. An orange fret moved to Triangle
  leaves the menus' Accept where it was.

**Playing as a guitar:** **Guitar · Xbox 360** on that controller's page: it plays as an Xbox 360 guitar again, as
before this layout. That is the choice for a guitar that Windows sees as a controller (a PlayStation guitar through an
adapter), while another controller keeps Guitar Hero III's layout. `gamepad_guitar_layout = "guitar"` in `ghwor.toml`
makes every controller not named in `gamepad_device_guitar_layout` play as a guitar.

**Before the hooks** the SDK imitated the layout from outside the game. It strummed on a release and waited 20 ms to
group a chord, so chords sometimes strummed once too often. That emulation is gone.

**Status:**
- Checked in the game with a virtual Xbox 360 controller and the hooks:
  - A lit the orange fret (the guitar's code would light the green one).
  - LT and RB lit the green and yellow frets.
  - A note played by pressing its fret alone.
- Checked in the launcher: the play style selector (each controller its own), and both lists of buttons.
- Gustavo played it with a DualSense: "almost as in GH III". A chord over an extended sustain never counted, and
  pressing it again ended the long note. Both are fixed as above, and he checked them in the same song.

## The keyboard (2026-11-23)

**Now also the keyboard** playing guitar (SDK change 125, `keyboard_guitar_layout = "gh3"`, the default in
`src/startup.cpp`; GH Warriors of Rock Launcher's Keyboard page, **Play style**). In a song the game plays the
keyboard with the same controller code and the same hooks, so the chord and sustain rules above hold for it too.

| | Keyboard (the launcher's default keys) |
|---|---|
| Green, red, yellow, blue, orange | D, F, J, K, L (the keys of the guitar's frets, whatever they are) |
| Strum | None: pressing a fret key plays. The arrows (the guitar's strum) do nothing in a song |
| Open note (bass) | The right bumper's key (3 by default; free to choose on the Keyboard page) |
| Star Power | Space or Backspace (Back's keys) |
| Whammy bar | The right arrow (the right stick's key), all or nothing |
| Pause | Enter |

The menus and the pause menu keep the keys as they are (the arrows move, D confirms). The strum switch on the Keyboard
page is hidden on this layout (there is nothing to strum). **Off:** Play style **Guitar · Xbox 360** on the Keyboard
page, or `keyboard_guitar_layout = "guitar"`: the arrows strum again, as before.

**Between two songs of a list** (2026-12-22): at the results the green key (D) did nothing and the orange one (L) went
on. The next song is loaded behind them and its players are already updated, which our test took for a song being
played, so the keys were the song's. The game holds that song's clock (`$songtime_paused`) until the player goes on:
while it does, the menus' keys act (`src/keyboard.cpp`), on every system. The same test decides for controllers.
Checked on macOS with keys sent to the game (Again, Aqualung): green goes on, blue and red open and close the detailed
stats, and in the second song D is green and L orange again, also after a pause. Not tried: Windows, a controller.

**Status:** built; a short check with keys sent to the game (Quickplay+, one song): the log's "[controller layout]
port 0: a controller (or the keyboard) on Guitar Hero III's layout" at the song's start, notes hit by fret keys alone
(the multiplier at x2), 0 errors. Gustavo played a song with the keyboard on it (2026-11-24): "todo perfecto", 0
errors (RecompLauncher 3.33.0).

## In a song and in the menus apart (GXNova, 2026-12-11)

Every controller and the keyboard that play guitar or drums now have buttons (keys) for songs apart from the menus'
(`hid.song_binds_every_instrument = true` in `src/startup.cpp`; GH Warriors of Rock Launcher's Controls page, In a
song / In the menus). A real guitar or drum kit keeps its own list; a controller that sings keeps the menus' layout.

- **Auto strum** (the play style's place): on, Guitar Hero III's layout above (the game's own controller code, a fret
  pressed plays); off, `gamepad_guitar_layout` / `keyboard_guitar_layout = "strum"`: the song's buttons play an Xbox
  360 guitar's controls, strummed with **Strum up** and **Strum down** (by default A, B, Y, X and LB with the D-pad's
  up and down: a guitar through an adapter plays like this). The game's hooks act only with it on.
- **Drums**: a controller or the keyboard playing drums has its pads, kick and Star Power for songs
  (`hid.sdl.gamepad_drum_song_binds`, `hid.keybind_drum_*`).
- **Whammy bar on a button or key**: it swings between 55 and 100 % while held, so the game counts it moving on a
  sustain (held still it only bent the note). A controller's bar and tilt may also be an axis calibrated in the
  launcher (a guitar through an adapter, a DualSense's accelerometer); the tilt may be a button.
- The keyboard's song keys are `hid.keybind_song_*` (`keybind_song_only = true`, written by the launcher).

**Off:** `song_binds_every_instrument = false` (only Guitar Hero III's layout has buttons for songs, as before).
**Checked** (2026-12-11, the keyboard and a virtual Xbox 360 controller in Quickplay+): Guitar Hero III's layout with
the menus' keys; strummed with keys of its own (G green, H yellow; D, the menus' A, no longer a fret); a controller
strummed (A green, Y yellow, LB orange, LT nothing). Not checked: drums, the whammy's swing by ear, a whole song.
