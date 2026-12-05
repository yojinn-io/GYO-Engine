#include "object_fps_pvp/world/GroundItems.hpp"

#include "object_fps_pvp/world/FinalStats.hpp"
#include "object_fps_pvp/world/GameSystems.hpp"
#include "object_fps_pvp/world/Interaction.hpp"
#include "object_fps_pvp/world/Sight.hpp"
#include "world/Wielding.hpp"

#include "engine/authority/Registrations.hpp"
#include "engine/base/Assert.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/physics_3d/Collider.hpp"
#include "engine/rollback/Registrations.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <algorithm>
#include <limits>
#include <set>
#include <string>

namespace object_fps_pvp::world {

namespace A = GYO::Engine::Authority;
namespace Base = GYO::Engine::Base;
namespace P = GYO::Engine::Physics3d;
namespace RB = GYO::Engine::Rollback;
namespace T = GYO::Engine::Transform;
namespace WT = GYO::Engine::WorldTime;

P::Cuboid GroundBox(const GameRules& rules, const Item& item) { return P::Cuboid{rules.items[item.definition].ground.size * 0.5F}; }

T::Transform GroundPose(const GameRules& rules, const Item& item, const OnGround& lying) {
    T::Transform pose;
    pose.translation = lying.position + Math::Vec3{0.0F, 0.5F * rules.items[item.definition].ground.size.y, 0.0F};
    // A turn about +Y by the yaw takes +Z to the facing (sim::ViewDirection), as a target's.
    pose.rotation = Math::MakeQuaternionFromAxisAngle(Math::Vec3{0.0F, 1.0F, 0.0F}, lying.yaw);
    return pose;
}

PickupPlan PlanPickup(const GameRules& rules, const std::span<const HeldEntry> held, const Item& item, const std::optional<std::uint32_t> count) {
    PickupPlan plan;
    const sim::ItemDefinition& definition = rules.items[item.definition];
    // The first free slot, in the character's order, of a kind the item goes in (0: none).
    const auto freeSlot = [&]() -> std::uint32_t {
        for (std::size_t i = 0; i < rules.slots.size(); ++i) {
            const auto slot = static_cast<std::uint32_t>(i + 1);
            if (std::find(definition.slots.begin(), definition.slots.end(), rules.slots[i].kind) == definition.slots.end()) continue;
            if (std::none_of(held.begin(), held.end(), [&](const HeldEntry& entry) { return entry.slot == slot; })) return slot;
        }
        return 0;
    };
    // An item that stacks has its count (every stackable item is made with a Stack): a caller without one is wrong.
    GYO_ASSERT(!definition.stack || count.has_value());
    if (!definition.stack) {
        plan.slot = freeSlot();
        if (plan.slot == 0) plan.refused = PickupRefusal::NoSlot;
        return plan;
    }
    // A stack: into the holder's stacks of the same item, by slot, each up to the item's stack.
    std::vector<const HeldEntry*> same;
    for (const HeldEntry& entry : held) {
        if (entry.item.definition == item.definition && entry.count && entry.slot != 0) same.push_back(&entry);
    }
    std::sort(same.begin(), same.end(), [](const HeldEntry* a, const HeldEntry* b) { return a->slot < b->slot; });
    std::uint32_t rest = count.value_or(0);
    for (const HeldEntry* entry : same) {
        if (rest == 0) break;
        if (*entry->count >= *definition.stack) continue;
        const std::uint32_t added = std::min(rest, *definition.stack - *entry->count);
        plan.merges.emplace_back(entry->id, added);
        rest -= added;
    }
    if (rest == 0) return plan;
    plan.slot = freeSlot();
    if (plan.slot != 0) return plan;
    if (plan.merges.empty()) {
        plan.refused = PickupRefusal::NoRoom;
        return plan;
    }
    plan.left = rest;
    return plan;
}
namespace {

// What an item on the ground carries besides OnGround, derived from it at both ends: its pose, its box as a Sensor
// collider, Interactable and the rules' ground item reach.
using GroundDerived = K::CommandsFor<K::Inserts<T::Transform, P::Collider, Sensor, Interactable, InteractionReach>,
                                     K::Removes<T::Transform, P::Collider, Sensor, Interactable, InteractionReach>>;

template <class Commands>
void TakeGroundDerived(Commands& commands, const K::EntityId id) {
    commands.template Remove<T::Transform>(id);
    commands.template Remove<P::Collider>(id);
    commands.template Remove<Sensor>(id);
    commands.template Remove<Interactable>(id);
    commands.template Remove<InteractionReach>(id);
}

// Both ends, FixedUpdate/First: each item on the ground stands where its OnGround says (its pose made again when it
// differs), and the first time it is a reachable Sensor box (collider, Sensor, Interactable, the ground item reach); an item
// that carries them and is no longer on the ground (a Client told of a pickup) loses them. (The authority takes them
// off in the pickup's own batch: PickUpItems.)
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
// The authority, FixedUpdate/PostUpdate after JudgeInteractions: each Interacted (in the actors' ascending order) whose
// target is an item on the ground is picked up by PlanPickup. Taking an item off the ground (OnGround off, its ItemIn
// in) is one batch of commands; the stacks' counts are written at once, so a later actor in the step sees what an
// earlier one left. An item an earlier actor took whole is not there for a later one (the commands apply after the
// System). A weapon picked up empty-handed (ActiveItem 0, no change under way) is changed to, as a select of its slot
// would (SwitchWeapons puts the default weapon away and takes it out over its draw). When something moved to the actor, its PickupRecord
// takes the step's tick (the pickup sound's; sound-fill declaration 2.2).
K::SystemResult PickUpItems(K::MessageReader<Interacted> interacted, K::Query<K::Read<Item>, K::Read<OnGround>> ground,
                            PickupHeldQuery held, PickupInQuery items, K::Query<K::Write<Stack>> stacks,
                            K::Query<K::Write<WeaponTiming>> timings, K::Query<K::Write<ActiveItem>> active,
                            K::Query<K::Write<PickupRecord>> records, K::Res<GameRules> rules,
                            K::Despawn despawn,
                            K::CommandsFor<K::Inserts<ItemIn>, K::Removes<OnGround, T::Transform, P::Collider, Sensor, Interactable, InteractionReach>>
                                commands) {
    std::set<K::EntityId> taken;
    for (const Interacted* used : interacted.Read()) {
        const K::EntityId target = used->target;
        if (!ground.Contains(target) || taken.contains(target)) continue;
        const Item item = *ground.Get<Item>(target);
        std::optional<std::uint32_t> count;
        if (const Stack* stack = stacks.Get<Stack>(target)) count = stack->count;
        const std::vector<HeldEntry> entries = HeldEntries(held, items, stacks, used->actor);
        const PickupPlan plan = PlanPickup(*rules, entries, item, count);
        if (plan.refused) continue;
        std::uint32_t merged = 0;
        for (const auto& [into, added] : plan.merges) {
            stacks.GetMut<Stack>(into)->count += added;
            merged += added;
        }
        if (merged != 0) stacks.GetMut<Stack>(target)->count -= merged;
        if (merged != 0 || plan.slot != 0) {
            if (auto record = records.GetMut<PickupRecord>(used->actor); record && record.Read().tick != used->tick) record->tick = used->tick;
        }
        if (plan.slot != 0) {
            commands.Remove<OnGround>(target);
            TakeGroundDerived(commands, target);
            commands.Insert(target, ItemIn{used->actor, plan.slot});
            if (timings.Get<WeaponTiming>(target) != nullptr) timings.GetMut<WeaponTiming>(target).Get() = WeaponTiming{};
            if (BaseWeaponRules(*rules, item) != nullptr) {
                // Empty-handed (the default weapon in hand, no change under way): a change to the weapon picked up
                // begins as a select begins one (BeginChange) -- the default weapon is put away, then the new one taken out.
                if (auto holding = active.GetMut<ActiveItem>(used->actor); holding && holding.Read().slot == 0 && !holding.Read().Changing()) {
                    ActiveItem begun = holding.Read();
                    // The default weapon in hand keeps its state on the player.
                    BeginChange(begun, plan.slot, used->tick, used->actor, timings);
                    holding.Get() = begun;
                }
            }
            taken.insert(target);
        } else if (plan.left == 0) {
            despawn.Entity(target);
            taken.insert(target);
        }
    }
    return {};
}
} // namespace

void RegisterGroundItems(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.AddSystem<&PoseGroundItems>(
        FixedSystem("PoseGroundItems", std::string(O::DefaultSchedules::first)));
    // The authority's pickup writes decision data that does not roll back (Item, OnGround, ItemIn: only the authority
    // says where an item is). The authority's start check AU-E6 refuses such a writer in a resimulated schedule unless
    // it is skipped while resimulating; it is truly never resimulated (the Match does not roll back, a Client does not
    // run it), so it says so.
    K::SystemOptions pick = FixedSystem("PickUpItems", std::string(O::DefaultSchedules::postUpdate), {JudgeInteractionsSystem{}}, Networked(setup));
    RB::RollbackEntry(setup).SkipDuringResimulation(pick);
    r.AddSystem<&PickUpItems>(std::move(pick));
}
} // namespace object_fps_pvp::world
