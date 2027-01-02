#include "object_fps_pvp/world/Targets.hpp"

#include "object_fps_pvp/sim/CombatRules.hpp"

#include "world/SceneFields.hpp"
#include "world/Placeables.hpp"
#include "world/Wielding.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/ContentHash.hpp"
#include "object_fps_pvp/world/GameSystems.hpp"

#include "engine/authority/Registrations.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/net/NetModule.hpp"
#include "engine/net/Replication.hpp"
#include "engine/physics_3d/Collider.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>

namespace object_fps_pvp::world {

namespace A = GYO::Engine::Authority;
namespace Json = GYO::Engine::Json;
namespace Math = GYO::Engine::Math;
namespace N = GYO::Engine::Net;
namespace P = GYO::Engine::Physics3d;
namespace T = GYO::Engine::Transform;
namespace WT = GYO::Engine::WorldTime;

void HashValue(K::Hasher& h, const TargetState& v) {
    HashValue(h, v.hp);
    HashValue(h, v.brokenTick);
}

void HashValue(K::Hasher& h, const TargetShape& v) {
    for (const float value : {v.at.x, v.at.y, v.at.z, v.yaw, v.size.x, v.size.y, v.size.z}) HashValue(h, value);
    HashValue(h, v.health);
    HashValue(h, v.resetSeconds);
}

P::Cuboid TargetBox(const TargetShape& shape) { return P::Cuboid{shape.size * 0.5F}; }

namespace {

// The box's middle, from the place it stands on.
Math::Vec3 Middle(const TargetShape& shape) { return {0.0F, 0.5F * shape.size.y, 0.0F}; }

} // namespace

T::Transform TargetPose(const TargetShape& shape) {
    T::Transform pose;
    pose.translation = shape.at + Middle(shape);
    // A turn about +Y by the yaw takes +Z to the facing (sim::ViewDirection), as a door's.
    pose.rotation = Math::MakeQuaternionFromAxisAngle(Math::Vec3{0.0F, 1.0F, 0.0F}, shape.yaw);
    return pose;
}

namespace {

struct DamageTargetsSystem final {
    static constexpr std::string_view kName = "DamageTargets";
};

N::Codec<TargetState> TargetStateCodec() {
    return {[](N::NetWriter& w, const TargetState& v) {
                w.Value(v.hp);
                w.Value(v.brokenTick);
            },
            [](N::NetReader& r, TargetState& v) { return r.Value(v.hp) && r.Value(v.brokenTick); }, 1};
}

// The authority, FixedUpdate/PostUpdate after JudgeShots: each shot of this step (by its shooter's ascending id) that
// named a target (a World hit: a player hit names a player, who has no TargetState) takes the damage of the weapon it
// was fired with (sim::ShotDamage without parts: a target has none) from what it has left (a broken one has nothing
// left: it takes none). Two shots at one target in one step take twice.
K::SystemResult DamageTargets(K::Query<K::Read<ShotRecord>> shots, K::Query<K::Write<TargetState>> targets, ActiveQuery active,
                              HeldQuery held, ItemQuery items, K::Res<GameRules> rules, K::Res<WT::Tick> tick) {
    for (const K::EntityId shooter : shots.Entities()) {
        const ShotRecord& shot = *shots.Get<ShotRecord>(shooter);
        if (shot.tick != tick->value || !targets.Contains(shot.target)) continue;
        const std::optional<Wielded> weapon = WieldedBy(*rules, active, held, items, shooter);
        if (!weapon) continue;
        auto state = targets.GetMut<TargetState>(shot.target);
        const std::uint32_t damage = sim::ShotDamage(weapon->rules, state.Read().hp);
        if (damage != 0) state->hp -= damage;
    }
    return {};
}

// The authority, FixedUpdate/PostUpdate after DamageTargets: a target with nothing left breaks at this step; a broken
// one is whole again once its reset time has passed. A shot answers for a whole target only: broken, it is not
// Shootable (its collider stays: it still stops shots and bodies, and the shot names nothing); whole, it is again.
K::SystemResult ResetTargets(K::Query<K::Write<TargetState>, K::Read<TargetShape>> targets, K::Query<K::Read<Shootable>> shootable,
                             K::CommandsFor<K::Inserts<Shootable>, K::Removes<Shootable>> commands, K::Res<WT::Tick> tick,
                             K::Res<WT::ActiveTime> time) {
    const std::uint64_t now = tick->value;
    const std::uint64_t step = static_cast<std::uint64_t>(time->delta);
    targets.ForEach([&](const K::EntityId id, K::Mut<TargetState> state, const TargetShape& shape) {
        const TargetState& was = state.Read();
        if (was.brokenTick == 0) {
            if (was.hp == 0) state->brokenTick = now;
        } else if (now >= was.brokenTick + sim::TicksFor(shape.resetSeconds, step)) {
            state.Get() = TargetState{shape.health, 0};
        }
        const bool whole = state.Read().brokenTick == 0;
        const bool answers = shootable.Contains(id);
        if (whole && !answers) commands.Insert(id, Shootable{});
        if (!whole && answers) commands.Remove<Shootable>(id);
    });
    return {};
}

// A target's data: its health in points, its name optional.
struct TargetFields final {
    Math::Vec3 at{};
    float yaw = 0.0F;
    Math::Vec3 size{};
    std::int64_t health = 0;
    double resetSeconds = 0.0;
    TargetBar bar = TargetBar::Engaged;
    std::optional<std::string> name;
    Math::Vec3 color{};
};

const FieldTable<TargetFields>& TargetTable() {
    static const FieldTable<TargetFields> table =
        FieldTable<TargetFields>()
            .Position("at", &TargetFields::at, {"位置", "Position"})
            .Angle("yaw", &TargetFields::yaw, {"向き", "Direction"}, {.initial = 0.0, .step = kYawStep})
            .Size("size", &TargetFields::size, {"大きさ", "Size"}, {0.6, 1.8, 0.3})
            .Integer("health", &TargetFields::health, {"体力", "Health"}, 150, {.min = 1.0, .max = kMaxTargetHealthPoints},
                     "is not 1 to " + std::to_string(kMaxTargetHealthPoints) + " points")
            .Number("reset_seconds", &TargetFields::resetSeconds, {"復活までの時間", "Resets after"},
                    {.range = {.min = 0.0}, .initial = 3.0, .unit = "s", .refusal = "is negative"})
            .Choice("overhead", &TargetFields::bar, {"体力バーの表示", "Health bar"},
                    {{"engaged", TargetBar::Engaged, {"撃たれたとき", "When shot"}}, {"always", TargetBar::Always, {"いつも", "Always"}}})
            .Text("name", &TargetFields::name, {"名前", "Name"}, {.maxBytes = kMaxTargetNameBytes})
            .Color("color", &TargetFields::color, {"色", "Color"}, {0.8, 0.2, 0.2});
    return table;
}

SceneData TargetObject(const TargetFields& read) {
    const TargetShape shape{.at = read.at,
                            .yaw = read.yaw,
                            .size = read.size,
                            .health = static_cast<std::uint32_t>(read.health) * 1000U,
                            .resetSeconds = read.resetSeconds,
                            .bar = read.bar,
                            .name = read.name.value_or(""),
                            .color = read.color};
    K::Hasher h;
    HashValue(h, std::string("gyo.object_fps_pvp.target/1"));
    HashValue(h, shape);
    // (Broken, it still stops bodies: ResetTargets.)
    return SceneData{.digest = Digest64(h), .put = [shape](K::World& world, const K::EntityId entity) {
                         world.Insert(entity, TargetState{shape.health, 0});
                         world.Insert(entity, shape);
                         world.Insert(entity, Shootable{});
                         world.Insert(entity, P::Collider{P::Shape{TargetBox(shape)}});
                         world.Insert(entity, TargetPose(shape));
                     }, .solid = SolidBox({{shape.at, shape.yaw}}, Middle(shape), TargetBox(shape))};
}

std::optional<SceneData> ReadTarget(const Json::ObjectView& data, const SceneTables& tables, SceneProblem& problem) {
    return ReadObject(TargetTable(), data, tables, "a target", problem, &TargetObject);
}

} // namespace

Placeable PlaceableTarget() {
    return {.label = {"的", "Target"},
            .icon = "target",
            .firstId = 101,
            .at = "at",
            .yaw = "yaw",
            .box = {.size = "size", .pivot = {0.5, 0.0, 0.5}, .color = "color"},
            .fields = TargetTable().Notes()};
}

SceneKind TargetsKind() {
    SceneKind kind;
    kind.name = kTargetsKind;
    kind.build = [](O::WorldSetup& setup) {
        K::Registrar& r = setup.Registrar();
        r.Component<TargetShape>({.name = "TargetShape"});
        A::AuthorityEntry(setup).Component<TargetState>("TargetState");
        if (Networked(setup)) N::NetEntry(setup).Replicate<TargetState>("TargetState", TargetStateCodec());
        r.AddSystem<&DamageTargets>(FixedSystem(std::string(DamageTargetsSystem::kName), std::string(O::DefaultSchedules::postUpdate), {JudgeShotsSystem{}}, Networked(setup)));
        r.AddSystem<&ResetTargets>(FixedSystem("ResetTargets", std::string(O::DefaultSchedules::postUpdate), {DamageTargetsSystem{}}, Networked(setup)));
    };
    kind.readScene = &ReadTarget;
    return kind;
}

} // namespace object_fps_pvp::world
