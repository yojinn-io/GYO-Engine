#include "object_fps_pvp/world/Pickups.hpp"

#include "data/JsonFields.hpp"
#include "object_fps_pvp/world/ContentHash.hpp"
#include "object_fps_pvp/world/FinalStats.hpp"
#include "object_fps_pvp/world/Interaction.hpp"

#include "object_fps_pvp/world/Sight.hpp"

#include "engine/authority/Registrations.hpp"
#include "engine/base/Assert.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/physics_3d/Collider.hpp"
#include "engine/rollback/Registrations.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <algorithm>
#include <limits>
#include <set>
#include <stdexcept>
#include <string>

namespace object_fps_pvp::world {

namespace A = GYO::Engine::Authority;
namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace P = GYO::Engine::Physics3d;
namespace RB = GYO::Engine::Rollback;
namespace T = GYO::Engine::Transform;
namespace WT = GYO::Engine::WorldTime;

void HashValue(K::Hasher& h, const PickupPoint& v) {
    for (const float value : {v.at.x, v.at.y, v.at.z, v.yaw}) HashValue(h, value);
    HashValue(h, v.content.definition);
    HashValue(h, v.content.rounds);
    HashValue(h, v.content.count);
    HashValue(h, static_cast<std::uint8_t>(v.respawn ? 1 : 0));
    if (v.respawn) HashValue(h, v.respawn->seconds);
}

void HashValue(K::Hasher& h, const PickupSlot& v) {
    HashValue(h, v.item);
    HashValue(h, v.readyTick);
}

void HashValue(K::Hasher& h, const PickupRules& v) {
    HashValue(h, static_cast<std::uint8_t>(v.reach ? 1 : 0));
    if (v.reach) HashValue(h, *v.reach);
}

std::optional<ItemInstance> ResolvePickupContent(const GameRules& rules, const PickupContent& content, std::string& reason) {
    if (content.definition >= rules.items.size()) {
        reason = "no item has this index";
        return std::nullopt;
    }
    return PlanInstance(rules, content.definition, content.rounds, content.count, reason);
}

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
// collider, Interactable and the set's reach.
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
// differs), and the first time it is a reachable Sensor box (collider, Sensor, Interactable, the set's reach); an item
// that carries them and is no longer on the ground (a Client told of a pickup) loses them. (The authority takes them
// off in the pickup's own batch: PickUpItems.)
K::SystemResult PoseGroundItems(K::Query<K::Read<Item>, K::Read<OnGround>> lying, K::Query<K::Read<T::Transform>> poses,
                                K::Query<K::Read<Sensor>> sensors, K::Query<K::Read<Item>, K::Read<Sensor>, K::Without<OnGround>> lifted,
                                K::Res<GameRules> rules, K::Res<PickupRules> settings, GroundDerived commands) {
    lying.ForEach([&](const K::EntityId id, const Item& item, const OnGround& ground) {
        const T::Transform pose = GroundPose(*rules, item, ground);
        if (const T::Transform* now = poses.Get<T::Transform>(id); now == nullptr || !(*now == pose)) commands.Insert(id, pose);
        if (sensors.Contains(id)) return;
        commands.Insert(id, P::Collider{P::Shape{GroundBox(*rules, item)}});
        commands.Insert(id, Sensor{});
        commands.Insert(id, Interactable{});
        if (settings->reach) commands.Insert(id, InteractionReach{*settings->reach});
    });
    lifted.ForEach([&](const K::EntityId id, const Item&, const Sensor&) { TakeGroundDerived(commands, id); });
    return {};
}

// The authority, FixedUpdate/Update: each point (by ascending id) whose item is no longer on the ground (picked up, or
// merged into a holder's stacks) frees itself and, when it places again, waits its respawn time; a free point whose time
// has come places its content as an item on the ground.
K::SystemResult SpawnPickups(K::Query<K::Read<PickupPoint>, K::Write<PickupSlot>> points, K::Query<K::Read<OnGround>> ground,
                             K::Res<GameRules> rules, K::Res<WT::Tick> tick, K::Res<WT::ActiveTime> time,
                             K::Spawn<K::Bundle<Item, OnGround>> spawn,
                             K::CommandsFor<K::Inserts<WeaponTiming, Magazine, Stack>, K::Removes<>> commands) {
    const std::uint64_t now = tick->value;
    const std::uint64_t step = static_cast<std::uint64_t>(time->delta);
    for (const K::EntityId id : points.Entities()) {
        const PickupPoint& point = *points.Get<PickupPoint>(id);
        auto slot = points.GetMut<PickupSlot>(id);
        if (slot.Read().item != 0) {
            if (ground.Contains(slot.Read().item)) continue;
            slot->item = 0;
            slot->readyTick = point.respawn ? now + sim::TicksFor(point.respawn->seconds, step) : std::numeric_limits<std::uint64_t>::max();
        }
        if (now < slot.Read().readyTick) continue;
        std::string reason;
        const std::optional<ItemInstance> made = ResolvePickupContent(*rules, point.content, reason);
        if (!made) {
            return Base::Err(K::KernelError(K::KernelErrorCode::SystemFailed, "object_fps_pvp: a pickup point's content is no item: " + reason));
        }
        auto item = spawn.New(made->item, OnGround{point.at, point.yaw});
        if (!item) return Base::Err(std::move(item).error());
        if (made->weapon) commands.Insert(*item, WeaponTiming{});
        if (made->magazine) commands.Insert(*item, *made->magazine);
        if (made->stack) commands.Insert(*item, *made->stack);
        slot->item = *item;
    }
    return {};
}

// The authority, FixedUpdate/PostUpdate after JudgeInteractions: each Interacted (in the actors' ascending order) whose
// target is an item on the ground is picked up by PlanPickup. Taking an item off the ground (OnGround off, its ItemIn
// in) is one batch of commands; the stacks' counts are written at once, so a later actor in the step sees what an
// earlier one left. An item an earlier actor took whole is not there for a later one (the commands apply after the
// System). A weapon picked up empty-handed (ActiveItem 0) is held.
K::SystemResult PickUpItems(K::MessageReader<Interacted> interacted, K::Query<K::Read<Item>, K::Read<OnGround>> ground,
                            PickupHeldQuery held, PickupInQuery items, K::Query<K::Write<Stack>> stacks,
                            K::Query<K::Write<WeaponTiming>> timings, K::Query<K::Write<ActiveItem>> active, K::Res<GameRules> rules,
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
        if (plan.slot != 0) {
            commands.Remove<OnGround>(target);
            TakeGroundDerived(commands, target);
            commands.Insert(target, ItemIn{used->actor, plan.slot});
            if (timings.Get<WeaponTiming>(target) != nullptr) timings.GetMut<WeaponTiming>(target).Get() = WeaponTiming{};
            if (BaseWeaponRules(*rules, item) != nullptr) {
                if (auto holding = active.GetMut<ActiveItem>(used->actor); holding && holding.Read().slot == 0) holding->slot = plan.slot;
            }
            taken.insert(target);
        } else if (plan.left == 0) {
            despawn.Entity(target);
            taken.insert(target);
        }
    }
    return {};
}

// The mode's block: {} or {"reach": metres}.
std::optional<SetData> ReadPickupRules(const Json::ObjectView& block, std::string& error) {
    PickupRules rules;
    try {
        data::OnlyMembers(block, {"reach"}, "the pickups set");
        if (data::HasMember(block, "reach")) rules.reach = data::Positive(data::Member(block, "reach"), "reach");
    } catch (const std::runtime_error& failure) {
        error = failure.what();
        return std::nullopt;
    }
    K::Hasher h;
    HashValue(h, std::string("gyo.object_fps_pvp.pickups/1"));
    HashValue(h, rules);
    return SetData{Digest64(h), [rules](K::World& world) { world.SetResource(rules); }};
}

// A point's data: at, yaw, content {item, rounds (a weapon with a magazine), count (an item that stacks)}, and an
// optional respawn {seconds}.
std::optional<SceneData> ReadPickupPoint(const Json::ObjectView& data, const ItemTables& tables, std::string& error) {
    PickupPoint point;
    try {
        data::OnlyMembers(data, {"at", "yaw", "content", "respawn"}, "a pickup point");
        point.at = data::Vector3(data::Member(data, "at"), "at");
        point.yaw = data::Finite(data::Member(data, "yaw"), "yaw");
        const auto what = data::AsObject(data::Member(data, "content"), "content");
        data::OnlyMembers(what, {"item", "rounds", "count"}, "content");
        const std::string id = data::String(data::Member(what, "item"), "content.item");
        const std::optional<std::uint32_t> definition = FindItem(tables, id);
        if (!definition) throw std::runtime_error("content.item '" + id + "' is no item's id");
        point.content.definition = *definition;
        const auto whole = [&](const char* key) -> std::uint32_t {
            if (!data::HasMember(what, key)) return 0;
            const std::uint64_t value = data::Unsigned(data::Member(what, key), key);
            if (value > std::numeric_limits<std::uint32_t>::max()) throw std::runtime_error(std::string("content.") + key + " is too large");
            return static_cast<std::uint32_t>(value);
        };
        point.content.rounds = whole("rounds");
        point.content.count = whole("count");
        // A weapon with a magazine names its rounds (an empty one: 0) and a stack its count; neither names the other's,
        // not even as 0.
        const sim::WeaponRules* weapon = BaseWeaponRules(tables, Item{*definition});
        const bool magazine = weapon != nullptr && weapon->magazine.has_value();
        const bool stacks = tables.items[*definition].stack.has_value();
        if (magazine && !data::HasMember(what, "rounds")) throw std::runtime_error("content.rounds is missing for a weapon with a magazine");
        if (!magazine && data::HasMember(what, "rounds")) throw std::runtime_error("content: rounds for an item without a magazine");
        if (stacks && !data::HasMember(what, "count")) throw std::runtime_error("content.count is missing for an item that stacks");
        if (!stacks && data::HasMember(what, "count")) throw std::runtime_error("content: count for an item that does not stack");
        std::string reason;
        if (!PlanInstance(tables, point.content.definition, point.content.rounds, point.content.count, reason)) {
            throw std::runtime_error("content: " + reason);
        }
        if (data::HasMember(data, "respawn")) {
            const auto respawn = data::AsObject(data::Member(data, "respawn"), "respawn");
            data::OnlyMembers(respawn, {"seconds"}, "respawn");
            point.respawn = PickupRespawn{data::Positive(data::Member(respawn, "seconds"), "respawn.seconds")};
        }
    } catch (const std::runtime_error& failure) {
        error = failure.what();
        return std::nullopt;
    }
    K::Hasher h;
    HashValue(h, std::string("gyo.object_fps_pvp.pickup_point/1"));
    HashValue(h, point);
    return SceneData{Digest64(h), [point](K::World& world, const K::EntityId entity) {
                         world.Insert(entity, point);
                         world.Insert(entity, PickupSlot{});
                     }};
}

} // namespace

GameplaySet PickupsSet() {
    GameplaySet set;
    set.name = kPickupsSet;
    set.needs = {kInteractionSet};
    set.build = [](O::WorldSetup& setup) {
        K::Registrar& r = setup.Registrar();
        r.Component<PickupPoint>({.name = "PickupPoint"});
        r.Resource<PickupRules>({.name = "PickupRules"});
        A::AuthorityEntry(setup).Component<PickupSlot>("PickupSlot", {.rollback = A::RollbackChoice::NoRollback});
        r.AddSystem<&PoseGroundItems>(
            GameplaySetSystem(setup, kPickupsSet, "PoseGroundItems", {.schedule = O::DefaultSchedules::fixed, .stage = O::DefaultSchedules::first}));
        // The authority's two write decision data that does not roll back (Item, OnGround, ItemIn, PickupSlot: only the
        // authority says where an item is). The authority's start check AU-E6 refuses such a writer in a resimulated
        // schedule unless it is skipped while resimulating; it is truly never resimulated (the Match does not roll back,
        // a Client does not run it), so it says so.
        K::SystemOptions spawn = GameplaySetSystem(
            setup, kPickupsSet, "SpawnPickups", {.schedule = O::DefaultSchedules::fixed, .stage = O::DefaultSchedules::update, .authority = true});
        K::SystemOptions pick = GameplaySetSystem(
            setup, kPickupsSet, "PickUpItems",
            {.schedule = O::DefaultSchedules::fixed, .stage = O::DefaultSchedules::postUpdate, .after = {kJudgeInteractions}, .authority = true});
        RB::RollbackEntry rollback(setup);
        rollback.SkipDuringResimulation(spawn);
        rollback.SkipDuringResimulation(pick);
        r.AddSystem<&SpawnPickups>(std::move(spawn));
        r.AddSystem<&PickUpItems>(std::move(pick));
    };
    set.readMode = &ReadPickupRules;
    set.readScene = &ReadPickupPoint;
    return set;
}

} // namespace object_fps_pvp::world
