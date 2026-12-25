// ghwor - each player's own hit window, notes' colours and highway picture, chosen in the players' panel
// (src/player_choices.cpp, docs/technical/player-slots.md).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <rex/ui/game_menu.h>

namespace ghwor::player_choices {

// The console's users, a controller each: 0 is the profile's.
inline constexpr uint32_t kUsers = 4;

// A picture's values beside a file's name in ghwor.highway_folder; empty: as in the launcher.
inline constexpr const char* kOriginal = "<original>";
inline constexpr const char* kRandom = "<random>";

// The choices kept with the profile user 0 plays with. Once, when the players' panel is given to the SDK
// (src/player_slots.cpp); before it every player's are the launcher's.
void Register();
// Whether the players choose (ghwor.player_slots, registered).
bool On();

// A user's rows in its panel, in an XLanguage; and its panel closed: a profile's choices written down. UI thread.
std::vector<rex::ui::GameMenuRow> Rows(uint32_t user, uint32_t language);
void Save(uint32_t user);
// How many play on this PC, from the main menu's places or from the game (PlayersInGame); 0 leaves it as it was. One
// alone has the launcher's choices, and what it chooses here is the launcher's: otherwise a change in the launcher would
// not show later. Its own from a time with others stay kept for the next one.
void SetPlayers(uint32_t count);
uint32_t PlayersInGame();
// The picture's row alone, for the highway menu in a song's pause (src/ingame_menu.cpp). UI thread.
rex::ui::GameMenuRow PictureRow(uint32_t user, uint32_t language);
// The notes' colours' row alone, there too; only with player_gem_colors::Ready.
rex::ui::GameMenuRow NoteColorsRow(uint32_t user, uint32_t language);

// The user of one of the game's players (1-8), by its player info's controller; kUsers for one without a controller
// here (a remote player), who has the launcher's choices.
uint32_t UserOfPlayer(uint32_t player);

// The profile a user plays as, empty for a guest without a name.
std::string NameOf(uint32_t user);
// A user left its place: a guest again, with the launcher's choices.
void Left(uint32_t user);

// The choices, from any thread. The hit window's preset (ghwor.hit_preset's values) and the picture (a file, kOriginal,
// kRandom), empty for the launcher's, as they all are for a player alone.
std::string HitPreset(uint32_t user);
std::string Picture(uint32_t user);
void SetPicture(uint32_t user, const std::string& picture);
// The notes' colours (gem_colors::ColorsOf's choice), empty for the launcher's.
std::string NoteColors(uint32_t user);
void SetNoteColors(uint32_t user, const std::string& choice);
// Changes with each new choice.
uint32_t Generation();
// A setting that the players' choices stand on was changed elsewhere (the web page): what is made from them is made again.
void LauncherChanged();

}  // namespace ghwor::player_choices
