// save_backups - copies of the player's saves, made as the game starts, and one of them put back at the next start when
// the phone page asks for it (the idea: GXNova Launcher's Settings > Saves, which only runs on Windows).
//
// Everything that touches the saves happens in AtStart, before the guest runs: the game never sees a save change under
// it, and the page only leaves a note of what it wants.
//
// Copied, from the user folder: <profile>/41560883/00000001 (the game's saves), <profile>/41560883/Headers/00000001 and
// clonehero/scores.txt (the scores of the player's own songs). Not the settings, songs, playlists or achievements.
//
// <user folder>/save-backups/<YYYY-MM-DD_HHMMSS>/: backup.txt (the kind, then a hash, size and path for each file) and
// files/. A start whose saves are those of a backup kept makes none. The newest `keep` automatic ones stay, and the
// newest one made before a restore.
#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ghwor::save_backups {

struct Backup {
  std::string name;       // the folder's: the local time it was made
  bool before = false;    // the saves as they were before a restore
  std::string contents;   // backup.txt's lines of files: two backups with the same saves have the same
  bool current = false;   // set by List: the saves that this start began with
};

struct Outcome {
  enum class Did { kNothing, kUnchanged, kMade, kRestored, kFailed } did = Did::kNothing;
  std::string text;  // for the log
};

/** Before the guest starts: finishes a restore that a power cut stopped, does the one asked for, else makes a backup.
 *  `keep` 0: no automatic backup, a restore still works. `now`: the new backup's name. */
Outcome AtStart(const std::filesystem::path& user, int keep, const std::string& now);

/** The local time as a backup's name. */
std::string Now();

/** The backups, newest first. */
std::vector<Backup> List(const std::filesystem::path& user);

/** The backup that the next start puts back, "" for none. */
std::string Asked(const std::filesystem::path& user);

/** The page: "/saves" (GET), "/saves/restore/<name>" and "/saves/cancel" (POST). The status and the JSON. */
std::pair<int, std::string> Handle(const std::filesystem::path& user, std::string_view method, std::string_view path);

/** For ps5/tests/save-backups-test.cpp: called before each change on the drive, may throw to end there. */
extern std::function<void()> step;

}  // namespace ghwor::save_backups
