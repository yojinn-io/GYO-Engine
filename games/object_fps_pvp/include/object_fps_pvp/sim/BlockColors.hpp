#pragma once

#include "object_fps_pvp/sim/BodyParts.hpp"

#include "engine/math/linear/Vec3.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::sim {

// What a kind of character without a model looks like (character.json's "blocks"; monster-body declaration 3.2): its hit
// shapes are drawn, each in its part's color, red, green and blue from 0 to 1. The picture's alone: two ends with other
// colors play together (as a door's).
//
//   "blocks": { "body": [0.3, 0.25, 0.35], "core": [1.0, 0.5, 0.1] }
//
// Reads the blocks of a character file for a kind of these parts: a color for each, in the parts' order (IndexOf).
// nullopt with error: no blocks, a part without a color, a name that is no part, or a color not three numbers from 0 to 1.
[[nodiscard]] std::optional<std::vector<GYO::Engine::Math::Vec3>> ParseBlockColors(std::string_view characterText, const BodyParts& parts,
                                                                                   std::string& error);

} // namespace object_fps_pvp::sim
