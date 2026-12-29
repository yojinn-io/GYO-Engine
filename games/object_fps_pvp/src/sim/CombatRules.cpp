#include "object_fps_pvp/sim/CombatRules.hpp"

#include "engine/math/linear/Vec3d.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace object_fps_pvp::sim {

namespace Math = GYO::Engine::Math;

std::uint32_t ScaledDamage(const std::uint32_t amount, const BodyPart& part, const std::uint32_t most) noexcept {
    return static_cast<std::uint32_t>(std::min<std::uint64_t>(std::uint64_t{amount} * part.permille / 1000, most));
}

std::uint32_t ShotDamage(const WeaponRules& weapon, const BodyPart& part) noexcept {
    return ScaledDamage(weapon.shotDamage, part, weapon.maximumShotDamage);
}

Hurting Hurt(const HitPoints& before, const BodyPart* part, const std::uint32_t amount) noexcept {
    Hurting hurt{before, std::min(amount, before.hp)};
    hurt.left.hp -= hurt.damage;
    if (part != nullptr && part->maximumHp) {
        hurt.left.partHp -= std::min(amount, before.partHp);
        if (part->lethal && hurt.left.partHp == 0) hurt.left.hp = 0;
    }
    return hurt;
}

std::uint32_t ShotDamage(const WeaponRules& weapon, const std::uint32_t targetHp) noexcept {
    return std::min({weapon.shotDamage, weapon.maximumShotDamage, targetHp});
}

std::uint64_t TicksFor(const double seconds, const std::uint64_t stepNanoseconds) noexcept {
    if (stepNanoseconds == 0 || !(seconds > 0)) return 1;
    // A relative allowance of 1e-6 keeps a step length cut to whole nanoseconds (1/60 s) from adding a step.
    const double exact = seconds * 1e9 / static_cast<double>(stepNanoseconds);
    const double steps = std::ceil(exact * (1.0 - 1e-6));
    return steps < 1 ? 1 : static_cast<std::uint64_t>(steps);
}

Math::Vec3 ViewDirection(const float yaw, const float pitch) noexcept {
    const float cosinePitch = std::cos(pitch);
    return Math::Normalize(Math::Vec3{std::sin(yaw) * cosinePitch, -std::sin(pitch), std::cos(yaw) * cosinePitch});
}

ShotOutcome ChooseShotOutcome(const std::optional<WorldHitCandidate> world, const std::span<const BodyHitCandidate> bodies,
                              const float range) noexcept {
    ShotOutcome closest{ShotHitKind::Miss, 0, range, HitPart::None};
    if (world && world->distance <= range) closest = {ShotHitKind::World, world->target, world->distance, HitPart::None};
    for (const BodyHitCandidate& candidate : bodies) {
        if (candidate.distance > range) continue;
        const bool nearer = candidate.distance < closest.distance;
        const bool tie = candidate.distance == closest.distance &&
                         (closest.kind == ShotHitKind::Miss ||
                          (closest.kind == ShotHitKind::Body && candidate.body < closest.target));
        if (nearer || tie) closest = {ShotHitKind::Body, candidate.body, candidate.distance, candidate.part};
    }
    return closest;
}

std::optional<std::size_t> ChooseSpawn(const std::span<const SpawnPoint> spawns, const std::span<const Math::Vec3> enemies,
                                       const std::function<bool(const SpawnPoint&)>& placeable) {
    std::optional<std::size_t> selected;
    double best = -1;
    for (std::size_t i = 0; i < spawns.size(); ++i) {
        if (!placeable(spawns[i])) continue;
        double nearest = (std::numeric_limits<double>::max)();
        for (const Math::Vec3& enemy : enemies) {
            nearest = std::min(nearest, Math::LengthSquared(Math::ToVec3d(spawns[i].position - enemy)));
        }
        // Strictly farther: equal distances keep the content order.
        if (!selected || nearest > best) {
            selected = i;
            best = nearest;
        }
    }
    return selected;
}

} // namespace object_fps_pvp::sim
