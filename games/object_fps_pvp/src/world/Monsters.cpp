#include "object_fps_pvp/world/Monsters.hpp"

#include "object_fps_pvp/sim/CombatRules.hpp"
#include "object_fps_pvp/world/ContentHash.hpp"
#include "object_fps_pvp/world/FinalStats.hpp"
#include "object_fps_pvp/world/GameSystems.hpp"
#include "object_fps_pvp/world/MonsterLoot.hpp"
#include "object_fps_pvp/world/MonsterMind.hpp"
#include "object_fps_pvp/world/MonsterRoute.hpp"
#include "object_fps_pvp/world/MonsterStrike.hpp"
#include "world/ContentReading.hpp"
#include "world/SceneFields.hpp"
#include "world/Placeables.hpp"
#include "world/Respawn.hpp"

#include "engine/authority/Registrations.hpp"
#include "engine/base/Assert.hpp"
#include "engine/math/scalar/Angle.hpp"
#include "engine/net/NetModule.hpp"
#include "engine/net/Replication.hpp"
#include "engine/rollback/Registrations.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace object_fps_pvp::world {

namespace A = GYO::Engine::Authority;
namespace Base = GYO::Engine::Base;
namespace N = GYO::Engine::Net;
namespace RB = GYO::Engine::Rollback;
namespace WT = GYO::Engine::WorldTime;

void HashValue(K::Hasher& h, const MonsterBody& v) {
    for (const float value : {v.feet.x, v.feet.y, v.feet.z, v.yaw}) HashValue(h, value);
}

void HashValue(K::Hasher& h, const MonsterHealth& v) {
    HashValue(h, v.hp);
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

// No tick: a point that brings out no more.
constexpr std::uint64_t kNever = std::numeric_limits<std::uint64_t>::max();

N::Codec<MonsterBody> MonsterBodyCodec() {
    return {[](N::NetWriter& w, const MonsterBody& v) {
                w.Value(v.feet.x);
                w.Value(v.feet.y);
                w.Value(v.feet.z);
                w.Value(v.yaw);
            },
            [](N::NetReader& r, MonsterBody& v) { return r.Value(v.feet.x) && r.Value(v.feet.y) && r.Value(v.feet.z) && r.Value(v.yaw); }, 1};
}

N::Codec<MonsterHealth> MonsterHealthCodec() {
    return {[](N::NetWriter& w, const MonsterHealth& v) {
                w.Value(v.hp);
                w.Value(v.deathTick);
                w.Value(v.killer);
            },
            [](N::NetReader& r, MonsterHealth& v) { return r.Value(v.hp) && r.Value(v.deathTick) && r.Value(v.killer); }, 1};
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
K::SystemResult SpawnMonsters(K::Query<K::Read<MonsterPoint>, K::Write<MonsterSlot>> points, K::Query<K::Read<MonsterHealth>> monsters,
                              K::Res<GameRules> rules, K::Res<WT::Tick> tick, K::Res<WT::ActiveTime> time,
                              K::Spawn<K::Bundle<CharacterKindId, MonsterBody, MonsterHealth>> spawn,
                              K::CommandsFor<K::Inserts<PartHealth, MonsterBrain, MonsterIntent, MonsterFooting, MonsterRoute, MonsterAct, MonsterMood, MonsterDrop>,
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
                commands.Insert(*monster, MonsterBrain{.brain = *brain, .home = point.at, .homeYaw = yaw,
                                                       .attackReady = std::vector<std::uint64_t>(KindOf(*rules, kind).attacks.size(), 0)});
                commands.Insert(*monster, MonsterIntent{});
                commands.Insert(*monster, MonsterFooting{.progressAt = point.at, .progressTick = tick->value});
                commands.Insert(*monster, MonsterRoute{});
                commands.Insert(*monster, MonsterAct{});
                commands.Insert(*monster, MonsterMood{});
            }
            if (comes.loot) commands.Insert(*monster, MonsterDrop{.spawn = point.spawn, .point = id, .turn = slot.turns});
            slot.monster = *monster;
            ++slot.turns;
        }
        if (!(slot == was)) *points.GetMut<MonsterSlot>(id) = slot;
    }
    return {};
}

// A point's data. spawn: an entry of the spawn table (its place in the content's). respawn: from a death.
struct PointFields final {
    Math::Vec3 at{};
    float yaw = 0.0F;
    std::uint32_t spawn = 0;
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

const FieldTable<PointFields>& PointTable() {
    static const FieldTable<PointFields> table = FieldTable<PointFields>()
                                                     .Position("at", &PointFields::at, {"位置", "Position"})
                                                     .Angle("yaw", &PointFields::yaw, {"向き", "Direction"}, {.initial = 0.0})
                                                     .Reference("spawn", &PointFields::spawn, {"モンスターの種類", "Monster"}, MonsterSpawnList(), &ReadSpawn)
                                                     .Group("respawn", &PointFields::respawn, {"再出現", "Respawn"}, RespawnTable())
                                                     .Rule("respawn",
                                                           {"このモンスターのドロップには消えるまでの時間がないので、再出現できません",
                                                            "This monster's loot has no time to go, so it cannot come again"},
                                                           &LootThatStays);
    return table;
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
        return SceneData{Digest64(h), [point](K::World& world, const K::EntityId entity) {
                             world.Insert(entity, point);
                             world.Insert(entity, MonsterSlot{});
                         }};
    });
}

} // namespace

// The point itself is not seen in the game; the editor draws the space a monster takes.
Placeable PlaceableMonster() {
    return {.label = {"モンスター", "Monster"},
            .icon = "monster",
            .firstId = 701,
            .at = "at",
            .yaw = "yaw",
            .box = {.size = std::array<double, 3>{1.0, 1.5, 1.0}, .pivot = {0.5, 0.0, 0.5}, .color = std::array<double, 3>{0.75, 0.25, 0.3}},
            .fields = PointTable().Notes()};
}

SceneKind MonstersKind() {
    SceneKind kind;
    kind.name = kMonstersKind;
    kind.build = [](O::WorldSetup&) {};
    kind.readScene = &ReadMonsterPoint;
    return kind;
}

void RegisterMonsters(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    A::AuthorityEntry authority(setup);
    const bool networked = Networked(setup);
    r.Component<MonsterPoint>({.name = "MonsterPoint"});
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
}

} // namespace object_fps_pvp::world
