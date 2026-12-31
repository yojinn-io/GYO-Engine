#include "object_fps_pvp/world/WalkableGround.hpp"

#include <tuple>

namespace object_fps_pvp::world {

namespace Nav = GYO::Engine::Navigation;

namespace {

// Of two as large, the one that goes up the higher steps: it has every way the other has.
bool Smaller(const Nav::NavBody& a, const Nav::NavBody& b) {
    return std::tie(a.radius, a.height, b.maxStep) < std::tie(b.radius, b.height, a.maxStep);
}

} // namespace

const Nav::NavMesh* SurfaceFor(const WalkableGround& ground, const WalkShape& body, const float stepHeight) {
    const auto fits = [&](const Nav::NavBody& baked) {
        return body.radius <= baked.radius && body.height + stepHeight < baked.height && baked.maxStep <= stepHeight;
    };
    const Nav::NavMesh* best = nullptr;
    for (const Nav::NavMesh& surface : ground.surfaces) {
        const Nav::NavBody& baked = surface.Body();
        if (!fits(baked)) continue;
        if (best == nullptr || Smaller(baked, best->Body())) best = &surface;
    }
    return best;
}

Nav::SearchReach ReachOfEnds(const Nav::NavMesh& surface) { return {surface.Body().radius, std::max(surface.Body().maxStep, kSameFloor)}; }

} // namespace object_fps_pvp::world
