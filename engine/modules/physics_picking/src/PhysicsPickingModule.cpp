#include "engine/physics_picking/PhysicsPickingModule.hpp"

#include <limits>
#include <string>
#include <utility>
#include <vector>

#include "engine/base/Result.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/kernel/KernelError.hpp"
#include "engine/kernel/Params.hpp"
#include "engine/kernel/Registry.hpp"
#include "engine/kernel/Relationship.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/physics_3d/Collider.hpp"
#include "engine/physics_3d/SpatialQuery.hpp"
#include "engine/picking/Hits.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/world_picking/WorldPickingModule.hpp"

namespace GYO::Engine::PhysicsPicking {

namespace {

using SystemResult = Base::Result<void, Kernel::KernelError>;

struct PickCollidersSystem final {
    static constexpr std::string_view kName = "PickColliders";
};

using CamerasQuery = Kernel::Query<Kernel::Read<Camera::Camera>, Kernel::With<Camera::Camera3d>>;
using CollidersQuery =
    Kernel::Query<Kernel::Read<Physics3d::Collider>, Kernel::Read<Transform::Transform>, Kernel::Without<Kernel::ChildOf>>;

// A collider's hit as picking's: the ray is normalized, so t is the distance from the near plane.
Picking::HitData HitOf(const Physics3d::RayHit& hit, const Math::Ray& ray, const Kernel::EntityId camera) {
    Picking::HitData data;
    data.camera = camera;
    data.depth = hit.t;
    data.position = Math::PointAt(ray, hit.t);
    data.normal = hit.normal;
    return data;
}

SystemResult PickColliders(Kernel::Res<WorldPicking::PointerRays> rays, CamerasQuery cameras, CollidersQuery colliders,
                           Kernel::MessageWriter<Picking::PointerHits> out) {
    for (const WorldPicking::PointerRays::Entry& entry : rays->All()) {
        const Camera::Camera* camera = cameras.Get<Camera::Camera>(entry.camera);
        if (camera == nullptr) continue;
        auto met = Physics3d::RayHits(colliders, entry.ray, std::numeric_limits<float>::infinity());
        if (!met) {
            return Base::Err(Kernel::KernelError(Kernel::KernelErrorCode::SystemFailed,
                                                 "physics_picking: a pointer's ray query failed: " + met.error().message,
                                                 met.error().detail));
        }
        if (met->empty()) continue;
        Picking::PointerHits hits{.pointer = entry.pointer, .order = {camera->order, 0, 0}, .picks = {}};
        hits.picks.reserve(met->size());
        for (const Physics3d::EntityRayHit& hit : *met) hits.picks.emplace_back(hit.entity, HitOf(hit.hit, entry.ray, entry.camera));
        out.Send(std::move(hits));
    }
    return {};
}

} // namespace

void PhysicsPickingModule::Build(Orchestration::WorldSetup& setup) {
    Kernel::SystemOptions pick;
    pick.name = std::string(PickCollidersSystem::kName);
    pick.mounts.push_back(WorldPicking::BackendMount(setup));
    setup.Registrar().AddSystem<&PickColliders>(std::move(pick));
}

} // namespace GYO::Engine::PhysicsPicking
