#include "editor/level/Picking.hpp"

#include "engine/math/geometry/Intersection.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace editor::level {
namespace {

namespace Math = GYO::Engine::Math;

// What a float leaves between a floor and what stands on it.
constexpr float kOnFloor = 0.001F;

} // namespace

std::optional<float> DistanceTo(const ObjectBox& box, const Math::Ray& ray) {
    const Math::Vec3 right{std::cos(box.yaw), 0, -std::sin(box.yaw)};
    const Math::Vec3 forward{std::sin(box.yaw), 0, std::cos(box.yaw)};
    const auto own = [&](const Math::Vec3 v) { return Math::Vec3{Math::Dot(v, right), v.y, Math::Dot(v, forward)}; };
    return Math::Intersect(Math::Ray{own(ray.origin - box.center), own(ray.direction)}, Math::Aabb{box.half * -1.0F, box.half});
}

bool Shown(const ObjectBox& box, const float cut) {
    return box.center.y - box.half.y <= cut + kOnFloor;
}

std::vector<std::uint64_t> ThingsAt(const Scene& scene, const Description& description, const Solid& walls,
                                    const Math::Ray& ray, const float cut) {
    const auto wall = walls.SolidAt(ray, cut);
    std::vector<std::pair<float, std::uint64_t>> met;
    for (const auto& object : scene.objects) {
        const Kind* kind = description.FindKind(object->Kind());
        const auto box = kind != nullptr ? BoxOf(*kind, object->Data()) : std::nullopt;
        if (!box || !Shown(*box, cut)) continue;
        const auto t = DistanceTo(*box, ray);
        if (t && *t > 0 && (!wall || *t <= *wall)) met.emplace_back(*t, object->Id());
    }
    std::ranges::sort(met);
    std::vector<std::uint64_t> ids;
    for (const auto& [t, id] : met) ids.push_back(id);
    return ids;
}

} // namespace editor::level
