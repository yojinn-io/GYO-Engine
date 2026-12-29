#include "object_fps_pvp/world/MonsterCrowd.hpp"

#include "object_fps_pvp/sim/GroundDirection.hpp"

#include <cstddef>

namespace object_fps_pvp::world {

std::vector<sim::GroundPoint> PushedApart(const std::span<const CrowdBody> bodies) {
    std::vector<sim::GroundPoint> pushes(bodies.size());
    for (std::size_t i = 0; i < bodies.size(); ++i) {
        for (std::size_t j = i + 1; j < bodies.size(); ++j) {
            const CrowdBody& a = bodies[i];
            const CrowdBody& b = bodies[j];
            if ((a.stance == CrowdStance::Fixed && b.stance == CrowdStance::Fixed) || a.feet.y >= b.feet.y + b.height || b.feet.y >= a.feet.y + a.height) continue;
            const float apart = sim::OverGround(a.feet, b.feet);
            const float overlap = a.radius + b.radius - apart;
            if (!(overlap > 0.0F)) continue;
            // From b to a.
            sim::GroundPoint way{a.id < b.id ? 1.0F : -1.0F, 0.0F};
            if (apart > 0.0F) way = {(a.feet.x - b.feet.x) / apart, (a.feet.z - b.feet.z) / apart};
            const float ofA = a.stance == b.stance ? 0.5F : a.stance > b.stance ? 1.0F : 0.0F;
            const float ofB = 1.0F - ofA;
            pushes[i] = {pushes[i].x + ofA * overlap * way.x, pushes[i].z + ofA * overlap * way.z};
            pushes[j] = {pushes[j].x - ofB * overlap * way.x, pushes[j].z - ofB * overlap * way.z};
        }
    }
    return pushes;
}

} // namespace object_fps_pvp::world
