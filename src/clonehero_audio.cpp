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

#include "guest_qb.h"

#include <rex/filesystem/file_system_error.h>
#include <rex/filesystem/file_system_provider.h>
#include <rex/logging/log_category.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <span>
#include <vector>

#define STB_VORBIS_HEADER_ONLY
#include "../thirdparty/stb_vorbis/stb_vorbis.c"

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

std::FILE* OpenFile(const std::filesystem::path& path) { return _wfopen(path.c_str(), L"rb"); }

stb_vorbis* OpenVorbis(const std::filesystem::path& path) {
  std::FILE* file = OpenFile(path);
  if (!file) return nullptr;
  int error = 0;
  stb_vorbis* v = stb_vorbis_open_file(file, 1, &error, nullptr);
  if (!v) std::fclose(file);
  return v;
}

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

// One stereo pair's file, decoded in order (a seek only when the game reads elsewhere).
class PairSource {
 public:
  explicit PairSource(const std::filesystem::path& path) : v_(OpenVorbis(path)) {}
  ~PairSource() {
    if (v_) stb_vorbis_close(v_);
  }
  // Frames [first, first + count) as interleaved stereo (zeros past the file's end or without a file).
  void Read(uint64_t first, uint32_t count, int16_t* out) {
    std::fill(out, out + 2 * count, int16_t(0));
    if (!v_) return;
    if (first != pos_) {
      if (!stb_vorbis_seek(v_, unsigned(first))) {
        pos_ = ~0ull;
        return;
      }
      pos_ = first;
    }
    uint32_t done = 0;
    while (done < count) {
      const int got = stb_vorbis_get_samples_short_interleaved(v_, 2, out + 2 * done, int(2 * (count - done)));
      if (got <= 0) break;
      done += uint32_t(got);
    }
    pos_ += done;
  }

 private:
  stb_vorbis* v_;
  uint64_t pos_ = 0;
};

class BankReader final : public fs::IFileReader {
 public:
  BankReader(const SongAudio& audio, Bank bank, const std::string& name)
      : header_(Header(audio, bank)),
        key_(BankKey(name)),
        channels_(Channels(bank)),
        frames_(Frames(audio, bank)),
        gain_(std::pow(10.0f, (audio.gain_db + (bank == Bank::kPreview ? kPreviewTrimDb : 0.0f)) / 20.0f)),
        offset_(bank == Bank::kPreview ? PreviewStart(audio) : 0) {
    for (const auto& names : Pairs(bank)) {
      std::filesystem::path file;
      for (const char* n : names) {
        const auto it = audio.stems.find(n);
        if (it != audio.stems.end()) {
          file = it->second;
          break;
        }
      }
      pairs_.push_back(file.empty() ? nullptr : std::make_unique<PairSource>(file));
    }
  }

  uint64_t GetSize() const override { return kDataStart + frames_ * channels_ * 2; }

  rex::Result<size_t> Read(std::span<uint8_t> buffer, uint64_t offset) override {
    std::lock_guard lock(mutex_);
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
      Decode(frame, count);
      const size_t bytes = std::min<size_t>(size_t(count) * frame_bytes - skip, n - done);
      std::memcpy(&buffer[done], &frames_bytes_[skip], bytes);
      done += bytes;
    }
    for (size_t i = 0; i < done; ++i) {
      buffer[i] = Reverse(uint8_t(buffer[i] ^ uint8_t(key_[size_t((offset + i) % key_.size())])));
    }
    return done;
  }

 private:
  static constexpr uint32_t kChunkFrames = 8192;

  // Frames [frame, frame + count) of every pair into frames_bytes_, interleaved, little-endian.
  void Decode(uint64_t frame, uint32_t count) {
    frames_bytes_.assign(size_t(count) * channels_ * 2, 0);
    pair_.resize(size_t(count) * 2);
    for (size_t p = 0; p < pairs_.size(); ++p) {
      if (!pairs_[p]) continue;
      pairs_[p]->Read(offset_ + frame, count, pair_.data());
      for (uint32_t f = 0; f < count; ++f) {
        for (uint32_t c = 0; c < 2; ++c) {
          const float s = std::clamp(float(pair_[size_t(f) * 2 + c]) * gain_, -32768.0f, 32767.0f);
          const uint16_t v = uint16_t(int16_t(std::lround(s)));
          uint8_t* out = &frames_bytes_[(size_t(f) * channels_ + p * 2 + c) * 2];
          out[0] = uint8_t(v);
          out[1] = uint8_t(v >> 8);
        }
      }
    }
  }

  std::array<uint8_t, kDataStart> header_;
  std::string key_;
  uint32_t channels_;
  uint64_t frames_;
  float gain_;
  uint64_t offset_;  // the preview's first frame in the song
  std::vector<std::unique_ptr<PairSource>> pairs_;
  std::vector<uint8_t> frames_bytes_;
  std::vector<int16_t> pair_;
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

// The song's loudness in dBFS: every file decoded at 20 places across the song (half a second each), summed, and the
// median RMS of the half-seconds at least 0.3 of the loudest (the quiet intros and endings left out).
float Loudness(const SongAudio& audio) {
  constexpr int kWindows = 20;
  const uint32_t window = audio.rate / 2;
  if (audio.frames < uint64_t(window) * 2) return kTargetLoudnessDb;
  std::vector<std::vector<float>> mix(kWindows, std::vector<float>(size_t(window) * 2, 0.0f));
  std::vector<int16_t> pcm(size_t(window) * 2);
  for (const auto& [name, path] : audio.stems) {
    if (name == "preview") continue;
    PairSource source(path);
    for (int w = 0; w < kWindows; ++w) {
      const uint64_t first = (audio.frames - window) * uint64_t(w + 1) / (kWindows + 1);
      source.Read(first, window, pcm.data());
      for (size_t i = 0; i < pcm.size(); ++i) mix[size_t(w)][i] += float(pcm[i]) / 32768.0f;
    }
  }
  std::vector<float> rms;
  for (const auto& m : mix) {
    double sum = 0;
    for (float s : m) sum += double(s) * s;
    rms.push_back(float(std::sqrt(sum / double(m.size()))));
  }
  const float loudest = *std::max_element(rms.begin(), rms.end());
  std::vector<float> loud;
  for (float r : rms) {
    if (r >= loudest * 0.3f) loud.push_back(r);
  }
  std::sort(loud.begin(), loud.end());
  const float median = loud.empty() ? 0.0f : loud[loud.size() / 2];
  return median > 1e-6f ? 20.0f * std::log10(median) : kTargetLoudnessDb;
}

}  // namespace

bool Measure(SongAudio& audio) {
  audio.rate = 0;
  audio.frames = 0;
  for (auto it = audio.stems.begin(); it != audio.stems.end();) {
    stb_vorbis* v = OpenVorbis(it->second);
    if (!v) {
      REXLOG_WARN("[clone hero] {} not read (Ogg Vorbis only for now): left out", it->second.string());
      it = audio.stems.erase(it);
      continue;
    }
    const stb_vorbis_info info = stb_vorbis_get_info(v);
    const uint64_t frames = stb_vorbis_stream_length_in_samples(v);
    stb_vorbis_close(v);
    if (!audio.rate) audio.rate = info.sample_rate;
    if (info.sample_rate != audio.rate) {
      REXLOG_WARN("[clone hero] {} is {} Hz, the song's other files {} Hz: left out", it->second.string(),
                  info.sample_rate, audio.rate);
      it = audio.stems.erase(it);
      continue;
    }
    audio.frames = std::max(audio.frames, frames);
    ++it;
  }
  if (audio.rate && audio.frames && !audio.gain_given) {
    audio.gain_db = std::clamp(kTargetLoudnessDb - Loudness(audio), -30.0f, 6.0f);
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
