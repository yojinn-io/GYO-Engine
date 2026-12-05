#include "object_fps_pvp/world/Pickups.hpp"

#include "data/JsonFields.hpp"
#include "object_fps_pvp/world/ContentHash.hpp"
#include "object_fps_pvp/world/FinalStats.hpp"
#include "object_fps_pvp/world/GameSystems.hpp"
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

std::optional<ItemInstance> ResolvePickupContent(const GameRules& rules, const PickupContent& content, std::string& reason) {
    if (content.definition >= rules.items.size()) {
        reason = "no item has this index";
        return std::nullopt;
    }
    return PlanInstance(rules, content.definition, content.rounds, content.count, reason);
}
namespace {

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
} // namespace

PickupContent ReadItemContent(const Json::ObjectView& what, const ItemTables& tables, const std::string_view name) {
    const std::string at(name);
    data::OnlyMembers(what, {"item", "rounds", "count"}, at);
    PickupContent content;
    const std::string id = data::String(data::Member(what, "item"), at + ".item");
    const std::optional<std::uint32_t> definition = FindItem(tables, id);
    if (!definition) throw std::runtime_error(at + ".item '" + id + "' is no item's id");
    content.definition = *definition;
    const auto whole = [&](const char* key) -> std::uint32_t {
        if (!data::HasMember(what, key)) return 0;
        const std::uint64_t value = data::Unsigned(data::Member(what, key), at + "." + key);
        if (value > std::numeric_limits<std::uint32_t>::max()) throw std::runtime_error(at + "." + key + " is too large");
        return static_cast<std::uint32_t>(value);
    };
    content.rounds = whole("rounds");
    content.count = whole("count");
    // A weapon with a magazine names its rounds (an empty one: 0) and a stack its count; neither names the other's,
    // not even as 0.
    const sim::WeaponRules* weapon = BaseWeaponRules(tables, Item{*definition});
    const bool magazine = weapon != nullptr && weapon->magazine.has_value();
    const bool stacks = tables.items[*definition].stack.has_value();
    if (magazine && !data::HasMember(what, "rounds")) throw std::runtime_error(at + ".rounds is missing for a weapon with a magazine");
    if (!magazine && data::HasMember(what, "rounds")) throw std::runtime_error(at + ": rounds for an item without a magazine");
    if (stacks && !data::HasMember(what, "count")) throw std::runtime_error(at + ".count is missing for an item that stacks");
    if (!stacks && data::HasMember(what, "count")) throw std::runtime_error(at + ": count for an item that does not stack");
    std::string reason;
    if (!PlanInstance(tables, content.definition, content.rounds, content.count, reason)) throw std::runtime_error(at + ": " + reason);
    return content;
}

namespace {

// A point's data: at, yaw, content {item, rounds (a weapon with a magazine), count (an item that stacks)}, and an
// optional respawn {seconds}.
std::optional<SceneData> ReadPickupPoint(const Json::ObjectView& data, const SceneTables& tables, std::string& error) {
    PickupPoint point;
    try {
        data::OnlyMembers(data, {"at", "yaw", "content", "respawn"}, "a pickup point");
        point.at = data::Vector3(data::Member(data, "at"), "at");
        point.yaw = data::Finite(data::Member(data, "yaw"), "yaw");
        point.content = ReadItemContent(data::AsObject(data::Member(data, "content"), "content"), tables.items, "content");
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

SceneKind PickupsKind() {
    SceneKind kind;
    kind.name = kPickupsKind;
    kind.build = [](O::WorldSetup& setup) {
        K::Registrar& r = setup.Registrar();
        r.Component<PickupPoint>({.name = "PickupPoint"});
        A::AuthorityEntry(setup).Component<PickupSlot>("PickupSlot", {.rollback = A::RollbackChoice::NoRollback});
        // As PickUpItems (RegisterGroundItems): a writer of decision data that does not roll back, never resimulated.
        K::SystemOptions spawn = FixedSystem("SpawnPickups", std::string(O::DefaultSchedules::update), {}, Networked(setup));
        RB::RollbackEntry(setup).SkipDuringResimulation(spawn);
        r.AddSystem<&SpawnPickups>(std::move(spawn));
    };
    kind.readScene = &ReadPickupPoint;
    return kind;
}

} // namespace object_fps_pvp::world
