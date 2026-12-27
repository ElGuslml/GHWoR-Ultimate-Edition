// ghwor - a Clone Hero song's audio as the game's song banks, made while the game reads them (local_docs/132).
// clonehero_audio.h has the banks' layout.
//
// A bank (FSB4, little-endian as the game's own headers; the PCM samples little-endian too: big-endian samples
// played as white noise, probe P2):
//   0x00  "FSB4", 1 sample, the sample header's size (0x50), the data's size, version 0x00040000, mode 0, 24 zeros
//   0x30  the sample header: its size, "multichannel sound", the length in frames, the data's size, loop 0..end,
//         mode FSOUND_16BITS | FSOUND_MULTICHANNEL (the preview FSOUND_STEREO), the rate, volume 255, pan 128,
//         priority 128, the channels, distances 1.0 / 10000.0
//   0x80  the frames: the bank's channels interleaved, 16 bits each
// Every byte encrypted as GH5's banks are: enc = bitreverse(byte ^ key[offset % key length]).

#include "clonehero_audio.h"

#include "audio_file.h"  // RecompLauncher's
#include "loudness.h"    // RecompLauncher's
#include "guest_qb.h"

#include <rex/filesystem/file_system_error.h>
#include <rex/filesystem/file_system_provider.h>
#include <rex/logging/log_category.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <mutex>
#include <span>
#include <vector>

namespace clonehero_audio {
namespace {

namespace fs = rex::filesystem;

constexpr uint32_t kHeaderSize = 0x30;
constexpr uint32_t kSampleHeaderSize = 0x50;
constexpr uint32_t kDataStart = kHeaderSize + kSampleHeaderSize;
constexpr uint32_t kFsound16Bits = 0x00000010;
constexpr uint32_t kFsoundStereo = 0x00000040;
constexpr uint32_t kFsoundMultichannel = 0x04000000;
constexpr uint32_t kPreviewSeconds = 30;

// Each bank's stereo pairs, in the game's order: the Clone Hero stems that fill each (the first present).
std::vector<std::vector<const char*>> Pairs(Bank bank) {
  switch (bank) {
    case Bank::k1:
      return {{"drums_1", "drums"}, {"drums_2"}, {"drums_3"}, {"drums_4"}};
    case Bank::k2:
      return {{"guitar"}, {"bass", "rhythm"}, {"vocals", "vocals_1"}};
    case Bank::k3:
      return {{"song"}, {"crowd"}};
    case Bank::kPreview:
      return {{"preview", "song"}};
  }
  return {};
}

uint32_t Channels(Bank bank) { return uint32_t(Pairs(bank).size()) * 2; }

// The first frame of the preview in the song, and its length.
uint64_t PreviewStart(const SongAudio& a) {
  const uint64_t start = uint64_t(a.preview_start_ms) * a.rate / 1000;
  return start < a.frames ? start : 0;
}
uint64_t Frames(const SongAudio& a, Bank bank) {
  if (bank != Bank::kPreview) return a.frames;
  return std::min<uint64_t>(uint64_t(kPreviewSeconds) * a.rate, a.frames - PreviewStart(a));
}

void Put16(uint8_t* p, uint32_t v) {
  p[0] = uint8_t(v);
  p[1] = uint8_t(v >> 8);
}
void Put32(uint8_t* p, uint32_t v) {
  for (int i = 0; i < 4; ++i) p[i] = uint8_t(v >> (8 * i));
}

std::array<uint8_t, kDataStart> Header(const SongAudio& a, Bank bank) {
  std::array<uint8_t, kDataStart> h{};
  const uint64_t frames = Frames(a, bank);
  const uint32_t channels = Channels(bank);
  const uint32_t data = uint32_t(frames * channels * 2);
  std::memcpy(h.data(), "FSB4", 4);
  Put32(&h[4], 1);
  Put32(&h[8], kSampleHeaderSize);
  Put32(&h[12], data);
  Put32(&h[16], 0x00040000);
  uint8_t* s = &h[kHeaderSize];
  Put16(s, kSampleHeaderSize);
  std::memcpy(s + 2, "multichannel sound", 18);
  Put32(s + 32, uint32_t(frames));
  Put32(s + 36, data);
  Put32(s + 40, 0);
  Put32(s + 44, uint32_t(frames ? frames - 1 : 0));
  Put32(s + 48, kFsound16Bits | (bank == Bank::kPreview ? kFsoundStereo : kFsoundMultichannel));
  Put32(s + 52, a.rate);
  Put16(s + 56, 255);
  Put16(s + 58, 128);
  Put16(s + 60, 128);
  Put16(s + 62, uint16_t(channels));
  Put32(s + 64, 0x3F800000);  // 1.0
  Put32(s + 68, 0x461C4000);  // 10000.0
  return h;
}

uint8_t Reverse(uint8_t b) {
  b = uint8_t((b & 0xF0) >> 4 | (b & 0x0F) << 4);
  b = uint8_t((b & 0xCC) >> 2 | (b & 0x33) << 2);
  return uint8_t((b & 0xAA) >> 1 | (b & 0x55) << 1);
}

// An audio file read at frames: in order, a seek only when the game reads elsewhere.
class Source {
 public:
  explicit Source(const FileSpan& span) : file_(launcher::AudioFile::Open(span)) {}
  int channels() const { return file_ ? file_->channels() : 0; }
  uint32_t rate() const { return file_ ? file_->rate() : 0; }
  // Frames [first, first + count) in two channels, or in all of them; zeros past the file's end or without a file.
  void ReadStereo(uint64_t first, uint32_t count, float* out) { Read(first, count, out, 2, true); }
  void ReadAll(uint64_t first, uint32_t count, float* out) { Read(first, count, out, size_t(channels()), false); }

 private:
  void Read(uint64_t first, uint32_t count, float* out, size_t channels, bool stereo) {
    std::fill(out, out + channels * count, 0.0f);
    if (!file_) return;
    if (first != pos_) {
      if (!file_->Seek(first)) {
        pos_ = ~0ull;
        return;
      }
      pos_ = first;
    }
    pos_ += stereo ? file_->ReadStereo(out, count) : file_->Read(out, count);
  }

  std::unique_ptr<launcher::AudioFile> file_;
  uint64_t pos_ = 0;
};

// A package's audio, every channel decoded into a bank's pairs.
class MixSource {
 public:
  // `pairs`: each pair's channels.
  MixSource(const PackageAudio& audio, std::vector<std::vector<MixChannel>> pairs)
      : source_({audio.path, audio.parts, {}}), pairs_(std::move(pairs)) {
    for (std::vector<MixChannel>& pair : pairs_) {
      std::erase_if(pair, [&](const MixChannel& m) { return m.channel < 0 || m.channel >= source_.channels(); });
    }
  }
  // Frames [first, first + count): the pairs one after another in each. `out` holds zeros.
  void Read(uint64_t first, uint32_t count, float* out) {
    const size_t channels = size_t(source_.channels()), stride = pairs_.size() * 2;
    data_.resize(channels * count);
    source_.ReadAll(first, count, data_.data());
    for (size_t p = 0; p < pairs_.size(); ++p) {
      for (const MixChannel& m : pairs_[p]) {
        const float* in = data_.data() + m.channel;
        float* to = out + p * 2;
        for (uint32_t f = 0; f < count; ++f, in += channels, to += stride) {
          to[0] += *in * m.left;
          to[1] += *in * m.right;
        }
      }
    }
  }

 private:
  Source source_;
  std::vector<std::vector<MixChannel>> pairs_;
  std::vector<float> data_;
};

class BankReader final : public fs::IFileReader {
 public:
  BankReader(const SongAudio& audio, Bank bank, const std::string& name)
      : header_(Header(audio, bank)),
        key_(BankKey(name)),
        channels_(Channels(bank)),
        frames_(Frames(audio, bank)),
        gain_(std::pow(10.0f, (audio.gain_db + (bank == Bank::kPreview ? kPreviewTrimDb : 0.0f)) / 20.0f)),
        offset_(bank == Bank::kPreview ? PreviewStart(audio) : 0),
        rate_(audio.rate),
        limit_(launcher::loudness::EnvelopeGains(audio.limit)),
        name_(name) {
    if (!audio.package.path.empty()) {
      std::vector<std::vector<MixChannel>> pairs;
      for (const auto& names : Pairs(bank)) {
        std::vector<MixChannel>& pair = pairs.emplace_back();
        for (const char* n : names) {
          const auto it = audio.package.mixes.find(n);
          if (it == audio.package.mixes.end()) continue;
          pair = it->second;
          break;
        }
      }
      mix_ = std::make_unique<MixSource>(audio.package, std::move(pairs));
      return;
    }
    if (bank == Bank::kPreview && !audio.stems.contains("preview")) {
      // The preview file beside the song's, from its start; none: every stem but the crowd, at the preview's place.
      if (auto file = PreviewFile(audio)) {
        offset_ = 0;
        limit_.clear();  // the limiter's gains are by the song's frames
        pairs_.push_back(std::move(file));
        return;
      }
      for (const auto& [stem, span] : audio.stems) {
        if (stem != "crowd") mixed_.push_back(std::make_unique<Source>(span));
      }
      return;
    }
    for (const auto& names : Pairs(bank)) {
      std::unique_ptr<Source> file;
      for (const char* n : names) {
        const auto it = audio.stems.find(n);
        if (it != audio.stems.end()) {
          file = std::make_unique<Source>(it->second);
          break;
        }
      }
      pairs_.push_back(std::move(file));
    }
  }

  ~BankReader() override {
    REXLOG_INFO("[clone hero] {}: {} KB in {} reads, {:.0f} ms, the longest {:.0f} ms", name_, bytes_ / 1024, reads_, ms_,
                longest_ms_);
  }

  uint64_t GetSize() const override { return kDataStart + frames_ * channels_ * 2; }

  rex::Result<size_t> Read(std::span<uint8_t> buffer, uint64_t offset) override {
    std::lock_guard lock(mutex_);
    const auto started = std::chrono::steady_clock::now();
    const uint64_t size = GetSize();
    if (offset >= size) return size_t(0);
    const size_t n = size_t(std::min<uint64_t>(buffer.size(), size - offset));
    size_t done = 0;
    // The headers.
    while (done < n && offset + done < kDataStart) {
      buffer[done] = header_[size_t(offset + done)];
      ++done;
    }
    // The frames: whole frames decoded, the bytes asked for copied from them.
    const uint32_t frame_bytes = channels_ * 2;
    while (done < n) {
      const uint64_t data_at = offset + done - kDataStart;
      const uint64_t frame = data_at / frame_bytes;
      const uint32_t skip = uint32_t(data_at % frame_bytes);
      const uint32_t want = uint32_t(std::min<uint64_t>(kChunkFrames, (skip + (n - done) + frame_bytes - 1) /
                                                                          frame_bytes));
      const uint32_t count = uint32_t(std::min<uint64_t>(want, frames_ - frame));
      if (!count) break;
      // A read can end inside a frame: the next one starts in the frames decoded last, without a seek back.
      if (frame < decoded_first_ || frame >= decoded_first_ + decoded_count_) {
        Decode(frame, count);
        decoded_first_ = frame;
        decoded_count_ = count;
      }
      const size_t at = size_t(frame - decoded_first_) * frame_bytes + skip;
      const size_t bytes = std::min<size_t>(size_t(decoded_count_) * frame_bytes - at, n - done);
      std::memcpy(&buffer[done], &frames_bytes_[at], bytes);
      done += bytes;
    }
    for (size_t i = 0; i < done; ++i) {
      buffer[i] = Reverse(uint8_t(buffer[i] ^ uint8_t(key_[size_t((offset + i) % key_.size())])));
    }
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
    ms_ += ms;
    longest_ms_ = std::max(longest_ms_, ms);
    bytes_ += done;
    ++reads_;
    return done;
  }

 private:
  static constexpr uint32_t kChunkFrames = 8192;

  // preview.* in the folder of the song's files, at the song's rate; null when there is none.
  static std::unique_ptr<Source> PreviewFile(const SongAudio& audio) {
    if (audio.stems.empty() || !audio.stems.begin()->second.parts.empty()) return nullptr;  // none, or inside a .sng
    const std::filesystem::path folder = audio.stems.begin()->second.path.parent_path();
    for (const char* n : {"preview.opus", "preview.ogg", "preview.mp3", "preview.wav"}) {
      std::error_code ec;
      if (!std::filesystem::exists(folder / n, ec)) continue;
      auto file = std::make_unique<Source>(FileSpan{folder / n, {}, {}});
      if (file->channels() && file->rate() == audio.rate) return file;
    }
    return nullptr;
  }

  // Frames [frame, frame + count) of every pair into frames_bytes_, interleaved, little-endian.
  void Decode(uint64_t frame, uint32_t count) {
    samples_.assign(size_t(count) * channels_, 0.0f);
    if (mix_) {
      mix_->Read(offset_ + frame, count, samples_.data());
    } else if (!mixed_.empty()) {
      pair_.resize(size_t(count) * 2);
      for (const std::unique_ptr<Source>& stem : mixed_) {
        stem->ReadStereo(offset_ + frame, count, pair_.data());
        for (size_t i = 0; i < pair_.size(); ++i) samples_[i] += pair_[i];
      }
    } else {
      pair_.resize(size_t(count) * 2);
      for (size_t p = 0; p < pairs_.size(); ++p) {
        if (!pairs_[p]) continue;
        pairs_[p]->ReadStereo(offset_ + frame, count, pair_.data());
        for (uint32_t f = 0; f < count; ++f) {
          samples_[size_t(f) * channels_ + p * 2] = pair_[size_t(f) * 2];
          samples_[size_t(f) * channels_ + p * 2 + 1] = pair_[size_t(f) * 2 + 1];
        }
      }
    }
    if (!limit_.empty()) {  // the peak limiter (local_docs/155): the same gain on every stem, by the song's frame
      for (uint32_t f = 0; f < count; ++f) {
        const float g = launcher::loudness::EnvelopeGain(limit_, rate_, offset_ + frame + f);
        for (uint32_t c = 0; c < channels_; ++c) samples_[size_t(f) * channels_ + c] *= g;
      }
    }
    frames_bytes_.resize(samples_.size() * 2);
    for (size_t i = 0; i < samples_.size(); ++i) {
      const float s = std::clamp(samples_[i] * gain_ * 32768.0f, -32768.0f, 32767.0f);
      const uint16_t v = uint16_t(int16_t(std::lround(s)));
      frames_bytes_[i * 2] = uint8_t(v);
      frames_bytes_[i * 2 + 1] = uint8_t(v >> 8);
    }
  }

  std::array<uint8_t, kDataStart> header_;
  std::string key_;
  uint32_t channels_;
  uint64_t frames_;
  float gain_;
  uint64_t offset_;  // the preview's first frame in the song
  uint32_t rate_;
  std::vector<float> limit_;  // the limiter's gain per step, empty: none
  std::vector<std::unique_ptr<Source>> pairs_;
  std::unique_ptr<MixSource> mix_;  // a package's audio, instead of pairs_
  std::vector<uint8_t> frames_bytes_;
  std::vector<std::unique_ptr<Source>> mixed_;  // a preview of the stems together, instead of pairs_
  std::vector<float> samples_, pair_;
  uint64_t decoded_first_ = 0;  // the frames in frames_bytes_
  uint32_t decoded_count_ = 0;
  std::string name_;
  uint64_t bytes_ = 0, reads_ = 0;  // for the log
  double ms_ = 0, longest_ms_ = 0;
  std::mutex mutex_;
};

}  // namespace

std::string BankKey(const std::string& name) {
  std::string n;
  for (char c : name) n += char(std::tolower(static_cast<unsigned char>(c)));
  const size_t length = n.size();
  if (!length) return std::string(1, '\0');
  uint32_t x = 0xFFFFFFFF;
  std::string enc;
  for (size_t i = 0; i < 32; ++i) {
    x ^= guest_qb::QbKey(std::string(1, n[i % length]));
    enc += n[x % length];
  }
  std::string key;
  for (size_t i = 0; i < 31; ++i) {
    x ^= guest_qb::QbKey(std::string(1, enc[i]));
    x >>= (i & 3);
    const uint8_t b = uint8_t(x & 0xFF);
    if (!b) break;
    key += char(b);
  }
  return key.empty() ? std::string(1, '\0') : key;
}

namespace {

// The song's loudness in LUFS when its library gives no gain (a library of before the launcher measured it): every file
// decoded at 20 places across the song, half a second each, summed, through loudness.h's meter (an estimate; the
// launcher measures the whole song).
double Loudness(const SongAudio& audio) {
  constexpr int kWindows = 20;
  const uint32_t window = audio.rate / 2;
  if (audio.frames < uint64_t(window) * 2) return launcher::loudness::Meter::kSilence;
  std::vector<std::vector<float>> mix(kWindows, std::vector<float>(size_t(window) * 2, 0.0f));
  std::vector<float> pcm(size_t(window) * 2);
  for (const auto& [name, span] : audio.stems) {
    // As the launcher weighs them (loudness.h's StemWeightDb: the game's own level for each track).
    const double weight_db = audio.stems.size() == 1 ? 0.0 : launcher::loudness::StemWeightDb(name);
    if (std::isinf(weight_db)) continue;
    const float weight = float(std::pow(10.0, weight_db / 20.0));
    Source source(span);
    for (int w = 0; w < kWindows; ++w) {
      const uint64_t first = (audio.frames - window) * uint64_t(w + 1) / (kWindows + 1);
      source.ReadStereo(first, window, pcm.data());
      for (size_t i = 0; i < pcm.size(); ++i) mix[size_t(w)][i] += pcm[i] * weight;
    }
  }
  launcher::loudness::Meter meter(audio.rate, 2);
  for (const auto& m : mix) meter.Add(m.data(), m.size() / 2);
  return meter.Integrated();
}

}  // namespace

std::vector<FilePart> ParseParts(const std::string& text) {
  std::vector<FilePart> out;
  for (const char* p = text.c_str(); *p;) {
    char* end = nullptr;
    FilePart part;
    part.offset = std::strtoull(p, &end, 10);
    if (end == p || *end != '+') break;
    p = end + 1;
    part.size = std::strtoull(p, &end, 10);
    if (end == p) break;
    out.push_back(part);
    p = *end == ',' ? end + 1 : end;
  }
  return out;
}

std::vector<uint8_t> ParseMask(const std::string& text) {
  std::vector<uint8_t> out;
  for (size_t i = 0; i + 1 < text.size(); i += 2) out.push_back(uint8_t(std::strtoul(text.substr(i, 2).c_str(), nullptr, 16)));
  return out;
}

std::vector<MixChannel> ParseMix(const std::string& text) {
  std::vector<MixChannel> out;
  for (const char* p = text.c_str(); *p;) {
    MixChannel m;
    int read = 0;
    if (std::sscanf(p, "%d:%f:%f%n", &m.channel, &m.left, &m.right, &read) != 3) break;
    out.push_back(m);
    p += read;
    if (*p == ',') ++p;
  }
  return out;
}

bool Measure(SongAudio& audio) {
  audio.rate = 0;
  audio.frames = 0;
  for (auto it = audio.stems.begin(); it != audio.stems.end();) {
    const std::unique_ptr<launcher::AudioFile> file = launcher::AudioFile::Open(it->second);
    if (!file) {
      REXLOG_WARN("[clone hero] {} not read: left out", it->second.path.string());
      it = audio.stems.erase(it);
      continue;
    }
    const uint64_t frames = file->Frames();
    if (!audio.rate) audio.rate = file->rate();
    if (file->rate() != audio.rate) {
      REXLOG_WARN("[clone hero] {} is {} Hz, the song's other files {} Hz: left out", it->second.path.string(),
                  file->rate(), audio.rate);
      it = audio.stems.erase(it);
      continue;
    }
    audio.frames = std::max(audio.frames, frames);
    ++it;
  }
  if (audio.rate && audio.frames && !audio.gain_given) {
    audio.gain_db = float(launcher::loudness::GainFor(Loudness(audio)));
  }
  return audio.rate && audio.frames;
}

uint64_t BankSize(const SongAudio& audio, Bank bank) {
  return kDataStart + Frames(audio, bank) * Channels(bank) * 2;
}

std::unique_ptr<rex::filesystem::IFileReader> OpenBank(const SongAudio& audio, Bank bank, const std::string& name) {
  return std::make_unique<BankReader>(audio, bank, name);
}

}  // namespace clonehero_audio
