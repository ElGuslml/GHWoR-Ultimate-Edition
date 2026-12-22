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

**Not tried on the hardware:** both fixes wait for the reporters' tests.
