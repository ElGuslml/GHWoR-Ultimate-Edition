# Importing Guitar Hero II, III and Aerosmith songs

These findings came from porting GHWoR: Ultimate Edition 2.2.0 to PS5. They describe the
[PS5 implementation](https://github.com/gangouskhan/GHWoR-PS5/releases/tag/v1.1.0).
The PC build and its defaults are unchanged.

## Getting the songs into Quickplay+

The three older Xbox 360 discs predate the song layout used by the later imports. The PS5 port
converts each chart to GXNova's `CustomSong`, builds a `CustomSongPak` and registers it through
the existing custom song provider. Each disc gets its own `library.txt` and Quickplay+ heading.
A stable ID made from the source prefix and the song key keeps scores associated with the
same entry across reimports.

| Disc | Entries | What mattered during conversion |
| --- | ---: | --- |
| [Guitar Hero II][midi] | 74 | Read the MIDI tempo map and the original multichannel Vorbis stream. When the second part requires the co-op arrangement, select its chart and audio together. The reader checks for a specific retail disc layout. |
| [Guitar Hero III][qb] | 73 | Read the QB chart and use the DAT names to find the corresponding FSB streams. Match the co-op flag on both sides. The three battles play as ordinary songs. |
| [Guitar Hero: Aerosmith][qb] | 42 | Check catalog entries against the files present on the disc. Skip stale GH III references, the test entry and the credits duplicate. Keep both distinct Joe Perry arrangements. |

The 189 entries have guitar and bass or rhythm parts from Easy through Expert. Stage cues are
generated and difficulty bars are estimates. There are no playable drum or vocal charts.
See the [importer][import] and [provider changes][library] for how the parts reach Quickplay+.

## Why GH II needed a shared decoder

On PS5 we heard intermittent pops during steady playback, sometimes disappearing after a
pause or restart. The backing and instrument banks read the same Vorbis stream at different
positions. The game requests bytes. A read ending partway through a 12-byte instrument
frame makes the next request overlap by one frame. Seeking the decoder for that overlap
can reread a whole Vorbis page.

The [first fix][overlap] kept the last decoded block for overlapping reads. The
[read-ahead worker][worker] then let both gameplay banks share one decoder with independent
read positions. It indexes interleaved samples by absolute source frame. At 44.1 kHz, 64 blocks
of 8,192 frames hold about three seconds ahead and nine seconds behind. Previews use an
independent reader. If the worker cannot start, both banks fall back to synchronous reads.

## What to check on PC

Start with `Source::Read` and `MixSource` in [clonehero_audio.cpp](../../src/clonehero_audio.cpp).
Compare two readers against a linear decode, including split frames, a short rewind, a restart
and a seek after EOF. Count initial buffering separately from waits during playback.
The [split-frame test][split] and [shared-reader tests][tests] use synthetic input. On the Linux host, all 74
GH II songs decoded to their original frame counts when read by both banks together.

The PS5 worker accepts up to six source channels. Profile wider packages separately before
applying it to other libraries. No Windows gameplay measurements were taken.

[midi]: https://github.com/gangouskhan/GHWoR-PS5/blob/v1.1.0/src/gh2_midi.cpp
[qb]: https://github.com/gangouskhan/GHWoR-PS5/blob/v1.1.0/src/gh3_disc.cpp
[import]: https://github.com/gangouskhan/GHWoR-PS5/blob/v1.1.0/src/legacy.cpp
[library]: https://github.com/gangouskhan/GHWoR-PS5/blob/v1.1.0/patches/game-song-libraries.patch
[overlap]: https://github.com/gangouskhan/GHWoR-PS5/blob/v1.1.0/src/legacy_audio.cpp
[worker]: https://github.com/gangouskhan/GHWoR-PS5/blob/v1.1.0/src/gh2_stream.cpp
[split]: https://github.com/gangouskhan/GHWoR-PS5/blob/v1.1.0/tests/legacy_audio_test.cpp
[tests]: https://github.com/gangouskhan/GHWoR-PS5/blob/v1.1.0/tests/gh2_stream_test.cpp
