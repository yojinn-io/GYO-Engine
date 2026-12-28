#pragma once

// What the tests of the item moves share (ItemRequestTests, SearchTests): a Match with the shipped content whose test
// puts requests in its ItemInbox (as the Match's AskItemRequests does with a Client's ItemRequest) and reads the
// results; the shipped character's slots (primary, secondary, four pockets, backpack) by number.

#include "CarriedTestSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/GroundItems.hpp"
#include "object_fps_pvp/world/ItemPlans.hpp"
#include "object_fps_pvp/world/ItemRequests.hpp"

#include <cmath>
#include <cstdint>
#include <memory>
#include <tuple>
#include <utility>
#include <vector>

namespace object_fps_pvp::test {

inline constexpr std::uint32_t kPrimary = 1;
inline constexpr std::uint32_t kPocket1 = 3;
inline constexpr std::uint32_t kBackpack = 7;

// A pouch: a container that goes in a pack slot and has one pack slot (so pouches nest), the test's own item.
inline std::uint32_t AddPouch(K::World& world) {
    PW::GameRules& rules = *world.ResourceMut<PW::GameRules>();
    sim::ItemDefinition pouch = rules.items[*PW::FindItem(rules, "pack_basic")];
    pouch.id = "pouch";
    pouch.slots = {"pack"};
    pouch.container = {sim::EquipmentSlot{"p1", "pack"}};
    rules.items.push_back(pouch);
    return static_cast<std::uint32_t>(rules.items.size() - 1);
}

struct ItemMatch : PlayedMatch {
    std::uint64_t number = 100;

    explicit ItemMatch(std::shared_ptr<const PW::GameContent> content = ShippedContent(), const std::size_t arena = 0, const std::size_t stage = 0)
        : PlayedMatch(std::move(content), Survival(), arena, &WithItemDriver, stage) { Run(3); }

    // A player at feet facing yaw, carrying the list.
    K::EntityId Carrying(const std::vector<PW::CarriedItem>& list, const Math::Vec3 feet = {6.5F, 0.0F, 4.0F}, const float yaw = 0.0F) {
        const K::EntityId id = AddPlayer(feet, yaw, list);
        World().Insert(id, PW::ActiveItem{});
        return id;
    }
    K::EntityId InSlot(const K::EntityId holder, const std::uint32_t slot) {
        const PW::HeldItems* held = World().Get<PW::HeldItems>(holder);
        if (held == nullptr) return 0;
        for (const K::EntityId id : *held) {
            if (World().Get<PW::ItemIn>(id)->slot == slot) return id;
        }
        return 0;
    }
    std::uint32_t CountOf(const K::EntityId item) {
        const PW::Stack* stack = World().Get<PW::Stack>(item);
        REQUIRE(stack != nullptr);
        return stack->count;
    }
    // Puts the requests (actor, number, op) in one frame; runs until each has its result.
    std::vector<PW::ItemRequestResult> AskAll(const std::vector<std::tuple<K::EntityId, std::uint64_t, PW::ItemOp>>& asks) {
        const std::size_t before = World().Resource<ItemDriver>()->results.size();
        for (const auto& [actor, request, op] : asks) {
            const PW::Owner* owner = World().Get<PW::Owner>(actor);
            World().ResourceMut<PW::ItemInbox>()->Put(PW::ItemAsked{owner != nullptr ? owner->userId : actor, 0, request, op});
        }
        for (int frame = 0; frame < 20 && World().Resource<ItemDriver>()->results.size() < before + asks.size(); ++frame) Run(1);
        const std::vector<PW::ItemRequestResult>& results = World().Resource<ItemDriver>()->results;
        REQUIRE_MESSAGE(results.size() == before + asks.size(), "each request is answered");
        Run(2);  // the commands applied, the counts written
        return {results.begin() + static_cast<std::ptrdiff_t>(before), results.begin() + static_cast<std::ptrdiff_t>(before + asks.size())};
    }
    PW::ItemRequestResult Ask(const K::EntityId actor, const PW::ItemOp& op) { return AskAll({{actor, ++number, op}}).front(); }

    // An item of the definition on the ground at the place; one put in a holder's slot (count: a stack's; 0: none).
    K::EntityId Lay(const std::uint32_t definition, const Math::Vec3 at) {
        const K::EntityId id = nextItem++;
        World().Insert(id, PW::Item{definition});
        World().Insert(id, PW::OnGround{at, 0.0F});
        return id;
    }
    K::EntityId Put(const std::uint32_t definition, const K::EntityId holder, const std::uint32_t slot, const std::uint32_t count = 0) {
        const K::EntityId id = nextItem++;
        World().Insert(id, PW::Item{definition});
        World().Insert(id, PW::ItemIn{holder, slot});
        if (count != 0) World().Insert(id, PW::Stack{count});
        return id;
    }
    // The input that looks from the player's eye at the centre of an item on the ground.
    PW::PlayerInput LookAt(const K::EntityId player, const K::EntityId item) {
        const PW::GameRules& rules = *World().Resource<PW::GameRules>();
        const PW::OnGround& lying = *World().Get<PW::OnGround>(item);
        return LookAtPoint(player, lying.position + Math::Vec3{0.0F, 0.5F * rules.items[World().Get<PW::Item>(item)->definition].ground.size.y, 0.0F});
    }
    // The input that looks from the player's eye at a point.
    PW::PlayerInput LookAtPoint(const K::EntityId player, const Math::Vec3 centre) {
        const PW::GameRules& rules = *World().Resource<PW::GameRules>();
        const PW::PlayerBody& body = *World().Get<PW::PlayerBody>(player);
        return LookFrom(body.feet + Math::Vec3{0.0F, sim::EyeHeight(rules.characters.Player().bodySize, false), 0.0F}, centre);
    }
    // E at an item on the ground for one step, then looking at it with E let go (the commands applied).
    void Use(const K::EntityId player, const K::EntityId item) { UseLooking(player, LookAt(player, item)); }
    // E held at an item on the ground, as its Client asks for it: a pickup, for one step.
    void PickUp(const K::EntityId player, const K::EntityId item) { UseLooking(player, LookAt(player, item), PW::kPressPickUp); }
    // An item on the ground taken as its Client asks for it: a container by a pickup, any other by E.
    void Take(const K::EntityId player, const K::EntityId item) {
        const PW::GameRules& rules = *World().Resource<PW::GameRules>();
        PW::SearchableItem(rules, World().Get<PW::Item>(item)->definition) ? PickUp(player, item) : Use(player, item);
    }
    // E (or another press) for one step looking that way, then with it let go (the commands applied).
    void UseLooking(const K::EntityId player, const PW::PlayerInput& look, const PW::PressKey key = PW::kPressInteract) {
        PW::PlayerInput press = look;
        press.Press(key, true);
        Steer(player, press);
        const std::uint64_t tick = TickOf(World());
        while (TickOf(World()) == tick) Run(1);
        Steer(player, look);
        Run(1);
    }
};

inline PW::ItemOp Move(const K::EntityId item, const K::EntityId holder, const std::uint32_t slot) { return {PW::ItemOpKind::Move, item, holder, slot, 0}; }
inline PW::ItemOp Split(const K::EntityId item, const K::EntityId holder, const std::uint32_t slot, const std::uint32_t count) {
    return {PW::ItemOpKind::Split, item, holder, slot, count};
}
inline PW::ItemOp Drop(const K::EntityId item) { return {PW::ItemOpKind::Drop, item, 0, 0, 0}; }
// count: of a stack (0: all of it).
inline PW::ItemOp Stow(const K::EntityId item, const K::EntityId holder, const std::uint32_t count = 0) { return {PW::ItemOpKind::Stow, item, holder, 0, count}; }

// The one effect of a plan that has one.
inline const PW::MoveEffect& Only(const PW::MovePlan& plan) {
    REQUIRE_MESSAGE(plan.effects.size() == 1U, "one effect: " << plan.effects.size());
    return plan.effects.front();
}

inline const std::vector<PW::CarriedItem>& PackAndNails() {
    static const std::vector<PW::CarriedItem> list = {Entry("nailer_v2", "primary", 12, 0), Entry("nail_ammo", "pocket_1", 0, 50),
                                                      Entry("nail_ammo", "pocket_2", 0, 30), Entry("pack_basic", "backpack", 0, 0)};
    return list;
}

} // namespace object_fps_pvp::test
