# The calibration from -1000 to +1000 ms

**Status: played (2026-12-20, branch `feat/lobby-choices`): the range and the 10 ms steps; the pill and the lyrics left out of the screen built after it.** Always on.

## Symptom

The game's calibration screen stops at 200 ms of audio lag and 200 ms of video lag, and it never goes below 0. Some
setups need more (a TV that processes the picture, Bluetooth audio, a capture chain). Others need a negative value.

## Cause

The limits are only in the game's scripts:
- `ui_calibrate_lag_change`: the arrows on the menu.
- `calibrate_highway_change_lag`: the arrows while the highway plays.
- `calibrate_lag_calc_avg`: the automatic calibration ("calibrate with notes"). It took any average below its threshold
  as 0, every negative one too, and kept at most 200.

The save holds the two values as they are. `get_lag_values` and every script that uses them apply them without a
bound. The game stores the video lag negative and shows it positive.

## Fix

`src/imported_scripts.cpp` ("The calibration's range") patches the three scripts when the game loads them:
- Both values go from -1000 to +1000 ms. A step past the end stops at it.
- Holding the orange fret moves 10 ms a step instead of 1: strum up or down with it held. On a controller it is LB, on
  the keyboard the orange key. The script `ghwor_calibration_step` reads the held frets of the device that is
  calibrating (`GetHeldPattern`, orange is bit 1).
- The automatic calibration gives 0 only within its threshold on either side, and any value from -1000 to +1000.
- An orange pill among the screen's button helpers says so ("HOLD: 10 MS STEPS", in five languages:
  `ghwor_calibration_step_text`, made in `src/custom_settings.cpp`). It shows where the arrows change a value
  (`calibrate_highway_setup_button_helpers`: a value of the menu focused, the audio lag, the video lag).
- The lyrics on screen (`ghwor_show_lyrics`) are not made on the calibration screen. It plays its highway through
  `start_gem_scroller` too, and they ran there as if a song played (`src/lyrics.cpp`, `calibrate_lag_enabled`).

The developers' override (`override_audio_lag`, `override_video_lag`, clamped to 200 in `setup_user_option_tags`) is
never set and is left alone.

## What large values meet

- A song's start: with large values the transitions' arithmetic can start the song's clock past the music's start.
  Rule B of the song's start (`docs/technical/song-sync.md`) sets it back at the music's first play.
- The hit window band and the lyrics use the same offsets as the notes.

## Turning it off

Not a setting: values inside the game's own range behave exactly as before. To go back, set the calibration again
within 0-200.
