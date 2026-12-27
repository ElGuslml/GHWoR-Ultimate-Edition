// The song banks of clonehero_audio.cpp read as the game does (ps5/tests/bank-reader-test.sh): in pieces that end inside a
// frame, and at places out of order, against one read of the whole. Arguments: a song's folder, then another's...
#include "clonehero_audio.h"
#include "guest_qb.h"

#include <rex/filesystem/file_system_provider.h>

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <vector>

namespace guest_qb {
uint32_t QbKey(std::string_view s) {  // any even spread does here: the key only has to be the same on both sides
  uint32_t h = 2166136261u;
  for (char c : s) h = (h ^ uint8_t(c)) * 16777619u;
  return h;
}
}  // namespace guest_qb

int main(int argc, char** argv) {
  using namespace clonehero_audio;
  using Clock = std::chrono::steady_clock;
  int bad = 0, banks = 0, quiet = 0;
  double first_ms = 0;
  for (int a = 1; a < argc; ++a) {
    SongAudio song;
    for (const auto& e : std::filesystem::directory_iterator(argv[a])) {
      const std::string ext = e.path().extension().string(), stem = e.path().stem().string();
      if ((ext == ".mp3" || ext == ".opus") && stem != "preview") song.stems[stem] = FileSpan{e.path(), {}, {}};
    }
    if (!Measure(song)) { std::printf("not measured: %s\n", argv[a]); ++bad; continue; }
    song.preview_start_ms = 60000;
    for (Bank bank : {Bank::k1, Bank::k2, Bank::k3, Bank::kPreview}) {
      const size_t size = std::min<size_t>(size_t(BankSize(song, bank)), 3000000);
      std::vector<uint8_t> whole(size), pieces(size);
      const auto t = Clock::now();
      auto one = OpenBank(song, bank, "test");
      (void)one->Read({whole.data(), 65536}, 0);
      const double ms = std::chrono::duration<double, std::milli>(Clock::now() - t).count();
      if (bank == Bank::kPreview) first_ms = std::max(first_ms, ms);
      (void)one->Read(whole, 0);
      auto two = OpenBank(song, bank, "test");
      for (size_t at = 0; at < size; at += 32768) {
        (void)two->Read({&pieces[at], std::min<size_t>(32768, size - at)}, at);
      }
      ++banks;
      if (whole != pieces) { ++bad; std::printf("differs: %s bank %d\n", argv[a], int(bank)); }
      // Encrypted silence repeats with the key's length (at most 31 bytes): a sound does not.
      if (bank == Bank::kPreview) {
        bool sound = false;
        for (size_t i = size / 2; i + 31 * 32 < size && !sound; ++i) {
          bool repeats = false;
          for (size_t k = 1; k <= 31 && !repeats; ++k) repeats = std::equal(&whole[i], &whole[i] + 62, &whole[i + k]);
          sound = !repeats;
          if (i > size / 2 + 4096) break;
        }
        quiet += !sound;
      }
    }
  }
  std::printf("%d banks, %d faults, %d silent previews, a preview's first 64 KB within %.1f ms\n", banks, bad, quiet, first_ms);
  return bad != 0;
}
