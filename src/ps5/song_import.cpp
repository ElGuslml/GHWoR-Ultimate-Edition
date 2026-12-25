// song_import - see song_import.h. Built with ps5/import/compat's windows.h, as the import tool is.
#include "../song_import.h"

#include <cstdarg>
#include <cstdio>
#include <mutex>

#include "clonehero_import.h"
#include "drum_ai.h"

namespace launcher {

// The AI that hears drums in a recording needs ONNX Runtime and its model: not on the console.
struct DrumAi::Runtime {};
DrumAi::DrumAi(bool, int) {}
DrumAi::~DrumAi() = default;
std::string DrumAiAdapter() { return {}; }
bool DrumAi::Available(std::string& error) {
  error = "not on the console";
  return false;
}
bool DrumAi::UsesGpu() { return false; }
bool DrumAi::Separate(std::span<const float, kSamples>, std::span<float, kSamples>, const std::atomic<bool>*,
                      std::string& error) {
  error = "not on the console";
  return false;
}

void Log(const char* format, ...) {
  static std::mutex mutex;
  std::lock_guard lock(mutex);
  va_list args;
  va_start(args, format);
  std::vfprintf(stderr, format, args);
  va_end(args);
  std::fputc('\n', stderr);
}

}  // namespace launcher

namespace song_import {

Library Read(const std::filesystem::path& library) {
  Library out;
  const launcher::CloneHeroLibrary have = launcher::ReadCloneHeroLibrary(library);
  for (const launcher::CloneHeroSong& s : have.songs) {
    Song song{s.id, s.title, s.artist, s.album, s.charter, s.genre, s.year, s.duration, {}, s.folder};
    for (int i = 0; i < 4; ++i) song.levels[i] = s.levels[i];
    out.songs.push_back(std::move(song));
  }
  for (const launcher::CloneHeroLeftOut& l : have.left_out) {
    out.left_out.push_back({l.detail.empty() ? l.kind : l.kind + ": " + l.detail, l.title, l.folder});
  }
  return out;
}

Result Scan(const std::filesystem::path& songs, const std::filesystem::path& library,
            const std::vector<std::filesystem::path>& chosen) {
  launcher::CloneHeroChoice choice;
  for (const std::filesystem::path& p : chosen) choice.folders.insert(launcher::CloneHeroFolderKey(p));
  launcher::CloneHeroScan how;
  how.drums = launcher::CloneHeroDrums::kPlain;
  how.choice = &choice;
  how.files = chosen;
  const launcher::CloneHeroResult r = launcher::ScanCloneHero({songs}, library, how);
  return {r.ok, r.error, r.songs, r.converted, r.left_out};
}

}  // namespace song_import
