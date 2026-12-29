#include "object_fps_pvp/world/MonsterCrowd.hpp"

#include "object_fps_pvp/sim/GroundDirection.hpp"

#include <algorithm>
#include <cstddef>

namespace object_fps_pvp::world {

namespace {

// How far into another one it may be and still go along beside him.
constexpr float kWellInside = 0.05F;

bool BesideOneAnother(const CrowdBody& a, const CrowdBody& b) { return a.feet.y < b.feet.y + b.height && b.feet.y < a.feet.y + a.height; }

} // namespace

std::vector<sim::GroundPoint> PushedApart(const std::span<const CrowdBody> bodies) {
    std::vector<sim::GroundPoint> pushes(bodies.size());
    for (std::size_t i = 0; i < bodies.size(); ++i) {
        for (std::size_t j = i + 1; j < bodies.size(); ++j) {
            const CrowdBody& a = bodies[i];
            const CrowdBody& b = bodies[j];
            if ((a.stance == CrowdStance::Fixed && b.stance == CrowdStance::Fixed) || !BesideOneAnother(a, b)) continue;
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

sim::GroundPoint ShortOfOthers(const std::span<const CrowdBody> bodies, const std::size_t self, sim::GroundPoint step) {
    const CrowdBody& body = bodies[self];
    for (std::size_t i = 0; i < bodies.size(); ++i) {
        const CrowdBody& other = bodies[i];
        if (i == self || !BesideOneAnother(body, other)) continue;
        const float apart = sim::OverGround(body.feet, other.feet);
        if (!(apart > 0.0F)) continue;
        const sim::GroundPoint way{(other.feet.x - body.feet.x) / apart, (other.feet.z - body.feet.z) / apart};
        const float room = apart - body.radius - other.radius, toward = step.x * way.x + step.z * way.z;
        if (toward <= std::max(room, 0.0F)) continue;
        if (room < -kWellInside) return {};
        const float over = toward - std::max(room, 0.0F);
        step = {step.x - over * way.x, step.z - over * way.z};
    }
    return step;
}

} // namespace object_fps_pvp::world
