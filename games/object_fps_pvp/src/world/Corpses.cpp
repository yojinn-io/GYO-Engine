#include "world/Corpses.hpp"

#include "object_fps_pvp/world/ContentHash.hpp"
#include "object_fps_pvp/world/GameSystems.hpp"
#include "object_fps_pvp/world/GroundItems.hpp"

#include "engine/authority/Registrations.hpp"
#include "engine/net/NetModule.hpp"
#include "engine/net/Replication.hpp"
#include "engine/rollback/Registrations.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <string>
#include <utility>

namespace object_fps_pvp::world {

namespace A = GYO::Engine::Authority;
namespace Base = GYO::Engine::Base;
namespace N = GYO::Engine::Net;
namespace RB = GYO::Engine::Rollback;
namespace WT = GYO::Engine::WorldTime;

void HashValue(K::Hasher& h, const Corpse& v) {
    HashValue(h, v.character);
    HashValue(h, v.user);
    for (const float value : {v.at.x, v.at.y, v.at.z, v.yaw}) HashValue(h, value);
    HashValue(h, v.tick);
}

Base::Result<bool, K::KernelError> LeaveOnCorpse(const K::EntityId dead, const PlayerBody& body, const std::uint64_t user, const std::uint64_t tick,
                                                const Walls& walls, const GameRules& rules, const HeldQuery& held, const ItemQuery& items,
                                                CorpseSpawn& spawn, CorpseCommands& commands) {
    const HeldItems* list = held.Get<HeldItems>(dead);
    if (list == nullptr || list->empty()) return false;
    auto floor = GroundUnder(walls, rules, body.feet, rules.body.radius);
    if (!floor) return Base::Err(K::KernelError(K::KernelErrorCode::SystemFailed, "object_fps_pvp: a corpse's ray failed: " + floor.error().message));
    auto made = spawn.New(Corpse{.character = 0, .user = user, .at = *floor, .yaw = body.yaw, .tick = tick});
    if (!made) return Base::Err(std::move(made).error());
    for (const K::EntityId item : *list) commands.Insert(item, ItemIn{*made, items.Get<ItemIn>(item)->slot});
    return true;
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
            },
            [](N::NetReader& r, Corpse& v) {
                return r.Value(v.character) && r.Value(v.user) && r.Value(v.at.x) && r.Value(v.at.y) && r.Value(v.at.z) && r.Value(v.yaw) &&
                       r.Value(v.tick);
            },
            1};
}

// The authority, FixedUpdate/PostUpdate in ItemMoveSet, before MoveItems: where the death rules leave the items on a
// corpse (items.on_death), each player that died in this step (JudgeShots and MovePlayers, both before, wrote its death:
// Dead since this tick; a respawn takes a positive time, so none died and came back in one step), by ascending id,
// leaves what it holds itself on a corpse under its feet. By state, not a message: the fixed step writes none (rollback
// RB-E8). Its commands apply at the stage's end: MoveItems, later in the step, still sees the items on the dead, whose
// requests it refuses (NotAlive) and whose items no one else reaches.
K::SystemResult LeaveCorpses(K::Query<K::Read<PlayerCombat>, K::Read<PlayerBody>, K::Read<Owner>> players, HeldQuery held, ItemQuery items,
                             Walls walls, K::Res<GameRules> rules, K::Res<WT::Tick> tick, CorpseSpawn spawn, CorpseCommands commands) {
    if (rules->tables.death.onDeath != sim::ItemsOnDeath::Corpse) return {};
    const std::uint64_t now = tick->value;
    for (const K::EntityId id : players.Entities()) {
        const PlayerCombat& combat = *players.Get<PlayerCombat>(id);
        if (combat.life != sim::LifeState::Dead || combat.lifeTick != now) continue;
        auto left = LeaveOnCorpse(id, *players.Get<PlayerBody>(id), players.Get<Owner>(id)->userId, now, walls, *rules, held, items, spawn, commands);
        if (!left) return Base::Err(std::move(left).error());
    }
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
}

} // namespace object_fps_pvp::world
