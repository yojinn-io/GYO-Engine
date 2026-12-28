#include "object_fps_pvp/world/Pickups.hpp"

#include "data/JsonFields.hpp"
#include "object_fps_pvp/world/ContentHash.hpp"
#include "object_fps_pvp/world/FinalStats.hpp"
#include "object_fps_pvp/world/GameSystems.hpp"
#include "object_fps_pvp/world/Interaction.hpp"

#include "object_fps_pvp/world/Sight.hpp"
#include "world/FieldTable.hpp"
#include "world/ItemContentJson.hpp"
#include "world/Overloaded.hpp"
#include "world/Placeables.hpp"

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
#include <utility>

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
    // Each kind's number first: a table's index and an item's are not the same thing.
    std::visit(Overloaded{[&](const PickupContent& item) {
                              HashValue(h, 0);
                              HashValue(h, item.definition);
                              HashValue(h, item.rounds);
                              HashValue(h, item.count);
                          },
                          [&](const PickupLoot& loot) {
                              HashValue(h, 1);
                              HashValue(h, loot.table);
                          }},
               v.content);
    HashValue(h, static_cast<std::uint8_t>(v.respawn ? 1 : 0));
    if (v.respawn) HashValue(h, v.respawn->seconds);
}

void HashValue(K::Hasher& h, const PickupSlot& v) {
    HashValue(h, v.item);
    HashValue(h, v.readyTick);
    HashValue(h, v.turns);
}

namespace {

// The item a point places, checked against the rules (PlanInstance): its one item, or its table's roll with this key.
// nullopt: the roll gave nothing. An error says why there can be no item: the content names none, or its state does not
// fit the item.
Base::Result<std::optional<ItemInstance>, K::KernelError> ResolvePickupContent(const GameRules& rules, const PickupPoint& point, const LootKey& key) {
    using Resolved = Base::Result<std::optional<ItemInstance>, K::KernelError>;
    const auto refuse = [](const std::string& reason) {
        return Base::Err(K::KernelError(K::KernelErrorCode::SystemFailed, "object_fps_pvp: a pickup point's content is no item: " + reason));
    };
    return std::visit(Overloaded{[&](const PickupContent& content) -> Resolved {
                                     if (content.definition >= rules.items.size()) return refuse("no item has this index");
                                     std::string reason;
                                     std::optional<ItemInstance> made = PlanInstance(rules, content.definition, content.rounds, content.count, reason);
                                     if (!made) return refuse(reason);
                                     return made;
                                 },
                                 [&](const PickupLoot& loot) -> Resolved {
                                     if (loot.table >= rules.loot.size()) return refuse("no loot table has this index");
                                     std::vector<ItemInstance> made = RollLoot(rules.loot, TablesOf(rules), loot.table, key);
                                     if (made.size() > 1) return refuse("the loot table gave more than one");
                                     return made.empty() ? std::optional<ItemInstance>{} : std::optional<ItemInstance>{std::move(made.front())};
                                 }},
                      point.content);
}

// The authority, FixedUpdate/Update: each point (by ascending id) whose item is no longer on the ground (picked up, or
// merged into a holder's stacks) frees itself and, when it places again, waits its respawn time; a free point whose time
// has come places its content as an item on the ground. A roll that gives nothing passes the point's turn: it waits as
// it does once its item is gone.
K::SystemResult SpawnPickups(K::Query<K::Read<PickupPoint>, K::Write<PickupSlot>> points, K::Query<K::Read<OnGround>> ground,
                             K::Res<GameRules> rules, K::Res<LootSeed> seed, K::Res<WT::Tick> tick, K::Res<WT::ActiveTime> time,
                             K::Spawn<K::Bundle<Item, OnGround>> spawn,
                             K::CommandsFor<K::Inserts<WeaponTiming, Magazine, Stack>, K::Removes<>> commands) {
    const std::uint64_t now = tick->value;
    const std::uint64_t step = static_cast<std::uint64_t>(time->delta);
    for (const K::EntityId id : points.Entities()) {
        const PickupPoint& point = *points.Get<PickupPoint>(id);
        auto slot = points.GetMut<PickupSlot>(id);
        const std::uint64_t next = point.respawn ? now + sim::TicksFor(point.respawn->seconds, step) : std::numeric_limits<std::uint64_t>::max();
        if (slot.Read().item != 0) {
            if (ground.Contains(slot.Read().item)) continue;
            slot->item = 0;
            slot->readyTick = next;
        }
        if (now < slot.Read().readyTick) continue;
        auto resolved = ResolvePickupContent(*rules, point, LootKey{seed->value, LootSource::PickupPoint, id, slot.Read().turns});
        if (!resolved) return Base::Err(std::move(resolved).error());
        ++slot->turns;
        const std::optional<ItemInstance>& made = *resolved;
        if (!made) {
            slot->readyTick = next;
            continue;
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
    content.definition = ReadItemNamed(what, tables, at);
    const auto whole = [&](const char* key) -> std::uint32_t {
        if (!data::HasMember(what, key)) return 0;
        return data::Unsigned32(data::Member(what, key), at + "." + key);
    };
    content.rounds = whole("rounds");
    content.count = whole("count");
    std::string reason;
    if (!PlanInstance(tables, content.definition, content.rounds, content.count, reason)) throw std::runtime_error(at + ": " + reason);
    return content;
}

namespace {

// A point's content: {item, rounds (a weapon with a magazine), count (an item that stacks)}, or {table}: the id of a loot
// table that gives at most one item (a point has one place).
std::variant<PickupContent, PickupLoot> ReadPointContent(const Json::Value& value, const std::string&, const SceneTables& tables) {
    const Json::ObjectView what = data::AsObject(value, "content");
    if (!data::HasMember(what, "table")) return ReadItemContent(what, tables.items, "content");
    data::OnlyMembers(what, {"table"}, "content with a table");
    const std::string id = data::String(data::Member(what, "table"), "content.table");
    const std::optional<std::uint32_t> table = FindLootTable(tables.loot, id);
    if (!table) throw std::runtime_error("content.table '" + id + "' is no loot table's id");
    if (const std::uint32_t most = tables.loot[*table].maxItems; most > 1) {
        throw std::runtime_error("content.table '" + id + "' can give " + std::to_string(most) + " items: a pickup point places one");
    }
    return PickupLoot{*table};
}

// A point's data; an optional respawn.
struct RespawnFields final {
    float seconds = 0.0F;
};
struct PointFields final {
    Math::Vec3 at{};
    float yaw = 0.0F;
    std::variant<PickupContent, PickupLoot> content;
    std::optional<RespawnFields> respawn;
};

const FieldTable<PointFields>& PointTable() {
    static const FieldTable<PointFields> table =
        FieldTable<PointFields>()
            .Position("at", &PointFields::at, {"位置", "Position"})
            .Angle("yaw", &PointFields::yaw, {"向き", "Direction"}, {.initial = 0.0})
            .Raw("content", &PointFields::content, {"中身", "Contents"}, &ReadPointContent)
            .Group("respawn", &PointFields::respawn, {"再出現", "Respawn"},
                   FieldTable<RespawnFields>().Number("seconds", &RespawnFields::seconds, {"再出現までの時間", "Delay"},
                                                      {.range = {.above = 0.0}, .initial = 30.0, .unit = "s"}));
    return table;
}

std::optional<SceneData> ReadPickupPoint(const Json::ObjectView& data, const SceneTables& tables, std::string& error) {
    PointFields read;
    try {
        read = PointTable().Read(data, tables, "a pickup point");
    } catch (const std::runtime_error& failure) {
        error = failure.what();
        return std::nullopt;
    }
    PickupPoint point{.at = read.at, .yaw = read.yaw, .content = read.content, .respawn = {}};
    if (read.respawn) point.respawn = PickupRespawn{read.respawn->seconds};
    K::Hasher h;
    HashValue(h, std::string("gyo.object_fps_pvp.pickup_point/2"));
    HashValue(h, point);
    return SceneData{Digest64(h), [point](K::World& world, const K::EntityId entity) {
                         world.Insert(entity, point);
                         world.Insert(entity, PickupSlot{});
                     }};
}
} // namespace

Placeable PlaceablePickup() {
    return {.kind = kPickupsKind,
            .label = {"拾えるアイテム", "Pickup"},
            .icon = "pickup",
            .firstId = 201,
            .at = "at",
            .yaw = "yaw",
            .box = {.size = std::array<double, 3>{0.4, 0.2, 0.4}, .pivot = {0.5, 0.0, 0.5}, .color = std::array<double, 3>{0.9, 0.8, 0.3}},
            .fields = PointTable().Notes()};
}

SceneKind PickupsKind() {
    SceneKind kind;
    kind.name = kPickupsKind;
    kind.build = [](O::WorldSetup& setup) {
        K::Registrar& r = setup.Registrar();
        r.Component<PickupPoint>({.name = "PickupPoint"});
        A::AuthorityEntry(setup).Component<PickupSlot>("PickupSlot", {.rollback = A::RollbackChoice::NoRollback});
        // As MoveItems (RegisterGroundItems): a writer of decision data that does not roll back, never resimulated.
        K::SystemOptions spawn = FixedSystem("SpawnPickups", std::string(O::DefaultSchedules::update), {}, Networked(setup));
        RB::RollbackEntry(setup).SkipDuringResimulation(spawn);
        r.AddSystem<&SpawnPickups>(std::move(spawn));
    };
    kind.readScene = &ReadPickupPoint;
    return kind;
}

} // namespace object_fps_pvp::world
