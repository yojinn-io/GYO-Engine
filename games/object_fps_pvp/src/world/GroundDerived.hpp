#pragma once

// What an item on the ground carries besides OnGround (PoseGroundItems derives it; MoveItems takes it off in a
// pickup's own batch).

#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/Interaction.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/physics_3d/Collider.hpp"
#include "engine/transform/Transform.hpp"

namespace object_fps_pvp::world {

// What an item on the ground carries besides OnGround, derived from it at both ends: its pose, its box as a Sensor
// collider, Interactable and the rules' ground item reach.
using GroundDerived = K::CommandsFor<K::Inserts<GYO::Engine::Transform::Transform, GYO::Engine::Physics3d::Collider, Sensor, Interactable, InteractionReach>,
                                     K::Removes<GYO::Engine::Transform::Transform, GYO::Engine::Physics3d::Collider, Sensor, Interactable, InteractionReach>>;

template <class Commands>
void TakeGroundDerived(Commands& commands, const K::EntityId id) {
    commands.template Remove<GYO::Engine::Transform::Transform>(id);
    commands.template Remove<GYO::Engine::Physics3d::Collider>(id);
    commands.template Remove<Sensor>(id);
    commands.template Remove<Interactable>(id);
    commands.template Remove<InteractionReach>(id);
}

} // namespace object_fps_pvp::world
