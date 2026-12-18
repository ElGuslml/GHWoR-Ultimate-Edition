# Your own songs: scanning again

**Symptom.** Scan again converted every song of a large library again after a launcher update, reading all of its
audio. A library of ~2,000 songs on a hard disk took a long time, even when only the chart converter had changed.

**Cause.** Each song had one stamp, made from the converter's version and its files. Any converter change made every
song "changed", and a rebuild always read the whole audio to measure its length and loudness.

**Fix** (the launcher's Custom > Songs, `local_docs/168`):
- Each part of a song keeps its own version in library.txt: `chart_files`, `audio_files`, `converter`, `rock_band`
  and `audio_measure`. When only the converter changed, the notes are converted again and the audio's numbers
  (`rate`, `frames`, `channels`, `gain_db`, `loudness`, `limit`) are taken from the song's block. No audio file is
  opened.
- Scan again shows a window first. It counts what changed by reason and by folder, with the time each would take on
  this PC. Only what is ticked is converted, and the rest is offered again at the next scan.
  - Not ticked by default: a newer converter, a newer audio measure, and the songs left out before.
- The speed is measured at each scan, per drive (`scan_rates.txt`), and the scan shows the time left.
- A cancel keeps the songs already converted.
- Also in the launcher:
  - A folder's menu: scan that folder again.
  - A playlist's menu: scan that playlist again.
  - A song's panel: convert it again, its notes only or its audio too.
  - A song left out: try it again.

A library of before is recognized by its stamps and nothing is converted for it. On the developer's PC, 1,996 songs on
two hard disks took 61 s with a new converter, and every song's pak came out the same byte for byte.

**How to turn it off.** Tick every reason in the window to convert everything, as before.
