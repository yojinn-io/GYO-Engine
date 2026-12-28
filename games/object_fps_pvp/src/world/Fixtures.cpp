#include "object_fps_pvp/world/Fixtures.hpp"

#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/Containers.hpp"
#include "object_fps_pvp/world/ContentHash.hpp"
#include "object_fps_pvp/world/GameSystems.hpp"
#include "object_fps_pvp/world/Interaction.hpp"
#include "object_fps_pvp/world/Loot.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"
#include "world/Placeables.hpp"

#include "engine/authority/Registrations.hpp"
#include "engine/base/Assert.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/net/NetModule.hpp"
#include "engine/net/Replication.hpp"
#include "engine/physics_3d/Collider.hpp"
#include "engine/rollback/Registrations.hpp"

#include <algorithm>
#include <array>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace object_fps_pvp::world {

namespace A = GYO::Engine::Authority;
namespace N = GYO::Engine::Net;
namespace P = GYO::Engine::Physics3d;
namespace RB = GYO::Engine::Rollback;
namespace T = GYO::Engine::Transform;

void HashValue(K::Hasher& h, const FixtureShape& v) {
    for (const float value : {v.at.x, v.at.y, v.at.z, v.yaw, v.size.x, v.size.y, v.size.z}) HashValue(h, value);
}
void HashValue(K::Hasher& h, const MerchantStand& v) {
    HashValue(h, v.shape);
    HashValue(h, v.merchant);
}
void HashValue(K::Hasher& h, const StashChest& v) { HashValue(h, v.shape); }
void HashValue(K::Hasher& h, const DeployGate& v) { HashValue(h, v.shape); }
void HashValue(K::Hasher& h, const ExtractPoint& v) { HashValue(h, v.shape); }
void HashValue(K::Hasher& h, const LootChest& v) {
    HashValue(h, v.shape);
    HashValue(h, v.table);
}
void HashValue(K::Hasher& h, const DeployCutscene& v) { HashValue(h, v.timeline); }
void HashValue(K::Hasher& h, const DeployState& v) {
    HashValue(h, v.ready);
    HashValue(h, v.needed);
}
void HashValue(K::Hasher& h, const Departures& v) {
    HashValue(h, static_cast<std::uint64_t>(v.users.size()));
    for (const std::uint64_t user : v.users) HashValue(h, user);
}

P::Cuboid FixtureBox(const FixtureShape& shape) { return P::Cuboid{shape.size * 0.5F}; }

T::Transform FixturePose(const FixtureShape& shape) {
    T::Transform pose;
    pose.translation = shape.at + Math::Vec3{0.0F, 0.5F * shape.size.y, 0.0F};
    // A turn about +Y by the yaw takes +Z to the facing (sim::ViewDirection), as a target's.
    pose.rotation = Math::MakeQuaternionFromAxisAngle(Math::Vec3{0.0F, 1.0F, 0.0F}, shape.yaw);
    return pose;
}

namespace {

N::Codec<DeployState> DeployStateCodec() {
    return {[](N::NetWriter& w, const DeployState& v) {
                w.Value(v.ready);
                w.Value(v.needed);
            },
            [](N::NetReader& r, DeployState& v) { return r.Value(v.ready) && r.Value(v.needed) && v.ready <= v.needed; }, 1};
}

// What every fixture's data has. reach: metres from the eye; none: the interaction rules'.
struct FixtureFields final {
    Math::Vec3 at{};
    float yaw = 0.0F;
    Math::Vec3 size{};
    Math::Vec3 color{};
    std::optional<float> reach;
};

// size and color: a newly placed one's, which its kind says.
FieldTable<FixtureFields> FixtureTable(const std::array<double, 3> size, const std::array<double, 3> color) {
    return FieldTable<FixtureFields>()
        .Position("at", &FixtureFields::at, {"位置", "Position"})
        .Angle("yaw", &FixtureFields::yaw, {"向き", "Direction"}, {.initial = 0.0})
        .Size("size", &FixtureFields::size, {"大きさ", "Size"}, size)
        .Color("color", &FixtureFields::color, {"色", "Color"}, color)
        .Number("reach", &FixtureFields::reach, {"操作できる距離", "Use distance"},
                {.range = {.above = 0.0}, .unit = "m", .help = Words{"未入力なら、ルールの距離を使います", "If empty, the distance in the rules is used"}});
}

FixtureShape ShapeOf(const FixtureFields& read) { return {.at = read.at, .yaw = read.yaw, .size = read.size, .color = read.color}; }

// Every fixture stands on its place, a box of its size.
Placeable PlaceableFixture(Words label, std::string icon, const std::uint32_t firstId, const bool againstWall, std::vector<FieldNote> fields) {
    return {.label = std::move(label),
            .icon = std::move(icon),
            .firstId = firstId,
            .at = "at",
            .yaw = "yaw",
            .box = {.size = "size", .pivot = {0.5, 0.0, 0.5}, .color = "color"},
            .againstWall = againstWall,
            .fields = std::move(fields)};
}

// The object of a fixture: the digest of what its reader read (its kind's tag, its components' values -- its box, not
// its color -- and its reach after a mark when it has one), and its entity: the kind's components, Interactable, the
// collider and its pose.
template <typename... Own>
SceneData FixtureObject(const std::string& tag, const FixtureFields& read, Own... own) {
    std::optional<InteractionReach> reach;
    if (read.reach) reach = InteractionReach{*read.reach};
    K::Hasher h;
    HashValue(h, tag);
    (HashValue(h, own), ...);
    if (reach) {
        HashValue(h, std::string("reach"));
        HashValue(h, *reach);
    }
    return SceneData{Digest64(h), [shape = ShapeOf(read), reach, ... own = std::move(own)](K::World& world, const K::EntityId entity) {
                         if (reach) world.Insert(entity, *reach);
                         (world.Insert(entity, own), ...);
                         world.Insert(entity, Interactable{});
                         world.Insert(entity, P::Collider{P::Shape{FixtureBox(shape)}});
                         world.Insert(entity, FixturePose(shape));
                     }};
}

// merchant: its id, 1 to kMaxMerchantIdBytes bytes. Whether the content has it is its Client's to say.
struct MerchantFields final {
    FixtureFields fixture;
    std::string merchant;
};

std::string ReadMerchantId(std::string id, const std::string& at, const SceneTables&) {
    if (id.empty() || id.size() > kMaxMerchantIdBytes) throw std::runtime_error(at + " is not 1 to " + std::to_string(kMaxMerchantIdBytes) + " bytes");
    return id;
}

const FieldTable<MerchantFields>& MerchantTable() {
    static const FieldTable<MerchantFields> table = FieldTable<MerchantFields>()
                                                        .Part(&MerchantFields::fixture, FixtureTable({0.8, 1.8, 0.8}, {0.85, 0.6, 0.2}))
                                                        .Reference("merchant", &MerchantFields::merchant, {"商人の種類", "Merchant"}, MerchantList(), &ReadMerchantId);
    return table;
}

std::optional<SceneData> ReadMerchant(const Json::ObjectView& data, const SceneTables& tables, SceneProblem& problem) {
    return ReadObject(MerchantTable(), data, tables, "a merchant", problem, [](const MerchantFields& read) {
        return FixtureObject("gyo.object_fps_pvp.merchant/1", read.fixture, MerchantStand{ShapeOf(read.fixture), read.merchant});
    });
}

const FieldTable<FixtureFields>& StashTable() {
    static const FieldTable<FixtureFields> table = FixtureTable({1.2, 0.8, 0.8}, {0.45, 0.3, 0.15});
    return table;
}

std::optional<SceneData> ReadStash(const Json::ObjectView& data, const SceneTables& tables, SceneProblem& problem) {
    return ReadObject(StashTable(), data, tables, "a stash chest", problem,
                      [](const FixtureFields& read) { return FixtureObject("gyo.object_fps_pvp.stash/1", read, StashChest{ShapeOf(read)}); });
}

const FieldTable<FixtureFields>& ExtractTable() {
    static const FieldTable<FixtureFields> table = FixtureTable({1.2, 2.4, 1.2}, {0.2, 0.8, 0.9});
    return table;
}

std::optional<SceneData> ReadExtract(const Json::ObjectView& data, const SceneTables& tables, SceneProblem& problem) {
    return ReadObject(ExtractTable(), data, tables, "an extraction point", problem,
                      [](const FixtureFields& read) { return FixtureObject("gyo.object_fps_pvp.extract/1", read, ExtractPoint{ShapeOf(read)}); });
}

// slots: 1 to kMaxNumberedSlots. table: a loot table (its place in the content's) that never gives more items than the
// slots: a roll always fits, so nothing is left over while a match is played. name: a name's id (DisplayName); none:
// kChestNameId. It is the picture's: not in the digest.
struct ChestFields final {
    FixtureFields fixture;
    std::uint32_t slots = 0;
    std::uint32_t table = 0;
    std::optional<std::string> name;
};

std::uint32_t ReadLootTable(const std::string& id, const std::string& at, const SceneTables& tables) {
    const std::optional<std::uint32_t> table = FindLootTable(tables.loot, id);
    if (!table) throw std::runtime_error(at + " '" + id + "' is no loot table's id");
    return *table;
}

std::optional<std::string> MoreThanItsSlots(const ChestFields& read, const SceneTables& tables) {
    const LootTable& loot = tables.loot[read.table];
    const std::uint32_t most = loot.maxItems;
    if (most > read.slots) {
        return "table '" + loot.id + "' can give " + std::to_string(most) + " items, the chest has " + std::to_string(read.slots) + " slots";
    }
    return std::nullopt;
}

const FieldTable<ChestFields>& ChestTable() {
    static const FieldTable<ChestFields> table =
        FieldTable<ChestFields>()
            .Part(&ChestFields::fixture, FixtureTable({1.0, 0.6, 0.6}, {0.45, 0.32, 0.18}))
            .Integer("slots", &ChestFields::slots, {"枠の数", "Slots"}, 12, {.min = 1, .max = kMaxNumberedSlots},
                     "slots is not 1 to " + std::to_string(kMaxNumberedSlots))
            .Reference("table", &ChestFields::table, {"ドロップ表", "Loot table"}, LootTableList(), &ReadLootTable,
                       Words{"箱の中身を決める表", "What the chest holds"})
            .Id("name", &ChestFields::name, {"名前の ID", "Name Id"}, kMaxDisplayNameBytes)
            .Rule("slots", {"枠が足りません。ドロップ表から出る数が入りません", "Too few slots for what the loot table can give"}, &MoreThanItsSlots);
    return table;
}

std::optional<SceneData> ReadChest(const Json::ObjectView& data, const SceneTables& tables, SceneProblem& problem) {
    return ReadObject(ChestTable(), data, tables, "a loot chest", problem, [](const ChestFields& read) {
        const DisplayName name{read.name.value_or(kChestNameId)};
        SceneData scene = FixtureObject("gyo.object_fps_pvp.chest/1", read.fixture, LootChest{ShapeOf(read.fixture), read.table},
                                        Container{NumberedSlots{read.slots}});
        scene.put = [put = std::move(scene.put), name](K::World& world, const K::EntityId entity) {
            put(world, entity);
            world.Insert(entity, name);
        };
        scene.names.push_back(name.id);
        return scene;
    });
}

// cutscene: a timeline's asset id. Its Client loads it with the game screen and plays it; one that does not load is not
// played. It is the picture's: not in the digest.
struct DeployFields final {
    FixtureFields fixture;
    std::optional<std::string> cutscene;
};

const FieldTable<DeployFields>& DeployTable() {
    static const FieldTable<DeployFields> table =
        FieldTable<DeployFields>()
            .Part(&DeployFields::fixture, FixtureTable({0.2, 2.2, 1.4}, {0.2, 0.6, 0.3}))
            .Reference("cutscene", &DeployFields::cutscene, {"出発のカットシーン", "Cutscene"}, TimelineList(),
                       [](std::string id, const std::string&, const SceneTables&) { return id; });
    return table;
}

// A gate counts nobody until the authority's first step.
std::optional<SceneData> ReadDeploy(const Json::ObjectView& data, const SceneTables& tables, SceneProblem& problem) {
    return ReadObject(DeployTable(), data, tables, "a deploy gate", problem, [](const DeployFields& read) {
        std::optional<DeployCutscene> cutscene;
        if (read.cutscene) cutscene = DeployCutscene{*read.cutscene};
        SceneData scene = FixtureObject("gyo.object_fps_pvp.deploy/1", read.fixture, DeployGate{ShapeOf(read.fixture)});
        scene.put = [put = std::move(scene.put), cutscene](K::World& world, const K::EntityId entity) {
            put(world, entity);
            world.Insert(entity, DeployState{});
            if (cutscene) world.Insert(entity, *cutscene);
        };
        if (cutscene) scene.timelines.push_back(cutscene->timeline);
        return scene;
    });
}

// The authority, FixedUpdate/PostUpdate after JudgeInteractions: each Interacted whose target is a gate sets its
// player off, by the team rule's departure rule (cutscene product-deploy-shot J22, R1 B). Each: the player that used the
// gate is given a DepartureRecord naming it, once (the record is the one fact: a settled player is gone with it, so
// coming again he sets off anew; a player in a vacant seat keeps it). Together: its user is kept in Departures (once;
// while the leg lasts, through a vacant seat and back), and when the leg ends every player there (one in a vacant seat
// too) is given a record naming the gate used last (none used in that step -- the last one waited for went away -- :
// the first gate). The players counted are the connected ones (a player in a vacant seat is not: its user is away and
// does not hold the others). Every gate says how many of them have set off; when one at least is counted and all of
// them have, the leg ends (LegEnd, once).
K::SystemResult CountDepartures(K::MessageReader<Interacted> interacted, K::Query<K::Read<DeployGate>, K::Write<DeployState>> gates,
                                K::Query<K::Read<Owner>, K::Read<PlayerBody>> players, K::Res<SeatedPlayers> seated,
                                K::ResMut<Departures> departures, K::ResMut<LegEnd> leg, K::Res<GameRules> rules,
                                K::Query<K::Read<DepartureRecord>> departed,
                                K::CommandsFor<K::Inserts<DepartureRecord>, K::Removes<>> records) {
    std::optional<K::EntityId> usedGate;
    const bool together = rules->tables.departure.together;
    // Each: the players set off in this step (the commands apply after the System).
    std::set<K::EntityId> setOff;
    for (const Interacted* used : interacted.Read()) {
        if (!gates.Contains(used->target)) continue;
        usedGate = used->target;
        const Owner* owner = players.Get<Owner>(used->actor);
        if (!together) {
            if (owner != nullptr && !departed.Contains(used->actor) && setOff.insert(used->actor).second) {
                records.Insert(used->actor, DepartureRecord{used->target});
            }
            continue;
        }
        if (owner != nullptr && !departures.Read().users.contains(owner->userId)) {
            departures->users.insert(owner->userId);
        }
    }
    std::size_t needed = 0;
    std::size_t ready = 0;
    players.ForEach([&](const K::EntityId id, const Owner& owner, const PlayerBody&) {
        if (seated->vacant.contains(owner.userId)) return;
        ++needed;
        if (together ? departures.Read().users.contains(owner.userId) : departed.Contains(id) || setOff.contains(id)) ++ready;
    });
    constexpr std::size_t most = std::numeric_limits<std::uint8_t>::max();
    const DeployState state{static_cast<std::uint8_t>(std::min(ready, most)), static_cast<std::uint8_t>(std::min(needed, most))};
    gates.ForEach([&](K::EntityId, const DeployGate&, K::Mut<DeployState> shown) {
        if (!(shown.Read() == state)) shown.Get() = state;
    });
    if (!leg.Read().ended && needed > 0 && ready == needed) {
        leg->ended = true;
        if (together) {
            const K::EntityId gate = usedGate ? *usedGate : gates.Entities().front();
            players.ForEach([&](const K::EntityId id, const Owner&, const PlayerBody&) { records.Insert(id, DepartureRecord{gate}); });
        }
    }
    return {};
}

} // namespace

Placeable PlaceableMerchant() { return PlaceableFixture({"商人", "Merchant"}, "merchant", 301, true, MerchantTable().Notes()); }
Placeable PlaceableStash() { return PlaceableFixture({"倉庫", "Stash"}, "stash", 401, true, StashTable().Notes()); }
Placeable PlaceableDeploy() { return PlaceableFixture({"出発口", "Departure point"}, "deploy", 501, false, DeployTable().Notes()); }
Placeable PlaceableExtract() { return PlaceableFixture({"撤離地点", "Extraction point"}, "extract", 601, false, ExtractTable().Notes()); }
Placeable PlaceableChest() { return PlaceableFixture({"宝箱", "Chest"}, "chest", 801, true, ChestTable().Notes()); }

SceneKind MerchantsKind() {
    SceneKind kind;
    kind.name = kMerchantsKind;
    kind.build = [](O::WorldSetup& setup) {
        setup.Registrar().Component<MerchantStand>({.name = "MerchantStand"});
    };
    kind.readScene = &ReadMerchant;
    return kind;
}

SceneKind StashKind() {
    SceneKind kind;
    kind.name = kStashKind;
    kind.build = [](O::WorldSetup& setup) {
        setup.Registrar().Component<StashChest>({.name = "StashChest"});
    };
    kind.readScene = &ReadStash;
    return kind;
}

SceneKind DeployKind() {
    SceneKind kind;
    kind.name = kDeployKind;
    kind.build = [](O::WorldSetup& setup) {
        K::Registrar& r = setup.Registrar();
        r.Component<DeployGate>({.name = "DeployGate"});
        r.Component<DeployCutscene>({.name = "DeployCutscene"});
        r.Resource<Departures>({.name = "Departures"});
        A::AuthorityEntry(setup).Component<DeployState>("DeployState");
        if (Networked(setup)) N::NetEntry(setup).Replicate<DeployState>("DeployState", DeployStateCodec());
        // It writes DepartureRecord, decision data that does not roll back: like the pickup (world/MoveItems.cpp) it is
        // truly never resimulated (the Match does not roll back, a Client does not run it), and says so for AU-E6.
        K::SystemOptions count =
            FixedSystem("CountDepartures", std::string(O::DefaultSchedules::postUpdate), {JudgeInteractionsSystem{}}, Networked(setup));
        RB::RollbackEntry(setup).SkipDuringResimulation(count);
        r.AddSystem<&CountDepartures>(std::move(count));
        setup.Prepare([](K::World& world) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
            world.SetResource(Departures{});
            return {};
        });
    };
    kind.readScene = &ReadDeploy;
    return kind;
}

SceneKind ExtractsKind() {
    SceneKind kind;
    kind.name = kExtractsKind;
    // Its component is JudgeRounds', which ends rounds on an arena without a point too (RegisterRoundEnd).
    kind.build = [](O::WorldSetup&) {};
    kind.readScene = &ReadExtract;
    return kind;
}

SceneKind ChestsKind() {
    SceneKind kind;
    kind.name = kChestsKind;
    // Its components and what fills it are the core's (RegisterLootChests): the search asks every World for them.
    kind.build = [](O::WorldSetup&) {};
    kind.readScene = &ReadChest;
    return kind;
}

} // namespace object_fps_pvp::world
