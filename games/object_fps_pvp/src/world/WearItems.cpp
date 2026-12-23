#include "object_fps_pvp/world/WearItems.hpp"

#include "object_fps_pvp/world/CarriedWire.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/FinalStats.hpp"
#include "object_fps_pvp/world/GameSystems.hpp"
#include "object_fps_pvp/world/GroundItems.hpp"
#include "object_fps_pvp/world/NetChannels.hpp"
#include "world/Wielding.hpp"

#include "engine/net/NetModule.hpp"
#include "engine/net/Replication.hpp"
#include "engine/rollback/Registrations.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <algorithm>
#include <string>
#include <utility>

namespace object_fps_pvp::world {

namespace N = GYO::Engine::Net;
namespace RB = GYO::Engine::Rollback;
namespace WT = GYO::Engine::WorldTime;

WearPlan PlanWear(const CarriedPlan& plan, const K::EntityId player, const std::span<const WornItem> worn) {
    WearPlan wear;
    wear.stays.assign(plan.items.size(), 0);
    std::vector<bool> used(worn.size(), false);
    const auto roundsOf = [](const PlannedItem& item) { return item.magazine ? std::optional(item.magazine->rounds) : std::nullopt; };
    const auto countOf = [](const PlannedItem& item) { return item.stack ? std::optional(item.stack->count) : std::nullopt; };
    const auto alike = [&](const PlannedItem& item, const WornItem& have) {
        return have.entry.item == item.item && have.rounds == roundsOf(item) && have.entry.count == countOf(item);
    };
    // In its place: its holder stays (the player, or a container that is one of the worn) and has it in that slot. The
    // plan has a container before what is inside it, so its holder is settled as far as this turn goes.
    const auto inPlace = [&](const PlannedItem& item, const WornItem& have) {
        const K::EntityId holder = item.parent ? wear.stays[*item.parent] : player;
        return holder != 0 && have.entry.in == holder && have.entry.slot == item.slot;
    };
    const auto match = [&](const auto& same) {
        for (std::size_t i = 0; i < plan.items.size(); ++i) {
            if (wear.stays[i] != 0) continue;
            for (std::size_t w = 0; w < worn.size(); ++w) {
                if (used[w] || !same(plan.items[i], worn[w])) continue;
                wear.stays[i] = worn[w].entry.id;
                used[w] = true;
                break;
            }
        }
    };
    match([&](const PlannedItem& item, const WornItem& have) { return alike(item, have) && inPlace(item, have); });
    match(alike);
    match([&](const PlannedItem& item, const WornItem& have) { return item.stack && have.entry.count && have.entry.item == item.item && inPlace(item, have); });
    for (std::size_t w = 0; w < worn.size(); ++w) {
        if (!used[w]) wear.gone.push_back(worn[w].entry.id);
    }
    return wear;
}

namespace {

// A plan's items in one holder (parent: its index; none: the player), named by its slots.
std::vector<CarriedItem> PlannedIn(const GameRules& rules, const CarriedPlan& plan, const std::optional<std::uint32_t> parent,
                                   const std::span<const sim::EquipmentSlot> slots) {
    std::map<std::uint32_t, CarriedItem> bySlot;
    for (std::uint32_t i = 0; i < plan.items.size(); ++i) {
        const PlannedItem& item = plan.items[i];
        if (item.parent != parent) continue;
        const sim::ItemDefinition& definition = rules.items[item.item.definition];
        bySlot.emplace(item.slot, CarriedItem{definition.id, slots[item.slot - 1].name, item.magazine ? item.magazine->rounds : 0,
                                              item.stack ? item.stack->count : 0, PlannedIn(rules, plan, i, definition.container)});
    }
    std::vector<CarriedItem> list;
    for (auto& [slot, item] : bySlot) list.push_back(std::move(item));
    return list;
}

} // namespace

std::vector<CarriedItem> WornList(const GameRules& rules, const std::uint64_t userId, const std::span<const CarriedItem> list) {
    return PlannedIn(rules, PlanCarried(rules, userId, list), std::nullopt, rules.slots);
}

namespace {

using WearCommands = K::CommandsFor<K::Inserts<ItemIn, WeaponTiming, Magazine, Stack>, K::Removes<>>;

// The weapon a planned item puts in one of the player's own weapon slots.
bool InHandSlot(const GameRules& rules, const PlannedItem& item) { return !item.parent && item.weapon && CanWield(rules, item.slot); }

// The hand after the items took the list's places, as after a player's own moves (MoveItems' HandFollows): it goes with
// its weapon from weapon slot to weapon slot; then SwitchWeapons is told of one weapon to take out at most -- another one
// in the slot in hand, else the first (by slot) that came into a weapon slot. made: the entity of each planned item.
void HandFollowsList(const GameRules& rules, const CarriedPlan& plan, const std::span<const K::EntityId> made, const ItemTree& before, const K::EntityId player,
                     K::Query<K::Write<ActiveItem>>& hands, K::MessageWriter<WeaponTaken>& taken, const std::uint64_t now) {
    auto cell = hands.GetMut<ActiveItem>(player);
    if (!cell) return;
    ActiveItem active = cell.Read();
    // The weapon in a weapon slot of the player's: where the list has it now.
    const auto weaponIn = [&](const std::uint32_t slot) -> K::EntityId {
        const HeldEntry* entry = slot != 0 && CanWield(rules, slot) ? before.In(player, slot) : nullptr;
        return entry != nullptr && BaseWeaponRules(rules, entry->item) != nullptr ? entry->id : 0;
    };
    const K::EntityId inHand = weaponIn(active.slot);
    FollowWeapons(active, [&](const std::uint32_t slot) {
        const K::EntityId weapon = weaponIn(slot);
        for (std::size_t i = 0; weapon != 0 && i < made.size(); ++i) {
            if (made[i] == weapon && InHandSlot(rules, plan.items[i])) return plan.items[i].slot;
        }
        return slot;
    });
    if (!(active == cell.Read())) cell.Get() = active;
    std::optional<std::pair<std::uint32_t, K::EntityId>> first;
    for (std::size_t i = 0; i < made.size(); ++i) {
        const PlannedItem& item = plan.items[i];
        if (!InHandSlot(rules, item)) continue;
        if (item.slot == active.slot) {
            if (made[i] == inHand) continue;
            taken.Send(WeaponTaken{player, made[i], now});
            return;
        }
        const HeldEntry* was = before.Find(made[i]);
        const bool fromWeaponSlot = was != nullptr && was->in == player && CanWield(rules, was->slot);
        if (!fromWeaponSlot && (!first || item.slot < first->first)) first = {item.slot, made[i]};
    }
    if (first) taken.Send(WeaponTaken{player, first->second, now});
}

// The authority: each user's list waiting, once its player is there: what the player carries becomes the list's
// (PlanCarried: an entry it refuses is not worn; the save keeps it). A list where nothing is worn is dropped.
K::SystemResult WearItems(K::ResMut<WornLists> lists, K::Query<K::Read<Owner>> players, HeldQuery held, ItemQuery items, K::Query<K::Read<Magazine>> magazines,
                          K::Query<K::Write<Stack>> stacks, K::Query<K::Write<ActiveItem>> hands, K::Res<GameRules> rules, K::Res<WT::Tick> tick,
                          K::Spawn<K::Bundle<Item, ItemIn>> spawn, WearCommands commands, K::Despawn despawn, K::MessageWriter<WeaponTaken> taken) {
    if (lists.Read().byUser.empty()) return {};
    if (!rules->tables.entry.Wears()) {
        lists->byUser.clear();
        return {};
    }
    for (const K::EntityId player : players.Entities()) {
        const std::uint64_t user = players.Get<Owner>(player)->userId;
        const auto found = lists.Read().byUser.find(user);
        if (found == lists.Read().byUser.end()) continue;
        const CarriedPlan plan = PlanCarried(*rules, user, found->second);
        lists->byUser.erase(user);
        const ItemTree before = ItemTree::OfPlayer(*rules, held, items, stacks, player);
        std::vector<WornItem> worn;
        for (const HeldEntry& entry : before.Entries()) {
            const Magazine* magazine = magazines.Get<Magazine>(entry.id);
            worn.push_back(WornItem{entry, magazine != nullptr ? std::optional(magazine->rounds) : std::nullopt});
        }
        const WearPlan wear = PlanWear(plan, player, worn);
        std::vector<K::EntityId> made;
        made.reserve(plan.items.size());
        for (std::size_t i = 0; i < plan.items.size(); ++i) {
            const PlannedItem& item = plan.items[i];
            // The plan has a container before what is inside it.
            const ItemIn place{item.parent ? made[*item.parent] : player, item.slot};
            if (const K::EntityId stays = wear.stays[i]; stays != 0) {
                made.push_back(stays);
                const HeldEntry& was = *before.Find(stays);
                if (!(ItemIn{was.in, was.slot} == place)) commands.Insert(stays, place);
                if (item.stack && was.count != item.stack->count) stacks.GetMut<Stack>(stays)->count = item.stack->count;
                continue;
            }
            auto id = spawn.New(item.item, place);
            if (!id) return GYO::Engine::Base::Err(std::move(id).error());
            made.push_back(*id);
            if (item.weapon) commands.Insert(*id, WeaponTiming{});
            if (item.magazine) commands.Insert(*id, *item.magazine);
            if (item.stack) commands.Insert(*id, *item.stack);
        }
        // After what was inside one of them has left it.
        for (const K::EntityId item : wear.gone) despawn.Entity(item);
        HandFollowsList(*rules, plan, made, before, player, hands, taken, tick->value);
    }
    return {};
}

// Local World, Main/PostUpdate (as AskLocalItemRequests): the lists its own Client sent.
K::SystemResult TakeLocalWornLists(K::MessageReader<WearCarried> sent, K::Res<LocalUser> user, K::ResMut<WornLists> lists) {
    for (const WearCarried* list : sent.Read()) lists->byUser[user->userId] = list->items;
    return {};
}

} // namespace

void RegisterWearItems(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.Message<WearCarried>({.name = "WearCarried"});
    r.Resource<WornLists>({.name = "object_fps_pvp.WornLists"});
    setup.Prepare([](K::World& world) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
        world.SetResource(WornLists{});
        return {};
    });
    if (Networked(setup)) {
        N::NetEntry(setup).ClientMessage<WearCarried>("WearCarried", std::string(kMatchFlowChannel), WearCarriedCodec());
    } else {
        r.AddSystem<&TakeLocalWornLists>(FrameSystem("TakeLocalWornLists", std::string(O::DefaultSchedules::postUpdate)));
    }
    // As MoveItems: it writes where an item is, which only the authority says, and is never resimulated.
    K::SystemOptions wear =
        FixedSystem(std::string(WearItemsSystem::kName), std::string(O::DefaultSchedules::postUpdate), {MoveItemsSystem{}}, Networked(setup));
    wear.mounts.front().sets.push_back(ItemMoveSet{});
    RB::RollbackEntry(setup).SkipDuringResimulation(wear);
    r.AddSystem<&WearItems>(std::move(wear));
}

} // namespace object_fps_pvp::world
