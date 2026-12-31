#include "world/Corpses.hpp"

#include "object_fps_pvp/character/CharacterRig.hpp"
#include "object_fps_pvp/character/MonsterModel.hpp"
#include "object_fps_pvp/sim/PlayerAnimation.hpp"
#include "object_fps_pvp/world/Containers.hpp"
#include "object_fps_pvp/world/ContentHash.hpp"
#include "object_fps_pvp/world/GameSystems.hpp"
#include "object_fps_pvp/world/GroundItems.hpp"
#include "object_fps_pvp/world/Interaction.hpp"
#include "object_fps_pvp/world/ItemTree.hpp"
#include "object_fps_pvp/world/RoundEnd.hpp"

#include "engine/authority/Registrations.hpp"
#include "engine/net/NetModule.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/net/Replication.hpp"
#include "engine/physics_3d/Collider.hpp"
#include "engine/rollback/Registrations.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace object_fps_pvp::world {

namespace A = GYO::Engine::Authority;
namespace Base = GYO::Engine::Base;
namespace N = GYO::Engine::Net;
namespace P = GYO::Engine::Physics3d;
namespace RB = GYO::Engine::Rollback;
namespace T = GYO::Engine::Transform;
namespace WT = GYO::Engine::WorldTime;

void HashValue(K::Hasher& h, const Corpse& v) {
    HashValue(h, v.character);
    HashValue(h, v.user);
    for (const float value : {v.at.x, v.at.y, v.at.z, v.yaw}) HashValue(h, value);
    HashValue(h, v.tick);
    HashValue(h, v.of);
}

template <WallsOrSightlines Query>
Base::Result<K::EntityId, K::KernelError> SpawnCorpse(Corpse corpse, const Query& walls, const GameRules& rules, CorpseSpawn& spawn) {
    auto floor = GroundUnder(walls, rules, corpse.at, KindOf(rules, corpse).bodySize.radius);
    if (!floor) return Base::Err(K::KernelError(K::KernelErrorCode::SystemFailed, "object_fps_pvp: a corpse's ray failed: " + floor.error().message));
    corpse.at = *floor;
    return spawn.New(corpse);
}
template Base::Result<K::EntityId, K::KernelError> SpawnCorpse(Corpse, const Walls&, const GameRules&, CorpseSpawn&);
template Base::Result<K::EntityId, K::KernelError> SpawnCorpse(Corpse, const Sightlines&, const GameRules&, CorpseSpawn&);

Base::Result<bool, K::KernelError> LeaveOnCorpse(const K::EntityId dead, const CharacterKindId kind, const PlayerBody& body, const std::uint64_t user, const std::uint64_t tick,
                                                const Walls& walls, const GameRules& rules, const HeldQuery& held, const ItemQuery& items,
                                                CorpseSpawn& spawn, CorpseCommands& commands) {
    const HeldItems* list = held.Get<HeldItems>(dead);
    if (list == nullptr || list->empty()) return false;
    auto made = SpawnCorpse(Corpse{.character = kind.value, .user = user, .at = body.feet, .yaw = body.yaw, .tick = tick, .of = dead}, walls, rules, spawn);
    if (!made) return Base::Err(std::move(made).error());
    for (const K::EntityId item : *list) commands.Insert(item, ItemIn{*made, items.Get<ItemIn>(item)->slot});
    return true;
}

CorpseShape CorpseShapeOf(const character::CharacterDefinition& kind) {
    const std::vector<character::HitShape> lying =
        kind.rig ? character::PlaceHitShapes(kind, character::FinalDeathPose(*kind.rig), Math::Vec3{}, 0.0F) : character::PlaceFallen(kind);
    if (lying.empty()) {
        const float r = kind.bodySize.radius;
        const float half = 0.5F * kind.bodySize.height;
        return CorpseShape{Math::Vec3{0.0F, r, -half}, Math::Vec3{r, r, half}};
    }
    Math::Vec3 low{std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
    Math::Vec3 high = low * -1.0F;
    for (const character::HitShape& shape : lying) {
        // How far it reaches from its ends on each axis: a box turned, the sum of its half edges'.
        Math::Vec3 reach{shape.radius, shape.radius, shape.radius};
        if (shape.box) {
            reach = {};
            const Math::Vec3& half = shape.box->half;
            for (const Math::Vec3& edge : {Math::Vec3{half.x, 0.0F, 0.0F}, Math::Vec3{0.0F, half.y, 0.0F}, Math::Vec3{0.0F, 0.0F, half.z}}) {
                const Math::Vec3 turned = Math::Rotate(shape.box->rotation, edge);
                reach = reach + Math::Vec3{std::abs(turned.x), std::abs(turned.y), std::abs(turned.z)};
            }
        }
        for (const Math::Vec3& end : {shape.a, shape.b}) {
            low = Math::Vec3{std::min(low.x, end.x - reach.x), std::min(low.y, end.y - reach.y), std::min(low.z, end.z - reach.z)};
            high = Math::Vec3{std::max(high.x, end.x + reach.x), std::max(high.y, end.y + reach.y), std::max(high.z, end.z + reach.z)};
        }
    }
    return CorpseShape{(low + high) * 0.5F, (high - low) * 0.5F};
}

P::Cuboid CorpseBox(const CorpseShape& shape) { return P::Cuboid{shape.half}; }

T::Transform CorpsePose(const CorpseShape& shape, const Corpse& corpse) {
    T::Transform pose;
    // A turn about +Y by the yaw takes +Z to the facing (sim::ViewDirection), as an item's on the ground.
    pose.rotation = Math::MakeQuaternionFromAxisAngle(Math::Vec3{0.0F, 1.0F, 0.0F}, corpse.yaw);
    pose.translation = corpse.at + Math::Rotate(pose.rotation, shape.centre);
    return pose;
}

namespace {

N::Codec<Corpse> CorpseCodec() {
    return {[](N::NetWriter& w, const Corpse& v) {
                w.Value(v.character);
                w.Value(v.user);
                w.Value(v.at.x);
                w.Value(v.at.y);
                w.Value(v.at.z);
                w.Value(v.yaw);
                w.Value(v.tick);
                w.Value(v.of);
            },
            [](N::NetReader& r, Corpse& v) {
                return r.Value(v.character) && r.Value(v.user) && r.Value(v.at.x) && r.Value(v.at.y) && r.Value(v.at.z) && r.Value(v.yaw) &&
                       r.Value(v.tick) && r.Value(v.of);
            },
            // 2: who died.
            2};
}

// The authority, FixedUpdate/PostUpdate in ItemMoveSet, before MoveItems: where the death rules leave the items on a
// corpse (items.on_death), each player that died in this step (JudgeShots, StrikePlayers, MovePlayers and ApplyEffects,
// all before, wrote its death: Dead since this tick; a respawn takes a positive time, so none died and came back in one
// step), by ascending id, leaves what it holds itself on a corpse under its feet. By state, not a message: the fixed step
// writes none (rollback
// RB-E8). Its commands apply at the stage's end: MoveItems, later in the step, still sees the items on the dead, whose
// requests it refuses (NotAlive) and whose items no one else reaches. A player whose round is over (RoundOver) leaves
// none: it is settled after this frame's steps, and what it carried when it extracted is what it takes out.
K::SystemResult LeaveCorpses(K::Query<K::Read<PlayerCombat>, K::Read<PlayerBody>, K::Read<Owner>, K::Read<CharacterKindId>, K::Without<RoundOver>> players, HeldQuery held, ItemQuery items,
                             Walls walls, K::Res<GameRules> rules, K::Res<WT::Tick> tick, CorpseSpawn spawn, CorpseCommands commands) {
    if (rules->tables.death.onDeath != sim::ItemsOnDeath::Corpse) return {};
    const std::uint64_t now = tick->value;
    for (const K::EntityId id : players.Entities()) {
        const PlayerCombat& combat = *players.Get<PlayerCombat>(id);
        if (combat.life != sim::LifeState::Dead || combat.lifeTick != now) continue;
        auto left = LeaveOnCorpse(id, *players.Get<CharacterKindId>(id), *players.Get<PlayerBody>(id), players.Get<Owner>(id)->userId, now, walls, *rules, held, items, spawn, commands);
        if (!left) return Base::Err(std::move(left).error());
    }
    return {};
}

// The shape of each kind's corpses, made once a World has one: a World's rules are its own, never changed.
struct KeptCorpseShapes final {
    std::map<std::uint32_t, CorpseShape> byKind;
};

// Both ends, FixedUpdate/First: a corpse, the first time a World has it, lies as a Sensor box a player reaches (CorpsePose,
// CorpseBox; Interactable, the rules' interaction reach: no reach of its own) -- what a search's E and its reach look at
// (inventory-i4-corpse-search declaration 4.3) -- and holds the slots of its kind (its
// corpse_slots, else its equipment's) under its kind's corpse_name (Container, DisplayName: container-on-object declaration 2.2). A corpse is written once and never moves, so it is posed once.
K::SystemResult PoseCorpses(K::Query<K::Read<Corpse>, K::Without<Sensor>> corpses, K::Res<GameRules> rules,
                            K::CommandsFor<K::Inserts<T::Transform, P::Collider, Sensor, Interactable, Container, DisplayName>, K::Removes<>> commands,
                            K::Local<KeptCorpseShapes> kept) {
    corpses.ForEach([&](const K::EntityId id, const Corpse& corpse) {
        auto known = kept->byKind.find(corpse.character);
        if (known == kept->byKind.end()) {
            known = kept->byKind.emplace(corpse.character, CorpseShapeOf(KindOf(*rules, corpse))).first;
        }
        const CorpseShape& shape = known->second;
        const character::CharacterDefinition& kind = KindOf(*rules, corpse);
        commands.Insert(id, CorpsePose(shape, corpse));
        commands.Insert(id, P::Collider{P::Shape{CorpseBox(shape)}});
        commands.Insert(id, Sensor{});
        commands.Insert(id, Interactable{});
        commands.Insert(id, kind.corpseSlots != 0 ? Container{NumberedSlots{kind.corpseSlots}} : Container{BodySlots{corpse.character}});
        commands.Insert(id, DisplayName{OwnName{kind.corpseName ? kind.corpseName->text : std::string()}});
    });
    return {};
}

} // namespace

void RegisterCorpses(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    A::AuthorityEntry(setup).Component<Corpse>("Corpse", {.rollback = A::RollbackChoice::NoRollback});
    if (Networked(setup)) N::NetEntry(setup).Replicate<Corpse>("Corpse", CorpseCodec());
    // Decision data that does not roll back, as MoveItems writes: skipped while resimulating (the Match does not roll
    // back, a Client does not run it).
    K::SystemOptions leave = FixedSystem("LeaveCorpses", std::string(O::DefaultSchedules::postUpdate), {}, Networked(setup));
    leave.mounts.front().before = {MoveItemsSystem{}};
    leave.mounts.front().sets.push_back(ItemMoveSet{});
    RB::RollbackEntry(setup).SkipDuringResimulation(leave);
    r.AddSystem<&LeaveCorpses>(std::move(leave));
    r.AddSystem<&PoseCorpses>(FixedSystem("PoseCorpses", std::string(O::DefaultSchedules::first)));
}

} // namespace object_fps_pvp::world
