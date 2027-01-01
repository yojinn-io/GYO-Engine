#include "object_fps_pvp/world/WalkableGround.hpp"

#include <tuple>

namespace object_fps_pvp::world {

namespace Nav = GYO::Engine::Navigation;

namespace {

// Of two as large, the one that goes up the higher steps: it has every way the other has.
bool Smaller(const Nav::NavBody& a, const Nav::NavBody& b) {
    return std::tie(a.radius, a.height, b.maxStep) < std::tie(b.radius, b.height, a.maxStep);
}

// The best of all for a body (all's end: it fits none). bakedOf: the body one of them is baked for.
template <typename All, typename BakedOf>
auto BestFor(const All& all, const WalkShape& body, const float stepHeight, const BakedOf& bakedOf) {
    const auto fits = [&](const Nav::NavBody& baked) {
        return body.radius <= baked.radius && body.height + stepHeight < baked.height && baked.maxStep <= stepHeight;
    };
    auto best = all.end();
    for (auto one = all.begin(); one != all.end(); ++one) {
        const Nav::NavBody& baked = bakedOf(*one);
        if (!fits(baked)) continue;
        if (best == all.end() || Smaller(baked, bakedOf(*best))) best = one;
    }
    return best;
}

} // namespace

const Nav::NavMesh* SurfaceFor(const WalkableGround& ground, const WalkShape& body, const float stepHeight) {
    const auto best = BestFor(ground.surfaces, body, stepHeight, [](const Nav::NavMesh& surface) -> const Nav::NavBody& { return surface.Body(); });
    return best == ground.surfaces.end() ? nullptr : &*best;
}

std::optional<std::size_t> BodyFor(const std::span<const Nav::NavBody> bodies, const WalkShape& body, const float stepHeight) {
    const auto best = BestFor(bodies, body, stepHeight, [](const Nav::NavBody& one) -> const Nav::NavBody& { return one; });
    return best == bodies.end() ? std::nullopt : std::optional(static_cast<std::size_t>(best - bodies.begin()));
}

Nav::SearchReach ReachOfEnds(const Nav::NavMesh& surface) { return {surface.Body().radius, std::max(surface.Body().maxStep, kSameFloor)}; }

} // namespace object_fps_pvp::world
