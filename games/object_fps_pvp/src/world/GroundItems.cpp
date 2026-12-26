#include "object_fps_pvp/world/GroundItems.hpp"

#include "object_fps_pvp/world/GameSystems.hpp"
#include "object_fps_pvp/world/ItemRequests.hpp"
#include "world/GroundDerived.hpp"
#include "world/MoveItems.hpp"

#include "engine/math/linear/Quaternion.hpp"
#include "engine/physics_3d/Collider.hpp"

#include <string>

namespace object_fps_pvp::world {

namespace P = GYO::Engine::Physics3d;
namespace T = GYO::Engine::Transform;

P::Cuboid GroundBox(const GameRules& rules, const Item& item) { return P::Cuboid{rules.items[item.definition].ground.size * 0.5F}; }

T::Transform GroundPose(const GameRules& rules, const Item& item, const OnGround& lying) {
    T::Transform pose;
    pose.translation = lying.position + Math::Vec3{0.0F, 0.5F * rules.items[item.definition].ground.size.y, 0.0F};
    // A turn about +Y by the yaw takes +Z to the facing (sim::ViewDirection), as a target's.
    pose.rotation = Math::MakeQuaternionFromAxisAngle(Math::Vec3{0.0F, 1.0F, 0.0F}, lying.yaw);
    return pose;
}

namespace {

// Both ends, FixedUpdate/First: each item on the ground stands where its OnGround says (its pose made again when it
// differs), and the first time it is a reachable Sensor box (collider, Sensor, Interactable, the ground item reach); an item
// that carries them and is no longer on the ground (a Client told of a pickup) loses them. (The authority takes them
// off in the pickup's own batch: MoveItems.)
K::SystemResult PoseGroundItems(K::Query<K::Read<Item>, K::Read<OnGround>> lying, K::Query<K::Read<T::Transform>> poses,
                                K::Query<K::Read<Sensor>> sensors, K::Query<K::Read<Item>, K::Read<Sensor>, K::Without<OnGround>> lifted,
                                K::Res<GameRules> rules, GroundDerived commands) {
    lying.ForEach([&](const K::EntityId id, const Item& item, const OnGround& ground) {
        const T::Transform pose = GroundPose(*rules, item, ground);
        if (const T::Transform* now = poses.Get<T::Transform>(id); now == nullptr || !(*now == pose)) commands.Insert(id, pose);
        if (sensors.Contains(id)) return;
        commands.Insert(id, P::Collider{P::Shape{GroundBox(*rules, item)}});
        commands.Insert(id, Sensor{});
        commands.Insert(id, Interactable{});
        commands.Insert(id, InteractionReach{rules->tables.groundItems.reach});
    });
    lifted.ForEach([&](const K::EntityId id, const Item&, const Sensor&) { TakeGroundDerived(commands, id); });
    return {};
}
} // namespace

void RegisterGroundItems(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    // The requests to move carried items (their messages, the record, inbox and outbox and SendItemResults): MoveItems takes them.
    RegisterItemRequests(setup);
    r.AddSystem<&PoseGroundItems>(
        FixedSystem("PoseGroundItems", std::string(O::DefaultSchedules::first)));
    // The moves: ItemMoveSet and MoveItems.
    RegisterMoveItems(setup);
}
} // namespace object_fps_pvp::world
