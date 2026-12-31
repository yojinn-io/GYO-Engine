#pragma once

// How far the ground goes by under the feet of a clip that stays in its place: what makes its feet tread where the body
// goes, whoever's clip it is.

#include "engine/model/ModelData.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string>

namespace object_fps_pvp::character {

// In metres, in one round of the clip. nullopt with error: a foot no node of it, or so short a round (under 0.1 m) that its
// feet do not tread.
//
// A foot treads while it is within 3 cm of its own lowest. The ground's speed is the median of the horizontal speeds of all
// the feet together between two moments they tread at, 192 moments a round: with 48, the clips whose feet are down only
// shortly have too few (the UAL jog: 5.8 m/s of 6.0; from 52 on it stays within 1 %). The direction does not count, so a
// walk to a side or backwards has its stride too.
[[nodiscard]] std::optional<float> StrideMetres(std::span<const GYO::Engine::Model::Node> nodes, const GYO::Engine::Model::AnimationClip& clip,
                                                std::span<const std::uint32_t> feet, std::string& error);

} // namespace object_fps_pvp::character
