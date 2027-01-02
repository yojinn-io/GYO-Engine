#include "object_fps_pvp/world/Monsters.hpp"

#include "object_fps_pvp/sim/CombatRules.hpp"
#include "object_fps_pvp/world/Areas.hpp"
#include "object_fps_pvp/world/ContentHash.hpp"
#include "object_fps_pvp/world/FinalStats.hpp"
#include "object_fps_pvp/world/Flights.hpp"
#include "object_fps_pvp/world/GameSystems.hpp"
#include "object_fps_pvp/world/MonsterLoot.hpp"
#include "object_fps_pvp/world/MonsterMind.hpp"
#include "object_fps_pvp/world/MonsterPatrol.hpp"
#include "object_fps_pvp/world/MonsterRoute.hpp"
#include "object_fps_pvp/world/MonsterStrike.hpp"
#include "object_fps_pvp/world/Scene.hpp"
#include "object_fps_pvp/world/Sight.hpp"
#include "world/ContentReading.hpp"
#include "world/RouteCheck.hpp"
#include "world/SceneFields.hpp"
#include "world/Placeables.hpp"
#include "world/Respawn.hpp"

#include "engine/authority/Registrations.hpp"
#include "engine/base/Assert.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/math/scalar/Angle.hpp"
#include "engine/net/NetModule.hpp"
#include "engine/net/Replication.hpp"
#include "engine/physics_3d/Collider.hpp"
#include "engine/rollback/Registrations.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <algorithm>
#include <any>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace object_fps_pvp::world {

namespace A = GYO::Engine::Authority;
namespace Base = GYO::Engine::Base;
namespace N = GYO::Engine::Net;
namespace P = GYO::Engine::Physics3d;
namespace RB = GYO::Engine::Rollback;
namespace T = GYO::Engine::Transform;
namespace WT = GYO::Engine::WorldTime;

void HashValue(K::Hasher& h, const MonsterBody& v) {
    for (const float value : {v.feet.x, v.feet.y, v.feet.z, v.yaw}) HashValue(h, value);
    HashValue(h, v.gait.round);
    HashValue(h, v.gait.walking);
    HashValue(h, v.gait.running);
}

void HashValue(K::Hasher& h, const MonsterHealth& v) {
    HashValue(h, v.hp);
    HashValue(h, v.hurtTick);
    HashValue(h, v.deathTick);
    HashValue(h, v.killer);
}

void HashValue(K::Hasher& h, const MonsterPoint& v) {
    for (const float value : {v.at.x, v.at.y, v.at.z, v.yaw}) HashValue(h, value);
    HashValue(h, v.spawn);
    HashValue(h, static_cast<std::uint8_t>(v.respawnSeconds ? 1 : 0));
    if (v.respawnSeconds) HashValue(h, *v.respawnSeconds);
}

void HashValue(K::Hasher& h, const MonsterSlot& v) {
    HashValue(h, v.monster);
    HashValue(h, v.readyTick);
    HashValue(h, v.turns);
}

namespace {

// The behaviour a route belongs to.
constexpr std::string_view kPatrol = "patrol";

// No tick: a point that brings out no more.
constexpr std::uint64_t kNever = std::numeric_limits<std::uint64_t>::max();

N::Codec<MonsterBody> MonsterBodyCodec() {
    return {[](N::NetWriter& w, const MonsterBody& v) {
                w.Value(v.feet.x);
                w.Value(v.feet.y);
                w.Value(v.feet.z);
                w.Value(v.yaw);
                w.Value(v.gait.round);
                w.Value(v.gait.walking);
                w.Value(v.gait.running);
            },
            [](N::NetReader& r, MonsterBody& v) {
                return r.Value(v.feet.x) && r.Value(v.feet.y) && r.Value(v.feet.z) && r.Value(v.yaw) && r.Value(v.gait.round) && r.Value(v.gait.walking) &&
                       r.Value(v.gait.running);
            },
            3};
}

N::Codec<MonsterHealth> MonsterHealthCodec() {
    return {[](N::NetWriter& w, const MonsterHealth& v) {
                w.Value(v.hp);
                w.Value(v.hurtTick);
                w.Value(v.deathTick);
                w.Value(v.killer);
            },
            [](N::NetReader& r, MonsterHealth& v) { return r.Value(v.hp) && r.Value(v.hurtTick) && r.Value(v.deathTick) && r.Value(v.killer); }, 2};
}

// The one way a monster is gone. (Its death is JudgeShots': the step its HP is.)
K::SystemResult RemoveMonsters(K::Query<K::Read<MonsterHealth>, K::Read<CharacterKindId>> monsters, K::Res<GameRules> rules, K::Res<WT::Tick> tick,
                               K::Res<WT::ActiveTime> time, K::Despawn despawn) {
    monsters.ForEach([&](const K::EntityId id, const MonsterHealth& health, const CharacterKindId& kind) {
        if (health.Alive()) return;
        const std::optional<double>& remains = KindOf(*rules, kind).remainsSeconds;
        GYO_ASSERT(remains && "a kind that is not the players' says how long its body stays (character::ParseCharacter)");
        if (tick->value >= health.deathTick + sim::TicksFor(*remains, static_cast<std::uint64_t>(time->delta))) despawn.Entity(id);
    });
    return {};
}

// By ascending point. The time to the next counts from the death, not from when the body is gone, and the next never
// comes before that.
K::SystemResult SpawnMonsters(K::Query<K::Read<MonsterPoint>, K::Read<MonsterHabits>, K::Write<MonsterSlot>> points, K::Query<K::Read<MonsterHealth>> monsters,
                              K::Res<GameRules> rules, K::Res<WT::Tick> tick, K::Res<WT::ActiveTime> time,
                              K::Spawn<K::Bundle<CharacterKindId, MonsterBody, MonsterHealth>> spawn,
                              K::CommandsFor<K::Inserts<PartHealth, MonsterBrain, MonsterIntent, MonsterFooting, MonsterRoute, MonsterAct, MonsterMood, MonsterPatrol, MonsterDrop, BoltAim>,
                                              K::Removes<>> commands) {
    for (const K::EntityId id : points.Entities()) {
        const MonsterPoint& point = *points.Get<MonsterPoint>(id);
        const MonsterSlot was = *points.Get<MonsterSlot>(id);
        MonsterSlot slot = was;
        if (const MonsterHealth* out = monsters.Get<MonsterHealth>(slot.monster)) {
            if (!out->Alive()) {
                const auto wait = [&] { return sim::TicksFor(*point.respawnSeconds, static_cast<std::uint64_t>(time->delta)); };
                slot.readyTick = point.respawnSeconds ? out->deathTick + wait() : kNever;
            }
        } else if (tick->value >= slot.readyTick) {
            if (point.spawn >= rules->monsterSpawns.size()) {
                return Base::Err(K::KernelError(K::KernelErrorCode::SystemFailed, "object_fps_pvp: a monster point's spawn is not in the table"));
            }
            const MonsterSpawn& comes = rules->monsterSpawns[point.spawn];
            const CharacterKindId kind{comes.character};
            const float yaw = Math::WrapRadians(point.yaw);
            auto monster = spawn.New(kind, MonsterBody{point.at, yaw}, MonsterHealth{.hp = KindOf(*rules, kind).stats.maximumHp});
            if (!monster) return Base::Err(std::move(monster).error());
            if (std::optional<PartHealth> whole = WholePartHealth(*rules, *monster, kind)) commands.Insert(*monster, std::move(*whole));
            if (const std::optional<std::uint32_t> brain = comes.brain) {
                commands.Insert(*monster, MonsterBrain{.brain = *brain, .behaviours = points.Get<MonsterHabits>(id)->behaviours, .home = point.at, .homeYaw = yaw,
                                                       .attackReady = std::vector<std::uint64_t>(KindOf(*rules, kind).attacks.size(), 0)});
                commands.Insert(*monster, MonsterIntent{});
                commands.Insert(*monster, MonsterFooting{.progressAt = point.at, .progressTick = tick->value});
                commands.Insert(*monster, MonsterRoute{});
                commands.Insert(*monster, MonsterAct{});
                // From the start, not from its first thought: what it comes to by that thought is a change, as any other.
                commands.Insert(*monster, MonsterMood{sim::MoodNumber(KindOf(*rules, kind).moods, sim::FirstMood(rules->brains.at(*brain)))});
                // Home is where it begins, and where it rests first.
                commands.Insert(*monster, MonsterPatrol{.point = id, .post = point.at});
                const std::vector<sim::MeleeAttack>& attacks = KindOf(*rules, kind).attacks;
                if (std::ranges::any_of(attacks, [](const sim::MeleeAttack& one) { return one.bolt.has_value(); })) commands.Insert(*monster, BoltAim{});
            }
            if (comes.loot) commands.Insert(*monster, MonsterDrop{.spawn = point.spawn, .point = id, .turn = slot.turns});
            slot.monster = *monster;
            ++slot.turns;
        }
        if (!(slot == was)) *points.GetMut<MonsterSlot>(id) = slot;
    }
    return {};
}

// Both ends, FixedUpdate/First (as PoseCorpses): a monster of a kind with a solid part, the first time a World has it, has
// the box of that part where it stands. It never moves (character::ParseCharacter), so it is placed once.
K::SystemResult PlaceSolids(K::Query<K::Read<MonsterBody>, K::Read<CharacterKindId>, K::Without<MonsterSolid>> monsters, K::Res<GameRules> rules,
                            K::CommandsFor<K::Inserts<T::Transform, P::Collider, MonsterSolid>, K::Removes<>> commands) {
    monsters.ForEach([&](const K::EntityId id, const MonsterBody& body, const CharacterKindId& kindId) {
        const character::HitShapeDefinition* const solid = character::SolidShape(KindOf(*rules, kindId));
        if (solid == nullptr) return;
        T::Transform at;
        at.rotation = Math::MakeQuaternionFromAxisAngle(Math::Vec3{0.0F, 1.0F, 0.0F}, body.yaw);
        at.translation = body.feet + Math::Rotate(at.rotation, solid->offset);
        commands.Insert(id, at);
        commands.Insert(id, P::Collider{P::Shape{P::Cuboid{solid->half}}});
        commands.Insert(id, MonsterSolid{});
    });
    return {};
}

// A point's data. spawn: an entry of the spawn table (its place in the content's). respawn: from a death.
struct PointFields final {
    Math::Vec3 at{};
    float yaw = 0.0F;
    std::uint32_t spawn = 0;
    sim::BehaviourSet behaviours = sim::UnsaidBehaviours();
    std::optional<PatrolRoute> route;
    std::optional<RespawnFields> respawn;
};

std::uint32_t ReadSpawn(const std::string& id, const std::string& at, const SceneTables& tables) {
    const auto spawn = std::find_if(tables.monsterSpawns.begin(), tables.monsterSpawns.end(), [&](const MonsterSpawn& one) { return one.id == id; });
    if (spawn == tables.monsterSpawns.end()) RefuseName(tables.unreadSpawns, id, at + " '" + id + "' is not in spawns/spawns.json");
    return static_cast<std::uint32_t>(spawn - tables.monsterSpawns.begin());
}

// What dies again and again and never goes would pile up without end.
std::optional<std::string> LootThatStays(const PointFields& read, const SceneTables& tables) {
    const MonsterSpawn& spawn = tables.monsterSpawns[read.spawn];
    if (!read.respawn || !spawn.loot || spawn.loot->seconds) return std::nullopt;
    return "respawn, and spawn '" + spawn.id + "' has loot without seconds: what it leaves would never go";
}

const character::CharacterDefinition& ComesTo(const PointFields& read, const SceneTables& tables) {
    const std::size_t kind = tables.monsterSpawns[read.spawn].character;
    GYO_ASSERT(kind < tables.characters.size() && "the tables have every kind their spawns name");
    return tables.characters[kind];
}

// The next of what stands in the way would come upon whoever is there.
std::optional<std::string> SolidThatComesAgain(const PointFields& read, const SceneTables& tables) {
    const character::CharacterDefinition& kind = ComesTo(read, tables);
    if (!read.respawn || kind.solidPart == sim::HitPart::None) return std::nullopt;
    return "respawn, and character '" + kind.name + "' has a solid_part: it would come upon who stands there";
}

FieldTable<PatrolRoute> RouteTable() {
    // So that no monster stands so long that it seems to have stopped for good.
    const data::FieldRange rest{.min = 0.5, .max = 60.0};
    return FieldTable<PatrolRoute>()
        .List("points", &PatrolRoute::points, {"地点", "Points"},
              data::GroupElement({"地点", "Point"}, FieldTable<PatrolPoint>().Position("at", &PatrolPoint::at, {"位置", "Position"})),
              {.min = 1, .max = 16, .refusal = "does not have 1 to 16 points"})
        .Choice("at_end", &PatrolRoute::atEnd, {"最後まで来たら", "At the end"},
                {{"back", PatrolEnd::Back, {"来た道を戻る", "Goes back the way it came"}}, {"loop", PatrolEnd::Loop, {"ぐるっと回る", "Goes round again"}}})
        .Number("rest_seconds", &PatrolRoute::restSeconds, {"止まる時間（最短）", "Rests at least"},
                {.range = rest, .initial = 2.0, .unit = "s", .refusal = "is not from 0.5 to 60"})
        .Number("rest_to_seconds", &PatrolRoute::restToSeconds, {"止まる時間（最長）", "Rests at most"},
                {.range = rest, .initial = 5.0, .unit = "s", .refusal = "is not from 0.5 to 60"})
        .When("rest_seconds", [](const PatrolRoute& read, const SceneTables&) { return read.restSeconds.has_value(); }, "rest_to_seconds without rest_seconds")
        .Rule("rest_to_seconds", {"最長は最短より短くできません", "The longest is not shorter than the shortest"},
              [](const PatrolRoute& read, const SceneTables&) -> std::optional<std::string> {
                  if (!read.restSeconds || read.restToSeconds >= *read.restSeconds) return std::nullopt;
                  return "rest_to_seconds is under rest_seconds";
              });
}

// Whether what comes at the point has the behaviour, on or off.
auto Has(const std::size_t behaviour) {
    return [behaviour](const PointFields& read, const SceneTables& tables) {
        const std::optional<std::uint32_t> brain = tables.monsterSpawns[read.spawn].brain;
        return brain && tables.brains[*brain].behaviours.test(behaviour);
    };
}

// What goes with a behaviour is there only for a monster that has it.
void OnlyWith(FieldTable<PointFields>& table, const std::size_t behaviour) {
    const sim::Behaviour& of = sim::kBehaviours[behaviour];
    table.When("spawn.brain.behaviours." + std::string(of.name), Has(behaviour), "its spawn's brain has no '" + std::string(of.name) + "'",
               Words{"この行動には「" + std::string(of.ja) + "」がありません", "This brain has no \"" + std::string(of.en) + "\""});
}

FieldTable<PointFields> MakePointTable() {
    FieldTable<PointFields> table;
    table.Position("at", &PointFields::at, {"位置", "Position"})
        .Angle("yaw", &PointFields::yaw, {"向き", "Direction"}, {.initial = 0.0, .step = kYawStep})
        .Reference("spawn", &PointFields::spawn, {"モンスターの種類", "Monster"}, MonsterSpawnList(), &ReadSpawn);
    for (std::size_t i = 0; i < sim::kBehaviours.size(); ++i) {
        const sim::Behaviour& one = sim::kBehaviours[i];
        table.Switch(std::string(one.name), [i](PointFields& read, const bool on) { read.behaviours.set(i, on); }, {std::string(one.ja), std::string(one.en)}, one.on)
            .Help({std::string(one.helpJa), std::string(one.helpEn)});
        OnlyWith(table, i);
    }
    table.Group("route", &PointFields::route, {"経路", "Route"}, RouteTable());
    OnlyWith(table, *sim::BehaviourNamed(kPatrol));
    table.Group("respawn", &PointFields::respawn, {"再出現", "Respawn"}, RespawnTable())
        .Rule("respawn",
              {"このモンスターのドロップは消えないので、再出現できません。データの「モンスター」で「消えるまでの時間」を入れるか、この「再出現」をなくしてください",
               "What this monster leaves never goes, so it cannot come again: give its monster in the data a time to go, or take this respawn out"},
              &LootThatStays)
        .Rule("respawn",
              {"このモンスターは道をふさぐので、再出現できません",
               "This monster stands in the way, so it cannot come again"},
              &SolidThatComesAgain);
    return table;
}

const FieldTable<PointFields>& PointTable() {
    static const FieldTable<PointFields> table = MakePointTable();
    return table;
}

// What the link reads of a point again.
struct PointAt final {
    Math::Vec3 at{};
    std::uint32_t spawn = 0;
    MonsterHabits habits{};
    // The spawn whose health shows on the screen (empty: over its head).
    std::string onScreen{};
};

// Whose health shows on the screen shows it to those in its area (character::HealthBar::Screen): out of one it would never.
// One of an area sees nobody outside it (AreaAt): a route out of it would lead it past them.
std::optional<SceneFault> LinkMonsterPoints(SceneContent& scene, const SceneSite&) {
    const std::vector<Area> areas = AreasOf(scene);
    for (std::size_t i = 0; i < scene.objects.size(); ++i) {
        const auto* point = std::any_cast<PointAt>(&scene.objects[i].data.read);
        if (scene.objects[i].kind != kMonstersKind || point == nullptr) continue;
        const auto area = std::ranges::find_if(areas, [&](const Area& one) { return one.Holds(point->at); });
        if (area != areas.end()) {
            if (!point->habits.route) continue;
            const std::vector<PatrolPoint>& stops = point->habits.route->points;
            const auto out = std::ranges::find_if_not(stops, [&](const PatrolPoint& stop) { return area->Holds(stop.at); });
            if (out == stops.end()) continue;
            const std::string place = std::to_string(out - stops.begin());
            return SceneFault{.object = i,
                              .what = "route.points[" + place + "] is outside the area its point is in",
                              .member = "route.points[" + place + "].at",
                              .message = Words{"経路の地点は、モンスターと同じエリアの中に置いてください", "The points of its route have to be in the monster's area"}};
        }
        if (point->onScreen.empty()) continue;
        return SceneFault{.object = i,
                          .what = "spawn '" + point->onScreen + "' shows its health on the screen to those in its area, and at is in none",
                          .member = "at",
                          .message = Words{"このモンスターの体力バーは画面に出るので、エリアの中に置いてください",
                                           "This monster's health bar is on the screen, so it has to be in an area"}};
    }
    return std::nullopt;
}

std::optional<SceneData> ReadMonsterPoint(const Json::ObjectView& data, const SceneTables& tables, SceneProblem& problem) {
    return ReadObject(PointTable(), data, tables, "a monster point", problem, [&](const PointFields& read) {
        MonsterPoint point{.at = read.at, .yaw = read.yaw, .spawn = read.spawn, .respawnSeconds = {}};
        if (read.respawn) point.respawnSeconds = read.respawn->seconds;
        // With what comes, not only its place in the table: two ends whose entries of one id differ differ in the scene.
        const MonsterSpawn& spawn = tables.monsterSpawns[point.spawn];
        K::Hasher h;
        HashValue(h, std::string("gyo.object_fps_pvp.monster_point/2"));
        HashValue(h, point);
        HashValue(h, spawn.id);
        HashValue(h, spawn.character);
        HashValue(h, static_cast<std::uint8_t>(spawn.loot ? 1 : 0));
        if (spawn.loot) {
            // The table by its id: what is in it is in the rules' digest.
            HashValue(h, tables.loot[spawn.loot->table].id);
            HashValue(h, static_cast<std::uint8_t>(spawn.loot->to));
            HashValue(h, static_cast<std::uint8_t>(spawn.loot->seconds ? 1 : 0));
            if (spawn.loot->seconds) HashValue(h, *spawn.loot->seconds);
        }
        // (What it does of its own and its route are in no digest: MonsterHabits.)
        const MonsterHabits habits{read.behaviours, read.route};
        const auto put = [point, habits](K::World& world, const K::EntityId entity) {
            world.Insert(entity, point);
            world.Insert(entity, habits);
            world.Insert(entity, MonsterSlot{});
        };
        const character::CharacterDefinition& kind = ComesTo(read, tables);
        const bool onScreen = kind.healthBar == character::HealthBar::Screen;
        SceneData scene{.digest = Digest64(h), .put = put, .read = PointAt{point.at, point.spawn, habits, onScreen ? spawn.id : std::string()}};
        // (Of a kind that never moves: PlaceSolids.)
        if (const auto* const solid = character::SolidShape(kind)) scene.solid = SolidBox({{point.at, point.yaw}}, solid->offset, P::Cuboid{solid->half});
        return scene;
    });
}

} // namespace

std::vector<PatrolOf> PatrolsOf(const SceneContent& scene) {
    std::vector<PatrolOf> all;
    for (const SceneObject& object : scene.objects) {
        const auto* point = object.kind == kMonstersKind ? std::any_cast<PointAt>(&object.data.read) : nullptr;
        if (point != nullptr) all.push_back({object.id, point->at, point->spawn, point->habits});
    }
    return all;
}

// The point itself is not seen in the game; the editor draws the space a monster takes.
Placeable PlaceableMonster() {
    return {.label = {"モンスター", "Monster"},
            .icon = "monster",
            .firstId = 701,
            .at = "at",
            .yaw = "yaw",
            .box = {.size = std::array<double, 3>{1.0, 1.5, 1.0}, .pivot = {0.5, 0.0, 0.5}, .color = std::array<double, 3>{0.75, 0.25, 0.3}},
            .fields = PointTable().Notes(),
            .route = PlaceableRoute{.points = "route.points", .loop = "route.at_end", .loopValue = "loop", .on = std::string(kPatrol),
                                    .radius = "spawn.brain.wander.radius_metres"}};
}

SceneKind MonstersKind() {
    SceneKind kind;
    kind.name = kMonstersKind;
    kind.build = [](O::WorldSetup&) {};
    kind.readScene = &ReadMonsterPoint;
    kind.link = &LinkMonsterPoints;
    return kind;
}

void RegisterMonsters(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    A::AuthorityEntry authority(setup);
    const bool networked = Networked(setup);
    r.Component<MonsterPoint>({.name = "MonsterPoint"});
    r.Component<Area>({.name = "Area"});
    authority.Component<MonsterBody>("MonsterBody", {.rollback = A::RollbackChoice::NoRollback});
    authority.Component<MonsterHealth>("MonsterHealth", {.rollback = A::RollbackChoice::NoRollback});
    authority.Component<MonsterSlot>("MonsterSlot", {.rollback = A::RollbackChoice::NoRollback});
    if (networked) {
        N::NetEntry net(setup);
        net.Replicate<MonsterBody>("MonsterBody", MonsterBodyCodec());
        net.Replicate<MonsterHealth>("MonsterHealth", MonsterHealthCodec());
    }
    // Writers of decision data that does not roll back: never resimulated (as MoveItems, RegisterGroundItems).
    const std::string update(O::DefaultSchedules::update);
    K::SystemOptions spawn = FixedSystem(std::string(SpawnMonstersSystem::kName), update, {}, networked);
    RB::RollbackEntry(setup).SkipDuringResimulation(spawn);
    r.AddSystem<&SpawnMonsters>(std::move(spawn));
    K::SystemOptions remove = FixedSystem(std::string(RemoveMonstersSystem::kName), update, {}, networked);
    RB::RollbackEntry(setup).SkipDuringResimulation(remove);
    r.AddSystem<&RemoveMonsters>(std::move(remove));
    r.AddSystem<&PlaceSolids>(FixedSystem("PlaceSolids", std::string(O::DefaultSchedules::first)));
}

} // namespace object_fps_pvp::world
