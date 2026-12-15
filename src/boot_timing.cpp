// ghwor - how long the start's stages take, in the log, so a player's log says where a slow start spent its time.
//
// The game's script Downloads_EnumContent (the "searching for downloadable content" screen) lists the content packages,
// resolves each folder by its manifest one at a time, loads the newest content index, caches the songs of the library
// (Cache_SongsInLibrary) and then sets every song's tags (Downloads_PostEnumContent, scan_globaltag_downloads: 8 ms of
// work a frame). It logs nothing itself. The stages are marked by reads of script globals: conditions that never hold,
// put into it by src/imported_scripts.cpp (PatchDownloadsEnum), and its own read of g_long_dlc_scan_at_boot, which
// follows the songs' caching. Logged once a run, at the first search.

#include "boot_timing.h"

#include "guest_qb.h"

#include <rex/logging/log_category.h>

#include <atomic>
#include <chrono>
#include <mutex>

namespace ghwor::boot_timing {
namespace {

using Clock = std::chrono::steady_clock;

// The stages, each entered once.
enum class Stage { kStart, kSearching, kResolved, kCached, kDone };

std::atomic<Stage> g_stage{Stage::kStart};
std::atomic<bool> g_loading_logged{false};

std::mutex g_mutex;
Clock::time_point g_start;

}  // namespace

bool Watching() { return g_stage.load(std::memory_order_relaxed) != Stage::kDone; }

void OnRead(uint32_t script_name, uint32_t global) {
  if (!Watching()) return;
  static const uint32_t destroy_loading_screen = guest_qb::QbKey("destroy_loading_screen");
  static const uint32_t search = guest_qb::QbKey("Downloads_EnumContent");
  static const uint32_t autolaunch_go = guest_qb::QbKey("autolaunch_go");
  static const uint32_t skip_intro_movie = guest_qb::QbKey("g_skip_intro_movie");
  static const uint32_t long_scan = guest_qb::QbKey("g_long_dlc_scan_at_boot");
  static const uint32_t skip_social = guest_qb::QbKey("g_skip_social_networks");

  if (script_name == destroy_loading_screen && global == autolaunch_go) {
    if (!g_loading_logged.exchange(true)) {
      REXLOG_INFO("[boot] the game has loaded: its loading screen ends");
    }
    return;
  }
  if (script_name != search) return;

  std::lock_guard lock(g_mutex);
  const Stage stage = g_stage.load(std::memory_order_relaxed);
  const Clock::time_point now = Clock::now();
  const double seconds = std::chrono::duration<double>(now - g_start).count();
  if (stage == Stage::kStart && global == autolaunch_go) {
    g_start = now;
    g_stage = Stage::kSearching;
    REXLOG_INFO("[boot] downloadable content: the search starts");
  } else if (stage == Stage::kSearching && global == skip_intro_movie) {
    g_stage = Stage::kResolved;
    REXLOG_INFO("[boot] downloadable content: its folders resolved {:.1f} s after the search started", seconds);
  } else if ((stage == Stage::kSearching || stage == Stage::kResolved) && global == long_scan) {
    g_stage = Stage::kCached;
    REXLOG_INFO("[boot] downloadable content: the library's songs cached {:.1f} s after the search started", seconds);
  } else if (stage == Stage::kCached && global == skip_social) {
    g_stage = Stage::kDone;
    REXLOG_INFO("[boot] downloadable content: the song tags set and the search over {:.1f} s after it started",
                seconds);
  }
}

}  // namespace ghwor::boot_timing
