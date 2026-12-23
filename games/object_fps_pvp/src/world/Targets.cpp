#include "object_fps_pvp/world/Targets.hpp"

#include "data/JsonFields.hpp"
#include "object_fps_pvp/sim/CombatRules.hpp"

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

T::Transform TargetPose(const TargetShape& shape) {
    T::Transform pose;
    pose.translation = shape.at + Math::Vec3{0.0F, 0.5F * shape.size.y, 0.0F};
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

std::uint32_t HealthPoints(const Json::Value& value) {
    const std::int64_t points = data::Integer(value, "health");
    if (points < 1 || points > kMaxTargetHealthPoints) throw std::runtime_error("health is not 1 to " + std::to_string(kMaxTargetHealthPoints) + " points");
    return static_cast<std::uint32_t>(points) * 1000U;
}

TargetBar Bar(const Json::Value& value) {
    const std::string bar = data::String(value, "overhead");
    if (bar == "engaged") return TargetBar::Engaged;
    if (bar == "always") return TargetBar::Always;
    throw std::runtime_error("overhead is not 'engaged' or 'always'");
}

// A target's data: at, yaw, size, health, reset_seconds, overhead, optional name, color.
std::optional<SceneData> ReadTarget(const Json::ObjectView& data, const SceneTables&, std::string& error) {
    TargetShape shape;
    try {
        data::OnlyMembers(data, {"at", "yaw", "size", "health", "reset_seconds", "overhead", "name", "color"}, "a target");
        shape.at = data::Vector3(data::Member(data, "at"), "at");
        shape.yaw = data::Finite(data::Member(data, "yaw"), "yaw");
        const Math::Vec3 size = data::Vector3(data::Member(data, "size"), "size");
        if (!(size.x > 0.0F && size.y > 0.0F && size.z > 0.0F)) throw std::runtime_error("size is not three positive numbers");
        shape.size = size;
        shape.health = HealthPoints(data::Member(data, "health"));
        shape.resetSeconds = data::Number(data::Member(data, "reset_seconds"), "reset_seconds");
        if (!std::isfinite(shape.resetSeconds) || shape.resetSeconds < 0) throw std::runtime_error("reset_seconds is negative");
        shape.bar = Bar(data::Member(data, "overhead"));
        if (data::HasMember(data, "name")) {
            shape.name = data::String(data::Member(data, "name"), "name");
            if (shape.name.size() > kMaxTargetNameBytes) throw std::runtime_error("name is longer than " + std::to_string(kMaxTargetNameBytes) + " bytes");
        }
        shape.color = data::Vector3(data::Member(data, "color"), "color");
        for (const float channel : {shape.color.x, shape.color.y, shape.color.z}) {
            if (channel < 0.0F || channel > 1.0F) throw std::runtime_error("a color channel is not 0 to 1");
        }
    } catch (const std::runtime_error& failure) {
        error = failure.what();
        return std::nullopt;
    }
    K::Hasher h;
    HashValue(h, std::string("gyo.object_fps_pvp.target/1"));
    HashValue(h, shape);
    return SceneData{Digest64(h), [shape](K::World& world, const K::EntityId entity) {
                         world.Insert(entity, TargetState{shape.health, 0});
                         world.Insert(entity, shape);
                         world.Insert(entity, Shootable{});
                         world.Insert(entity, P::Collider{P::Shape{TargetBox(shape)}});
                         world.Insert(entity, TargetPose(shape));
                     }};
}

} // namespace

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
