#pragma once

// What the tests of a search share (SearchTests, LootChestTests): a Match whose test lays holders down, presses E at them and
// waits for what the search reveals.

#include "ItemTestSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/sim/CombatRules.hpp"
#include "object_fps_pvp/world/Loot.hpp"
#include "object_fps_pvp/world/Search.hpp"

#include "engine/transform/Transform.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <tuple>
#include <utility>
#include <vector>

namespace object_fps_pvp::test {

inline constexpr Math::Vec3 kFeet{4.5F, 0.0F, 4.0F};
inline constexpr Math::Vec3 kBefore{4.5F, 0.0F, 5.0F};

// An item as (its slot, its definition, rounds, count).
using Lying = std::tuple<std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t>;

// What lies in a holder's slots, by slot.
inline std::vector<Lying> In(K::World& world, const K::EntityId holder) {
    std::vector<Lying> lying;
    for (const K::EntityId id : world.Keys<PW::ItemIn>()) {
        const PW::ItemIn& in = *world.Get<PW::ItemIn>(id);
        if (in.holder != holder) continue;
        const PW::Magazine* magazine = world.Get<PW::Magazine>(id);
        const PW::Stack* stack = world.Get<PW::Stack>(id);
        lying.emplace_back(in.slot, world.Get<PW::Item>(id)->definition, magazine != nullptr ? magazine->rounds : 0, stack != nullptr ? stack->count : 0);
    }
    std::sort(lying.begin(), lying.end());
    return lying;
}

// The item in a slot of a holder (0: none).
inline K::EntityId SlotOf(K::World& world, const K::EntityId holder, const std::uint32_t slot) {
    for (const K::EntityId id : world.Keys<PW::ItemIn>()) {
        const PW::ItemIn& in = *world.Get<PW::ItemIn>(id);
        if (in.holder == holder && in.slot == slot) return id;
    }
    return 0;
}

// What a table gives for a key, each item in the next slot from the first.
inline std::vector<Lying> RolledFrom(K::World& world, const std::uint32_t table, const PW::LootKey& key) {
    const PW::GameRules& rules = *world.Resource<PW::GameRules>();
    std::vector<Lying> lying;
    for (const PW::ItemInstance& made : PW::RollLoot(rules.loot, PW::TablesOf(rules), table, key)) {
        lying.emplace_back(static_cast<std::uint32_t>(lying.size()) + 1, made.item.definition, made.magazine ? made.magazine->rounds : 0,
                           made.stack ? made.stack->count : 0);
    }
    return lying;
}

struct SearchMatch : ItemMatch {
    std::uint32_t pack = 0;
    std::uint32_t nails = 0;
    std::uint32_t gun = 0;

    explicit SearchMatch(std::shared_ptr<const PW::GameContent> content = ShippedContent()) : ItemMatch(std::move(content)) {
        const PW::GameRules& rules = *World().Resource<PW::GameRules>();
        pack = *PW::FindItem(rules, "pack_basic");
        nails = *PW::FindItem(rules, "nail_ammo");
        gun = *PW::FindItem(rules, "nailer_v2");
    }
    // How many steps each item takes to be revealed (the shipped search rules' seconds).
    std::uint64_t Each() {
        return sim::TicksFor(World().Resource<PW::GameRules>()->tables.search.seconds,
                             static_cast<std::uint64_t>(World().Resource<GYO::Engine::WorldTime::FixedTime>()->accumulator.Step()));
    }
    // A corpse at the place, facing yaw, as LeaveOnCorpse leaves one (the players' character; a user that is no one
    // here); its items: Put, in the character's slots. PoseCorpses gives it its box in the next step.
    K::EntityId LayCorpse(const Math::Vec3 at, const float yaw = 0.0F) {
        const K::EntityId id = nextItem++;
        World().Insert(id, PW::Corpse{.character = 0, .user = 9'000, .at = at, .yaw = yaw, .tick = TickOf(World())});
        return id;
    }
    // E at a corpse (the centre of its box), as Use at an item on the ground.
    void UseCorpse(const K::EntityId player, const K::EntityId corpse) {
        const GYO::Engine::Transform::Transform* pose = World().Get<GYO::Engine::Transform::Transform>(corpse);
        REQUIRE_MESSAGE(pose != nullptr, "[pvp-i4cs-no-pose] the corpse has its box");
        UseLooking(player, LookAtPoint(player, pose->translation));
    }
    PW::Searching SearchOf(const K::EntityId player) { return *World().Get<PW::Searching>(player); }
    const PW::Revealed& RevealedTo(const K::EntityId player) { return *World().Get<PW::Revealed>(player); }
    // Runs until the step the player's next item is revealed at has passed (its next is 0 or later); none waiting
    // (revealed already, or nothing left), at once.
    void UntilRevealed(const K::EntityId player) {
        const std::uint64_t due = SearchOf(player).next;
        if (due == 0) return;
        while (TickOf(World()) <= due) Run(1);
        Run(1);
    }
    // What a Client that left its inventory page sends, for one step; again: with E at the holder in the same step.
    void StopSearch(const K::EntityId player, const K::EntityId holder, const bool again = false) {
        const PW::PlayerInput look = LookAt(player, holder);
        PW::PlayerInput press = look;
        press.Press(PW::kPressStopSearch, true);
        press.Press(PW::kPressInteract, again);
        Steer(player, press);
        const std::uint64_t tick = TickOf(World());
        while (TickOf(World()) == tick) Run(1);
        Steer(player, look);
        Run(1);
    }
    // The taker's pickup of the pack and its Drop of the pack, in the same step (the pickup first, then its
    // requests); a few steps after. The result of the Drop.
    PW::ItemRequestResult TakeAndDropInOneStep(const K::EntityId taker, const K::EntityId bag) {
        const PW::PlayerInput look = LookAt(taker, bag);
        PW::PlayerInput press = look;
        press.Press(PW::kPressPickUp, true);
        const std::size_t before = World().Resource<ItemDriver>()->results.size();
        const PW::Owner* owner = World().Get<PW::Owner>(taker);
        World().ResourceMut<PW::ItemInbox>()->Put(PW::ItemAsked{owner != nullptr ? owner->userId : taker, 0, 77, Drop(bag)});
        Steer(taker, press);
        const std::uint64_t tick = TickOf(World());
        while (TickOf(World()) == tick) Run(1);
        Steer(taker, look);
        Run(2);
        const std::vector<PW::ItemRequestResult>& results = World().Resource<ItemDriver>()->results;
        REQUIRE(results.size() == before + 1);
        return results.back();
    }
};

inline std::vector<K::EntityId> ItemsOf(const PW::Revealed& revealed) {
    std::vector<K::EntityId> items;
    for (const PW::RevealedItem& entry : revealed.items) items.push_back(entry.item);
    return items;
}

} // namespace object_fps_pvp::test
