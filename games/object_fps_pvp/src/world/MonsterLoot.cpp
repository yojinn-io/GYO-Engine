#include "object_fps_pvp/world/MonsterLoot.hpp"

#include "object_fps_pvp/sim/CombatRules.hpp"
#include "object_fps_pvp/world/Carried.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/GameSystems.hpp"
#include "object_fps_pvp/world/GroundItems.hpp"
#include "object_fps_pvp/world/Loot.hpp"
#include "object_fps_pvp/world/Monsters.hpp"
#include "object_fps_pvp/world/Search.hpp"
#include "world/Corpses.hpp"
#include "world/DespawnHeld.hpp"
#include "world/DropPlace.hpp"

#include "engine/authority/Registrations.hpp"
#include "engine/base/Assert.hpp"
#include "engine/math/scalar/Angle.hpp"
#include "engine/rollback/Registrations.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>
#include <set>
#include <string>
#include <utility>

namespace object_fps_pvp::world {

namespace A = GYO::Engine::Authority;
namespace Base = GYO::Engine::Base;
namespace P = GYO::Engine::Physics3d;
namespace RB = GYO::Engine::Rollback;
namespace WT = GYO::Engine::WorldTime;

void HashValue(K::Hasher& h, const MonsterDrop& v) {
    HashValue(h, v.spawn);
    HashValue(h, v.point);
    HashValue(h, v.turn);
}

void HashValue(K::Hasher& h, const MonsterRemains& v) { HashValue(h, v.goneTick); }

namespace {

// What makes the items a monster leaves, and marks what goes again.
struct LootMaking final {
    using ParamFields = K::TypeList<CorpseSpawn, K::Spawn<K::Bundle<Item, ItemIn>>, K::Spawn<K::Bundle<Item, OnGround>>,
                                    K::CommandsFor<K::Inserts<MonsterRemains, WeaponTiming, Magazine, Stack>, K::Removes<MonsterDrop>>>;
    CorpseSpawn corpses;
    K::Spawn<K::Bundle<Item, ItemIn>> held;
    K::Spawn<K::Bundle<Item, OnGround>> lying;
    K::CommandsFor<K::Inserts<MonsterRemains, WeaponTiming, Magazine, Stack>, K::Removes<MonsterDrop>> commands;
};

// Where the index-th of count items lies: the first under the feet, the others around them, evenly turned.
template <WallsOrSightlines Query>
Base::Result<OnGround, P::Physics3dError> ScatterPlace(const Query& walls, const GameRules& rules, const MonsterBody& body, const float radius,
                                                       const std::size_t index, const std::size_t count) {
    if (index == 0) {
        auto floor = GroundUnder(walls, rules, body.feet, radius);
        if (!floor) return Base::Err(std::move(floor).error());
        return OnGround{*floor, body.yaw};
    }
    const float turn = 2.0F * std::numbers::pi_v<float> * static_cast<float>(index - 1) / static_cast<float>(count - 1);
    return DropPlace(walls, rules, body.feet, radius, Math::WrapRadians(body.yaw + turn));
}

// The authority: each dead monster that still has its MonsterDrop, by ascending id. By state, not by who killed it: a
// shot (JudgeShots) and a fall off the arena (the mind's) write its death alike.
K::SystemResult DropMonsterLoot(K::Query<K::Read<MonsterDrop>, K::Read<MonsterHealth>, K::Read<MonsterBody>, K::Read<CharacterKindId>> monsters, Walls walls, Sightlines sightlines,
                                K::Res<GameRules> rules, K::Res<LootSeed> seed, K::Res<WT::Tick> tick, K::Res<WT::ActiveTime> time, LootMaking make) {
    const std::uint64_t now = tick->value;
    for (const K::EntityId id : monsters.Entities()) {
        if (monsters.Get<MonsterHealth>(id)->Alive()) continue;
        const MonsterDrop& drop = *monsters.Get<MonsterDrop>(id);
        const MonsterBody& body = *monsters.Get<MonsterBody>(id);
        const CharacterKindId kind = *monsters.Get<CharacterKindId>(id);
        const std::optional<MonsterLoot>& loot = rules->monsterSpawns[drop.spawn].loot;
        GYO_ASSERT(loot && "a monster has a MonsterDrop only of a spawn with loot (SpawnMonsters)");
        make.commands.Remove<MonsterDrop>(id);
        const CarriedPlan plan = PlanFromFirstSlot(RollLoot(rules->loot, TablesOf(*rules), loot->table, LootKey{seed->value, LootSource::Monster, drop.point, drop.turn}));
        const MonsterRemains remains{loot->seconds ? now + sim::TicksFor(*loot->seconds, static_cast<std::uint64_t>(time->delta)) : MonsterRemains::kNever};
        const auto insert = [&](const K::EntityId item, auto component) { make.commands.Insert(item, std::move(component)); };
        switch (loot->to) {
        case LootPlace::Corpse: {
            GYO_ASSERT(plan.items.size() <= KindOf(*rules, kind).corpseSlots && "a corpse holds what its spawn's table gives (ParseMonsterSpawn)");
            auto corpse = SpawnCorpse(Corpse{.character = kind.value, .at = body.feet, .yaw = body.yaw, .tick = now, .of = id}, sightlines, *rules, make.corpses);
            if (!corpse) return Base::Err(std::move(corpse).error());
            make.commands.Insert(*corpse, remains);
            auto made = MakeCarried(plan, *corpse, [&](const Item& item, const ItemIn& in) { return make.held.New(item, in); }, insert);
            if (!made) return made;
            break;
        }
        case LootPlace::Ground:
            for (std::size_t i = 0; i < plan.items.size(); ++i) {
                // One that stands in the way stands in its own box; another's things do not fall into such a box beside it.
                const character::CharacterDefinition& of = KindOf(*rules, kind);
                auto place = of.solidPart != sim::HitPart::None ? ScatterPlace(sightlines, *rules, body, of.bodySize.radius, i, plan.items.size())
                                                                : ScatterPlace(walls, *rules, body, of.bodySize.radius, i, plan.items.size());
                if (!place) return PhysicsFailed(place.error());
                auto item = make.lying.New(plan.items[i].item, *place);
                if (!item) return Base::Err(std::move(item).error());
                InsertStates(plan.items[i], *item, insert);
                if (loot->seconds) make.commands.Insert(*item, remains);
            }
            break;
        }
    }
    return {};
}

// The authority: what a monster left goes when its time is over, and a corpse with nothing in it as soon as somebody has
// searched it whole (it would lie over the next one's); neither while anybody searches it -- also one that is done and
// still in reach (SearchItems), so a page never closes over it. What a player put in goes with it.
K::SystemResult ClearRemains(K::Query<K::Read<MonsterRemains>> left, K::Query<K::Read<Corpse>> corpses, HeldQuery held,
                             K::Query<K::Read<Searching>, K::Read<Revealed>> searchers, K::Res<WT::Tick> tick, K::Despawn despawn) {
    if (left.Entities().empty()) return {};
    std::set<K::EntityId> searched;
    std::set<K::EntityId> known;
    searchers.ForEach([&](const K::EntityId, const Searching& searching, const Revealed& revealed) {
        searched.insert(searching.holder);
        known.insert(revealed.done.begin(), revealed.done.end());
    });
    left.ForEach([&](const K::EntityId id, const MonsterRemains& remains) {
        if (searched.contains(id)) return;
        const HeldItems* items = held.Get<HeldItems>(id);
        const bool emptied = corpses.Contains(id) && known.contains(id) && (items == nullptr || items->empty());
        if (tick->value < remains.goneTick && !emptied) return;
        DespawnHeld(id, held, despawn);
        despawn.Entity(id);
    });
    return {};
}

// The authority, FixedUpdate/Last as SearchItems: what a monster left and somebody took off the ground this step is
// theirs and goes no more, also one dropped again in the same step.
K::SystemResult KeepTaken(K::MessageReader<TakenOffGround> taken, K::Query<K::Read<MonsterRemains>> left,
                          K::CommandsFor<K::Inserts<>, K::Removes<MonsterRemains>> commands) {
    for (const TakenOffGround* message : taken.Read()) {
        if (left.Contains(message->item)) commands.Remove<MonsterRemains>(message->item);
    }
    return {};
}

} // namespace

void RegisterMonsterLoot(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    A::AuthorityEntry authority(setup);
    authority.Component<MonsterDrop>("MonsterDrop", {.rollback = A::RollbackChoice::NoRollback});
    authority.Component<MonsterRemains>("MonsterRemains", {.rollback = A::RollbackChoice::NoRollback});
    // Writers of decision data that does not roll back: never resimulated (as MoveItems).
    K::SystemOptions drop = FixedSystem("DropMonsterLoot", std::string(O::DefaultSchedules::postUpdate), {}, Networked(setup));
    drop.mounts.front().before = {MoveItemsSystem{}};
    drop.mounts.front().sets.push_back(ItemMoveSet{});
    RB::RollbackEntry(setup).SkipDuringResimulation(drop);
    r.AddSystem<&DropMonsterLoot>(std::move(drop));
    K::SystemOptions clear = FixedSystem("ClearRemains", std::string(O::DefaultSchedules::update), {}, Networked(setup));
    RB::RollbackEntry(setup).SkipDuringResimulation(clear);
    r.AddSystem<&ClearRemains>(std::move(clear));
    K::SystemOptions keep = FixedSystem("KeepTaken", std::string(O::DefaultSchedules::last), {}, Networked(setup));
    RB::RollbackEntry(setup).SkipDuringResimulation(keep);
    r.AddSystem<&KeepTaken>(std::move(keep));
}

} // namespace object_fps_pvp::world
