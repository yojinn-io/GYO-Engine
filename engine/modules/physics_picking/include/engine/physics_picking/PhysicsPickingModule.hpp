#pragma once

// physics_picking (docs/architecture/target/v2/picking.zh-Hant.md, section backends; avian's and bevy_rapier's
// picking backends): picking's backend for physics_3d's Collider. It mounts PickColliders with
// WorldPicking::BackendMount: for each ray of WorldPicking::PointerRays whose camera is a Camera3d, every collider the
// ray meets, however far (Physics3d::RayHits, with physics_3d's rules: the pose is the Transform of an entity without
// ChildOf, its scale exactly 1). Each hit's depth is its distance from the near plane along the ray, its position the
// point in the world, its normal the collider's surface normal there; a ray that starts inside a collider hits it at
// depth 0 with a zero normal (a first-person camera inside its player's collider: give that body Pickable{false, false}).
// One PointerHits per pointer and camera that hit something, PickOrder{camera's order, 0, 0}, by ascending EntityId.
// It reads Pickable not, and does not stop at a collider that blocks: StepPicking does (picking PK-3). A query error
// (a collider with a scale other than 1) is the System's error: the World stops, as it does for any spatial query.
//
// The World needs world_picking, physics_3d, camera and transform.

#include "engine/orchestration/Module.hpp"
#include "engine/orchestration/Setup.hpp"

namespace GYO::Engine::PhysicsPicking {

class PhysicsPickingModule final : public Orchestration::Module {
public:
    PhysicsPickingModule() = default;

    void Build(Orchestration::WorldSetup& setup) override;
};

} // namespace GYO::Engine::PhysicsPicking
