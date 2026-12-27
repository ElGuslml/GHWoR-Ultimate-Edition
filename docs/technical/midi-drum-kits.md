# MIDI drum kits

**Symptom:** an electronic drum kit (an Alesis Nitro, Surge, Command...) is connected by USB and neither the launcher nor
the game sees it.

**Cause:** its module is a MIDI input, not a controller.

**What was done** (SDK change next-19, `hid.sdl.midi_drums`; off by default, no input is looked at until the player turns
a kit on):

- **The SDK reads the kit** (`src/hid/sdl3/midi_input.cpp`, WinMM) and gives it to SDL as a virtual controller of the drum
  kit type, with an Xbox 360 Guitar Hero kit's buttons and velocities (`midi_drums.cpp`). From there it is a controller as
  the others.
  - The game reads each lane's button and its strength, 0 to 127, the same scale as a MIDI note's velocity: green A and the
    low byte of the left stick's Y, red B and its high byte, yellow Y and the right stick's X (low), blue X (high), orange
    RB and the right stick's Y (low), the pedal LB (high). The left stick's click held is the kit's sign.
  - A module sends a note's end at once, so a hit is held 20 ms and its button is up at least 17 ms before the lane's next
    one: a frame at 60 FPS sees both. Two hits of a lane within 30 ms are one, and a hit weaker than `least` (10) is left
    out.
  - An input is looked for once a second, on a thread of its own: a kit may be connected, or come back, at any time.
- **The kit plays with the keyboard.** It has no D-pad, Start or Back, and its pads cannot stand for them: blue and yellow
  have functions of their own in the menus. The kit takes user 0 as it connects (the controller there takes its place), the
  keyboard's pad stays with it, and the game is told of one drum kit whichever of the two was used last
  (`PadDevice::with_keyboard`). In a song the keyboard keeps the menus' keys, for the pause.
- **The launcher** (Controls) lists each MIDI input. Its page has a row for each piece with the color it plays; hitting a
  pad goes to its row, and a note of no known piece gets a row of its own. It has the input open only while its page shows,
  and closes it before the game starts: on Windows 10 one program at a time can have it.

**The notes to begin with** (General MIDI's numbers, as most modules send them):

| Color | Notes |
|---|---|
| Red | 37, 38, 40 (snare) |
| Yellow | 22, 23, 26, 42, 46 (hi-hat) |
| Blue | 48, 50 (tom 1) |
| Green | 39, 41, 43, 45, 47, 58 (toms 2 to 4) |
| Orange | 49, 51, 52, 53, 55, 57, 59 (crashes and ride) |
| Pedal | 33, 35, 36 |
| None | the others, the hi-hat's pedal (44) among them |

The launcher writes only what differs: `midi_drums = "Alesis Nitro:45=blue,least=15"`.

**The log** has what a report needs: the MIDI inputs connected, the kit opened or why not, each note the first time it is
heard with what it plays, and each note's count and greatest strength when the kit goes away or the game ends (lines with
`[midi]`).

**Checked** with a pretend MIDI input (a test's `winmm.dll`), in the game and in the launcher: each piece on its lane in a
song, Star Power with the two cymbals at once, the pause, the kit taken out and put back, a controller connected first, an
input another program has. With a real kit: the players' test to come.

**Turning it off:** Controls, the kit, "Play drums with it" off; or `midi_drums = ""`.
