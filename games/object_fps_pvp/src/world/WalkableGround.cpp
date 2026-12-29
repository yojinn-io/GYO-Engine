#include "object_fps_pvp/world/WalkableGround.hpp"

#include <tuple>

namespace object_fps_pvp::world {

namespace Nav = GYO::Engine::Navigation;

const Nav::NavMesh* SurfaceFor(const WalkableGround& ground, const WalkShape& body, const float stepHeight) {
    const auto fits = [&](const Nav::NavBody& baked) {
        return body.radius <= baked.radius && body.height + stepHeight < baked.height && baked.maxStep <= stepHeight;
    };
    const Nav::NavMesh* best = nullptr;
    for (const Nav::NavMesh& surface : ground.surfaces) {
        const Nav::NavBody& baked = surface.Body();
        if (!fits(baked)) continue;
        if (best == nullptr || std::tie(baked.radius, baked.height) < std::tie(best->Body().radius, best->Body().height)) best = &surface;
    }
    return best;
}

} // namespace object_fps_pvp::world
