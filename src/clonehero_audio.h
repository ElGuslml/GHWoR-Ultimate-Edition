// ghwor - a Clone Hero song's audio as the game's song banks, made while the game reads them (local_docs/132).
//
// The game's song player opens four banks per song, data\music\<name>_1/_2/_3/_preview.fsb.xen: FSB4 files with one
// "multichannel sound", the instruments' stereo pairs interleaved (_1 kick, snare, toms, cymbals; _2 guitar,
// bass / rhythm, vocals; _3 the band, crowd; the preview one pair), encrypted with a key made from the file's name
// (GH5's scheme, the loader's scheme 0). Ours carry 16-bit PCM decoded from the song's own files (RecompLauncher's audio_file.h: Ogg Vorbis, Opus, MP3 or WAV)
// at each read: nothing is converted or stored, a bank exists only as what the game reads of it.
#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "span_file.h"  // RecompLauncher's

namespace rex::filesystem {
class IFileReader;
}

namespace clonehero_audio {

using launcher::FilePart;
using launcher::FileSpan;

// What a channel of a Rock Band song's audio adds to the two sides of the pair it plays in.
struct MixChannel {
  int channel = 0;
  float left = 0, right = 0;
};

// A Rock Band song's audio (local_docs/137): one Ogg Vorbis with every instrument's channels, inside the player's
// package, and the channels of each stem.
struct PackageAudio {
  std::filesystem::path path;
  uint64_t size = 0;  // the package's when the launcher read it
  std::vector<FilePart> parts;
  std::map<std::string, std::vector<MixChannel>> mixes;
};

// A song's audio files by Clone Hero's stem names (song, guitar, bass, rhythm, keys, vocals, vocals_1, vocals_2,
// drums, drums_1..4, crowd, preview).
struct SongAudio {
  std::map<std::string, FileSpan> stems;
  PackageAudio package;  // a Rock Band song's, instead of them (no path: none)
  bool empty() const { return stems.empty() && package.path.empty(); }
  uint32_t preview_start_ms = 0;
  // Measured by Measure: the rate of the files (the first one's) and the longest one's length in frames.
  uint32_t rate = 0;
  uint64_t frames = 0;
  // The gain applied to every file, in dB: the library's (gain_db=, the launcher's measure), else Measure's estimate
  // that brings the song to the game's own level (kTargetLoudnessDb).
  float gain_db = 0.0f;
  bool gain_given = false;
};

// The loudness (the median RMS of the loud half-seconds) at which a file plays as loud as the game's own songs in
// play: measured in songs, five of WoR's at -20.6 to -21.5 LUFS from the PC's output against Clone Hero's at -29.7 and
// -30.0 with -27 here (local_docs/132, section 16).
constexpr float kTargetLoudnessDb = -18.0f;
// The game plays the song list's previews quieter than its songs: what the preview bank takes off a song's gain.
constexpr float kPreviewTrimDb = -9.0f;

// The banks: 1, 2, 3 and the preview.
enum class Bank { k1, k2, k3, kPreview };

// A library's lines: "<offset>+<size>,..." and "<channel>:<left>:<right>,...".
std::vector<FilePart> ParseParts(const std::string& text);
// "<hex bytes>".
std::vector<uint8_t> ParseMask(const std::string& text);
std::vector<MixChannel> ParseMix(const std::string& text);

// The files opened once for their rate and length; false when none opens. A file of another rate than the first is
// left out (a warning).
bool Measure(SongAudio& audio);

// A bank's size in bytes, and a reader of it (its name, e.g. "ch_test_1", gives the key).
uint64_t BankSize(const SongAudio& audio, Bank bank);
std::unique_ptr<rex::filesystem::IFileReader> OpenBank(const SongAudio& audio, Bank bank, const std::string& name);

// The key of a bank named `name` (GH5's scheme: 32 rounds over the name's characters' QBKeys; local_docs/97).
std::string BankKey(const std::string& name);

}  // namespace clonehero_audio
