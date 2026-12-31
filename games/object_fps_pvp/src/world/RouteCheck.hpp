#pragma once

// Whether a monster can walk the route its point draws (pvp-monster-patrol declaration 5.3): asked of the surfaces baked
// from the map, for the level editor. The game plays one that cannot be walked all the same (world/MonsterPatrol.hpp).

#include "object_fps_pvp/world/ContentRead.hpp"
#include "object_fps_pvp/world/MonsterPatrol.hpp"
#include "object_fps_pvp/world/Scene.hpp"
#include "world/ContentReading.hpp"

#include <cstdint>
#include <vector>

namespace object_fps_pvp::world {

// A monster point as read.
struct PatrolOf final {
    // Its id in the scene.
    std::uint32_t object = 0;
    Math::Vec3 at{};
    std::uint32_t spawn = 0;
    MonsterHabits habits{};
};
// Those of a scene, in its order (Monsters.cpp).
[[nodiscard]] std::vector<PatrolOf> PatrolsOf(const SceneContent& scene);

// Of every scene of the content, in the arenas' order: each stretch of a route that cannot be walked, at the point it goes
// to, none of a map whose surfaces do not read; and before them, what NavWarnings says of the surfaces themselves
// (world/NavCheck.hpp). reading: what the surfaces are read through.
[[nodiscard]] std::vector<ContentProblem> RouteWarnings(ContentReading reading, const GameContent& content);

} // namespace object_fps_pvp::world
