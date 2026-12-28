#pragma once

// The game's brains (sim/Brain.hpp): what the monster spawns think with.
//
//   brains/brains.json   version 1: { brains: [file...] }   the brains' files, plain names next to it

#include "object_fps_pvp/sim/Brain.hpp"

#include <optional>
#include <string>
#include <vector>

namespace object_fps_pvp::world {

// Reads brains/brains.json under root (the game's asset directory) and the files it lists. nullopt with error naming the
// file and what was wrong: also two brains of one id.
[[nodiscard]] std::optional<std::vector<sim::Brain>> LoadBrains(const std::string& root, std::string& error);

} // namespace object_fps_pvp::world
