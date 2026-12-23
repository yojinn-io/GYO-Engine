#include "object_fps_pvp/world/LootChests.hpp"

#include "object_fps_pvp/world/Carried.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/Fixtures.hpp"
#include "object_fps_pvp/world/GameSystems.hpp"
#include "object_fps_pvp/world/Loot.hpp"

#include "engine/authority/Registrations.hpp"
#include "engine/base/Assert.hpp"
#include "engine/rollback/Registrations.hpp"

#include <cstdint>
#include <string>
#include <utility>

namespace object_fps_pvp::world {

namespace A = GYO::Engine::Authority;
namespace RB = GYO::Engine::Rollback;

void HashValue(K::Hasher& h, const ChestFilled& v) { HashValue(h, static_cast<std::uint8_t>(v.filled ? 1 : 0)); }

namespace {

// What a chest's table gives, each item in the next slot from the first.
CarriedPlan PlanChest(const GameRules& rules, const LootChest& chest, const LootKey& key) {
    CarriedPlan plan;
    for (ItemInstance& made : RollLoot(rules.loot, TablesOf(rules), chest.table, key)) {
        PlannedItem item;
        item.item = made.item;
        item.slot = static_cast<std::uint32_t>(plan.items.size()) + 1;
        item.weapon = made.weapon;
        item.magazine = std::move(made.magazine);
        item.stack = std::move(made.stack);
        plan.items.push_back(std::move(item));
    }
    GYO_ASSERT(plan.items.size() <= chest.slots && "a chest's table fits its slots (ReadChest)");
    return plan;
}

// The authority, FixedUpdate/Update: each chest not filled yet, by ascending id, is given its table's roll. The key names
// the chest, so nothing the players do changes what lies in it.
K::SystemResult FillChests(K::Query<K::Read<LootChest>, K::Write<ChestFilled>> chests, K::Res<GameRules> rules, K::Res<LootSeed> seed,
                           K::Spawn<K::Bundle<Item, ItemIn>> spawn, K::CommandsFor<K::Inserts<WeaponTiming, Magazine, Stack>, K::Removes<>> commands) {
    for (const K::EntityId id : chests.Entities()) {
        auto state = chests.GetMut<ChestFilled>(id);
        if (state.Read().filled) continue;
        state->filled = true;
        const CarriedPlan plan = PlanChest(*rules, *chests.Get<LootChest>(id), LootKey{seed->value, LootSource::Chest, id, 0});
        auto made = MakeCarried(plan, id, [&](const Item& item, const ItemIn& in) { return spawn.New(item, in); },
                                [&](const K::EntityId item, auto component) { commands.Insert(item, std::move(component)); });
        if (!made) return made;
    }
    return {};
}

} // namespace

void RegisterLootChests(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.Component<LootChest>({.name = "LootChest"});
    A::AuthorityEntry(setup).Component<ChestFilled>("ChestFilled", {.rollback = A::RollbackChoice::NoRollback});
    // As SpawnPickups: a writer of decision data that does not roll back, never resimulated.
    K::SystemOptions fill = FixedSystem("FillChests", std::string(O::DefaultSchedules::update), {}, Networked(setup));
    RB::RollbackEntry(setup).SkipDuringResimulation(fill);
    r.AddSystem<&FillChests>(std::move(fill));
}

} // namespace object_fps_pvp::world
