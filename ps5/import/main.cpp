// ghwor-import: the launcher's importers (recomp_launcher/) as a command line program for Linux and macOS, for the PS5
// port: the console has no launcher, so its songs, characters, stages, instruments and highways are converted on another
// computer into a userdata folder that is then copied to the console. docs/PS5.md, "Imported content".
//
//   ghwor-import game <id> <disc image or folder> <the game's assets folder> <out folder> [kinds]
//       kinds: any of characters,instruments,venues,highways,songs (all when absent)
//       id: gh3, gha, ghwt, ghm, ghsh, ghvh, gh5, bh; ghwtde for a folder of GHWT: Definitive Edition character mods
//   ghwor-import songs <the folder of songs>... -- <out folder>     Clone Hero and Rock Band songs
//   ghwor-import dlc <the folder of packages> <the game's assets folder> <out folder> <the folder's path on the console>
//   ghwor-import list <disc image or folder>                        which games' files it holds
//
// <out folder> has the game's userdata/ in it, as next to the game's program.
#include <atomic>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include "character_import.h"
#include "clonehero_import.h"
#include "dlc.h"
#include "dlc_index.h"
#include "drum_ai.h"
#include "highway_import.h"
#include "song_import.h"
#include "venue_import.h"

namespace fs = std::filesystem;

namespace launcher {

// The AI that hears drums in a recording needs ONNX Runtime and its model: not in this tool.
struct DrumAi::Runtime {};
DrumAi::DrumAi(bool, int) {}
DrumAi::~DrumAi() = default;
std::string DrumAiAdapter() { return {}; }
bool DrumAi::Available(std::string& error) {
  error = "not in this tool";
  return false;
}
bool DrumAi::UsesGpu() { return false; }
bool DrumAi::Separate(std::span<const float, kSamples>, std::span<float, kSamples>, const std::atomic<bool>*,
                      std::string& error) {
  error = "not in this tool";
  return false;
}

void Log(const char* format, ...) {
  static std::mutex mutex;
  std::lock_guard lock(mutex);
  va_list args;
  va_start(args, format);
  std::vfprintf(stdout, format, args);
  va_end(args);
  std::fputc('\n', stdout);
  std::fflush(stdout);
}

}  // namespace launcher

namespace {

using namespace launcher;

std::string Text(const fs::path& path) {
  const std::u8string s = path.u8string();
  return {s.begin(), s.end()};
}

std::unique_ptr<SourceFiles> Open(const fs::path& source) {
  return fs::is_regular_file(source) ? DiscSource(source) : FolderSource(source);
}

std::function<void(int, int)> Progress(const char* what) {
  return [what, last = std::chrono::steady_clock::time_point{}](int done, int total) mutable {
    const auto now = std::chrono::steady_clock::now();
    if (now - last < std::chrono::seconds(10)) return;
    last = now;
    Log("%s: %d of %d", what, done, total);
  };
}

// The pack switched on: the game reads the folders that Mods/enabled.txt names.
void SwitchOn(const fs::path& mods, const std::string& pack) {
  std::vector<std::string> lines;
  {
    std::ifstream in(mods / "enabled.txt", std::ios::binary);
    for (std::string line; std::getline(in, line);) {
      while (!line.empty() && line.back() == '\r') line.pop_back();
      if (line == pack) return;
      lines.push_back(line);
    }
  }
  lines.push_back(pack);
  std::ofstream out(mods / "enabled.txt", std::ios::binary | std::ios::trunc);
  for (const std::string& line : lines) out << line << "\n";
}

int ImportGame(const std::string& id, const fs::path& source, const fs::path& assets, const fs::path& out,
               const std::string& kinds) {
  const SourceGameInfo* info = nullptr;
  for (const SourceGameInfo& i : SourceGames()) {
    if (id == i.id) info = &i;
  }
  if (!info) {
    Log("no game '%s'", id.c_str());
    return 2;
  }
  const auto files = info->game == SourceGame::kGhwtde ? ModsFolderSource(source) : Open(source);
  if (!files || !HasGame(*files, info->game)) {
    Log("%s: %s does not hold its files", info->name, Text(source).c_str());
    return 1;
  }
  const auto wanted = [&](const char* kind) { return kinds.empty() || ("," + kinds + ",").find("," + std::string(kind) + ",") != std::string::npos; };
  ImportWhat what;
  what.characters = wanted("characters");
  what.instruments = wanted("instruments");
  what.venues = VenueCount(info->game) && wanted("venues");
  what.highways = HighwayCount(info->game) && wanted("highways");
  what.songs = SongCount(info->game) && wanted("songs");
  what.highway_folder = GameUserDataFolder(out) / "Highways";
  what.songs_folder = DlcFolder(out);
  const fs::path mods = GameUserDataFolder(out) / "Mods";
  const fs::path pack = mods / PackFolderName(info->game);
  fs::create_directories(mods);
  fs::create_directories(what.songs_folder);
  const auto start = std::chrono::steady_clock::now();
  const ImportResult r = ImportCharacters(info->game, *files, assets / "data" / "pak" / "archive", pack, ImportTexts{},
                                          Progress(info->id), nullptr, what);
  for (const std::string& s : r.notes) Log("%s: %s", info->id, s.c_str());
  for (const std::string& s : r.skipped) Log("%s: left out: %s", info->id, s.c_str());
  const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
  if (!r.ok) {
    Log("RESULT %s failed after %.0f s: %s", info->id, seconds, r.error.c_str());
    return 1;
  }
  if (fs::exists(pack)) SwitchOn(mods, PackFolderName(info->game));
  Log("RESULT %s ok in %.0f s: %d characters, %d instrument parts, %d venues (%d encores), %d highways, %d songs, %d left out",
      info->id, seconds, r.characters, r.instruments, r.venues, r.encores, r.highways, r.songs, int(r.skipped.size()));
  return 0;
}

int ImportSongFolders(const std::vector<fs::path>& roots, const fs::path& out) {
  const fs::path folder = CloneHeroFolder(out);
  fs::create_directories(folder);
  const CloneHeroResult r = ScanCloneHero(roots, folder, CloneHeroDrums::kPlain, Progress("songs"));
  const CloneHeroLibrary library = ReadCloneHeroLibrary(folder);
  for (const CloneHeroLeftOut& l : library.left_out) {
    Log("songs: left out: %s: %s (%s)", Text(l.folder).c_str(), l.kind.c_str(), l.detail.c_str());
  }
  Log("RESULT songs %s: %d in the library, %d converted, %d left out %s", r.ok ? "ok" : "failed", r.songs, r.converted, r.left_out,
      r.error.c_str());
  return r.ok ? 0 : 1;
}

// The packages stay as they are: the game reads them in place, from the list that names them by the console's paths.
int ImportDlc(const fs::path& packages, const fs::path& assets, const fs::path& out, const std::string& console_folder) {
  SetDlcLibraryFolder(out, packages);
  DlcLibrary library = ScanDlcLibrary(out);
  int on = 0, not_fit = 0, covered = 0;
  for (const LibraryDlc& p : library.packages) {
    on += p.on;
    not_fit += !p.fits;
    covered += p.covered;
    if (!p.on) Log("dlc: off: %s (%s)%s%s", p.display_name.c_str(), p.relative.c_str(), p.fits ? "" : " not read by the game", p.covered ? " its songs are imported" : "");
  }
  const DlcIndexResult index = BuildDlcIndex(out, assets);
  Log("dlc: index: %s", index.summary.c_str());
  const fs::path list = DlcFolder(out).parent_path() / "content_packages.txt";
  std::vector<std::string> lines;
  {
    std::ifstream in(list, std::ios::binary);
    for (std::string line; std::getline(in, line);) {
      while (!line.empty() && line.back() == '\r') line.pop_back();
      if (line.empty() || line[0] == '#') continue;
      lines.push_back(console_folder + "/" + Text(fs::path(line).lexically_relative(packages)));
    }
  }
  std::ofstream list_out(list, std::ios::binary | std::ios::trunc);
  list_out << "# Written by ghwor-import: the packages of the PS5's DLC folder.\n";
  for (const std::string& line : lines) list_out << line << "\n";
  Log("RESULT dlc ok: %d packages, %d on, %d not for this game, %d covered by imports", int(library.packages.size()), on, not_fit, covered);
  return on ? 0 : 1;
}

}  // namespace

int main(int argc, char** argv) {
  const std::vector<std::string> a(argv + 1, argv + argc);
  try {
    if (a.size() == 2 && a[0] == "list") {
      const auto files = Open(a[1]);
      for (const SourceGameInfo& i : SourceGames()) {
        if (files && HasGame(*files, i.game)) {
          Log("%s %s: %d songs, %d venues, %d highways", i.id, i.name, SongCount(i.game), VenueCount(i.game), HighwayCount(i.game));
        }
      }
      return 0;
    }
    if (a.size() >= 5 && a[0] == "game") return ImportGame(a[1], a[2], a[3], a[4], a.size() > 5 ? a[5] : "");
    if (a.size() == 5 && a[0] == "dlc") return ImportDlc(a[1], a[2], a[3], a[4]);
    if (a.size() >= 4 && a[0] == "songs" && a[a.size() - 2] == "--") {
      return ImportSongFolders(std::vector<fs::path>(a.begin() + 1, a.end() - 2), a.back());
    }
  } catch (const std::exception& e) {
    Log("RESULT failed: %s", e.what());
    return 1;
  }
  std::fputs("usage: see ps5/import/main.cpp\n", stderr);
  return 2;
}
