// ghwor - ReXGlue Recompiled Project

#include "ghwor_app.h"

#ifdef GXNOVA_IN_GAME
#include <span>
#include <string>
#include <vector>

#include "gxnova.h"  // the launcher's (recomp_launcher)

// GHWoRRecomp.exe is the launcher too: it opens first, and its Play starts this program again with --gxnova_play, the
// game. That argument is the launcher's: the SDK is not given it.
static int Entry(const rex::CLIArgList& args) {
  if (int code = 0; gxnova::OpenLauncher(&code)) return code;
  std::vector<std::string> own;
  for (const std::string& argument : args.GetAll()) {
    if (argument != "--gxnova_play") own.push_back(argument);
  }
  // As REX_TITLE_APP from here on.
  GhworApp app;
  if (app.Init(rex::CLIArgList::Parse(own)) && app.LaunchTitle()) app.Run();
  return app.Shutdown();
}
REX_DETAIL_ENTRY_POINTS(Entry)
#else
REX_TITLE_APP(GhworApp)
#endif
