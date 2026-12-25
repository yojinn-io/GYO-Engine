#pragma once

// What the screens before a game say of it (the lobby, the rooms, the loading screen): its map and what the player takes
// into it.

#include "object_fps_pvp/client/Save.hpp"
#include "object_fps_pvp/client/Screens.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"

#include "engine/base/Result.hpp"
#include "engine/ui/UiRoot.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace object_fps_pvp::client {

// What a room can be made with: the installed team rules and expeditions (each with its first leg's arena and stage).
[[nodiscard]] RoomChoices RoomChoicesOf(const world::GameContent& game);
// Whether an arena (an index into the installed ones) has a place to evacuate from.
[[nodiscard]] bool HasExtraction(const world::GameContent& game, std::size_t arena);

// "15"; "1.5" for a limit that is not of whole minutes.
[[nodiscard]] std::string MinutesText(std::uint32_t seconds);

// What there is to do on a map.
[[nodiscard]] std::string MapAimText(const ExpeditionChoice& map);

// The weapons ready to be held and how full the bag worn is, of what the save's player carries.
struct GearText final {
    std::string weapon;
    std::string pack;
};
[[nodiscard]] GearText GearOf(const GYO::Engine::Base::Result<PlayerSave, SaveFailure>& save, const world::GameContent& game);

// A room page's map and gear ("map", "aim", "weapon", "pack"). taken: the game takes what the player carries.
void ShowMap(const ExpeditionChoice& map, const GearText& gear, bool taken, GYO::Engine::Ui::UiBindings& bindings);

// What a loading page says of the game ahead ("map", "mode", "has_extraction").
void ShowGameAhead(const ExpeditionChoice& map, bool solo, GYO::Engine::Ui::UiBindings& bindings);

} // namespace object_fps_pvp::client
