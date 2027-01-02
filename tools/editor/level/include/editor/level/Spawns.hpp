#pragma once

#include "editor/foundation/Project.hpp"
#include "editor/level/Placing.hpp"

#include <limits>
#include <optional>
#include <vector>

// Where players start in a map: whether one can stand there, and where else one could.
namespace editor::level {

// A row of the places in the map's file, put there. What is not another number stays as it is written.
[[nodiscard]] Result<std::string> WithPlace(std::string row, const Placement& place);

// What a person fills with the feet there. more: beyond its size, to each side.
[[nodiscard]] ObjectBox BodyAt(const PlayerSize& player, GYO::Engine::Math::Vec3 feet, float more = 0);

// Of one who starts there: larger by what Solid lets pass as touching and the game does not.
[[nodiscard]] ObjectBox StarterAt(const PlayerSize& player, GYO::Engine::Math::Vec3 feet);

struct Grounds final {
    const Solid& walls;
    // From 0; the game keeps a body whole in them.
    float width = std::numeric_limits<float>::infinity();
    float depth = std::numeric_limits<float>::infinity();
    // Who is not above it is dead.
    float killHeight = -std::numeric_limits<float>::infinity();
    PlayerSize player{};
};

// The word for why nobody can start with the feet there; none: one can.
[[nodiscard]] const char* WhyNoStart(const Grounds& grounds, const Three& at);

// Those where one can start as they are, each other one on the ground that is nearest to it, up and down as far as
// aside: from within a wall that is beside the wall and not on the roof. One that was moved is in the way of no other.
// None when there is no such place for one of them. The grounds have a width and a depth.
[[nodiscard]] std::optional<std::vector<Three>> OnGround(const Grounds& grounds, std::vector<Three> spawns);

} // namespace editor::level
