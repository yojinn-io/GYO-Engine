#pragma once

// What the installed content offers the screens before a game (the lobby, the rooms): its team rules and expeditions, and
// what their stages' rules say of each.

#include "object_fps_pvp/client/Screens.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace object_fps_pvp::client {

// What a room can be made with: the installed team rules and expeditions (each with its first leg's arena and stage).
[[nodiscard]] RoomChoices RoomChoicesOf(const world::GameContent& game);
// Whether an arena (an index into the installed ones) has a place to evacuate from.
[[nodiscard]] bool HasExtraction(const world::GameContent& game, std::size_t arena);
// Whether a single player's game on a stage takes the save's carried list.
[[nodiscard]] bool SoloTakesCarried(const world::GameContent& game, std::size_t stage);

// What a page that picks a map says between its ◀ and ▶: the map's name, or without one its place in the list ("5 / 7"),
// which is all that tells it from the others.
[[nodiscard]] std::string PickedMapText(const std::vector<ExpeditionChoice>& maps, std::size_t at);

// The next index of count, or the one before, round.
[[nodiscard]] std::size_t Turned(std::size_t at, std::size_t count, bool next);

} // namespace object_fps_pvp::client
