# The player's own songs: the files read

**What it does.** The launcher's Custom > Songs reads, in the folders chosen there:

- Clone Hero's folders: `notes.chart` or `notes.mid`, with their audio in `.ogg`, `.opus`, `.mp3` or `.wav` (one file or
  one per instrument). When a song has the same file in two formats, the `.ogg` is used.
- Clone Hero's single-file songs, `.sng`.
- [Rock Band's packages](rock-band-songs.md).

**How.** The audio is never copied nor converted. The launcher measures it, and the game decodes it where it is while the
song plays, inside a `.sng` too. Both use the same reader, the launcher's `audio_file.h`: stb_vorbis, libopus's decoder
and dr_libs. A file's format is told by its contents, not by its name.

**Not read.** A damaged file, or audio in another format: listed under "Can't be used" with the reason.
