#pragma once

// What the screens before a game say of it (the lobby, the rooms, the loading screen): its map and what the player takes
// into it.

#include "object_fps_pvp/client/Save.hpp"
#include "object_fps_pvp/client/Screens.hpp"
#include "object_fps_pvp/present/UiLines.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"

#include "engine/base/Result.hpp"
#include "engine/ui/UiRoot.hpp"

#include <cstdint>
#include <string>

namespace object_fps_pvp::client {

// "15"; "1.5" for a limit that is not of whole minutes.
[[nodiscard]] std::string MinutesText(std::uint32_t seconds);

// What there is to do on a map.
[[nodiscard]] std::string MapAimText(const present::UiLines& lines, const ExpeditionChoice& map);

// The weapons ready to be held and how full the bag worn is, of what the save's player carries.
struct GearText final {
    std::string weapon;
    std::string pack;
};
[[nodiscard]] GearText GearOf(const present::UiLines& lines, const GYO::Engine::Base::Result<PlayerSave, SaveFailure>& save, const world::GameContent& game);

// The save's record in a line (one that does not read: why).
[[nodiscard]] std::string RecordText(const present::UiLines& lines, const GYO::Engine::Base::Result<PlayerSave, SaveFailure>& save);

// A room page's map and what the player brings there ("map", "has_map", "no_map", "aim", "weapon", "pack"; no_map: it has no name,
// and its line is not there).
void ShowMap(const present::UiLines& lines, const ExpeditionChoice& map, const GearText& gear, GYO::Engine::Ui::UiBindings& bindings);

// What a loading page says of the game ahead ("map", "mode", "has_extraction"; "has_map": the map has a name; "no_map":
// it is known and has none; neither after a direct connect, which the Match tells the map).
void ShowGameAhead(const present::UiLines& lines, const ExpeditionChoice& map, bool solo, GYO::Engine::Ui::UiBindings& bindings);

} // namespace object_fps_pvp::client
