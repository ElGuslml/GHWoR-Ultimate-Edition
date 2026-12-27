// How long a preview's first sound takes to read (ps5/tests/preview-time-test.sh): the song's file sought to the preview's
// place, against its own preview file from its start. Arguments: song folders. Prints each and the slowest.
#include "audio_file.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <vector>

int main(int argc, char** argv) {
  using Clock = std::chrono::steady_clock;
  double worst[2] = {}, sum[2] = {};
  int rates = 0, silent = 0, songs = 0, mixed = 0;
  std::vector<float> pcm(8192 * 2);
  for (int i = 1; i < argc; ++i) {
    const std::filesystem::path folder = argv[i];
    double ms[2] = {};
    uint32_t rate[2] = {};
    double length = 0;
    for (int way = 0; way < 2; ++way) {
      const auto t = Clock::now();
      const auto file = launcher::AudioFile::Open({folder / (way ? "preview.mp3" : "song.mp3"), {}, {}});
      if (!file) continue;
      rate[way] = file->rate();
      if (!way) file->Seek(uint64_t(file->rate()) * 60);
      size_t got = file->ReadStereo(pcm.data(), 8192);
      ms[way] = std::chrono::duration<double, std::milli>(Clock::now() - t).count();
      if (way) {
        length = double(file->Frames()) / file->rate();
        file->Seek(file->rate() * 5);
        got = file->ReadStereo(pcm.data(), 8192);
        if (!got || *std::max_element(pcm.begin(), pcm.end()) < 0.001f) ++silent;
      }
    }
    if (!rate[0] || !rate[1]) continue;
    ++songs;
    rates += rate[0] != rate[1];
    mixed += length > 31;
    for (int w = 0; w < 2; ++w) worst[w] = std::max(worst[w], ms[w]), sum[w] += ms[w];
  }
  std::printf("%d songs: from the song %.1f ms (slowest %.1f), its preview file %.1f ms (slowest %.1f); other rate %d, silent %d, over 31 s %d\n",
              songs, sum[0] / songs, worst[0], sum[1] / songs, worst[1], rates, silent, mixed);
}
