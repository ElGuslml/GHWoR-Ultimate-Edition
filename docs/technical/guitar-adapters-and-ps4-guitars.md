# Guitars through adapters, and PS4 / PS5 Rock Band guitars

## A Wii guitar through a raphnet adapter (issue #19)

**Symptom.** Windows sees the adapter's buttons, but the launcher's Controls page does not list it, and the game does
not play it.

**Cause.** SDL, which reads the controllers, needs a mapping for a device it does not know. The game read
`gamecontrollerdb.txt` next to `GHWoRRecomp.exe` (the SDK's `hid.sdl.mappings_file`), but no release shipped one, and
the launcher did not read it. Its strum also came on buttons that the mapping did not put on the D-pad, and the D-pad
could not be assigned again.

**Fix.** A release ships `gamecontrollerdb.txt` with the raphnet Wii adapters' guitar mapping (AletheiaXeno's, from
the issue) and the raphnet PlayStation adapter's. The launcher reads it, and the updater installs it only when there is
none, so a player's own edits stay. (In the macOS app the shipped file is in `Contents/Resources`, and a player's own
goes in `~/Library/Application Support/ghwor`. The shipped lines are for Windows only.) In Controls, the D-pad's four directions can be assigned like any button
(`hid.sdl.gamepad_device_remap`'s `dpup`, `dpdown`, `dpleft` and `dpright`), and so can the strum in a song.

**If the strum does nothing.** Open `joy.cpl`, see which buttons light up when you strum, and assign Strum up and
Strum down (and the D-pad's up and down for the menus) to them in Controls.

## PS4 and PS5 Rock Band guitars (issue #23)

**Symptom.** The Mad Catz Stratocaster and PDP Jaguar (with their USB dongles), the PDP Riffmaster and CRKD's guitars
in PS4 or PS5 mode: the tilt did not work as Guitar Hero's, and the pickup selector could act as the tilt.

**Cause.** SDL 3.4 reads them as guitars, with the frets, the strum and the whammy bar where an Xbox 360 guitar has
them, but it puts the pickup selector on the right stick's Y (Guitar Hero's tilt axis) and the tilt on the
accelerometer.

**Fix.** The SDK plays them as Xbox 360 guitars: the tilt comes from the accelerometer (level at 0, tilted from about
four fifths of the way), and the pickup selector, the right shoulder and the left trigger are left out, as for the
Xbox One guitars. A calibration in Controls (Tilt) still wins.

### The Stratocaster's dongle not listed at all (issue #23, after 2.0.0)

**Symptom.** With 2.0.0 the Mad Catz Stratocaster's dongle (USB 0738:8261) was still missing from Controls; with a
mapping line of the player's own only the frets answered.

**Cause.** SDL's PS4 driver takes a controller of another vendor than Sony's only if its list names it or Sony's
third-party feature report answers. The dongle does not answer, so SDL left it to DirectInput: a joystick with no
gamepad mapping, which neither the game nor the launcher lists. Through DirectInput the strum is a hat (not buttons),
and the whammy bar and tilt, in bytes the report's description does not name, never arrive.

**Fix.** The game and the launcher name the PS4 Rock Band guitars' IDs as PS4 controllers for SDL before its gamepads
start (`SDL_HINT_GAMECONTROLLERTYPE`; an entry of the player's own for one of them is kept): the Stratocaster's,
Jaguar's and Riffmaster's dongles, and CRKD's Gibson SG. SDL's PS4 driver then reads its buttons and D-pad; the SDK plays
it as an Xbox 360 guitar (frets on Cross, Circle, Triangle, Square and L1; strum on the D-pad; L3, which the solo frets
hold, left out) and reads its whammy bar and tilt from the guitar's own reports (bytes 44 and 45, through a second HID
handle): the tilt level at 0 and tilted from about four fifths of 0xD0. The launcher lists it as a guitar. A joystick
SDL cannot map is now logged with its IDs, GUID and path.

**Not tried on the hardware:** these fixes wait for the reporters' tests.
