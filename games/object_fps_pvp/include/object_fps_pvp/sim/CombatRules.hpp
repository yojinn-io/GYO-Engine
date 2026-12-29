#pragma once

#include "object_fps_pvp/sim/Arena.hpp"
#include "object_fps_pvp/sim/BodyParts.hpp"
#include "object_fps_pvp/sim/WeaponRules.hpp"

#include "engine/math/linear/Vec3.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>

namespace object_fps_pvp::sim {

// Whole points a player sees for milli-points: rounded up, so a living player (hp >= 1) never reads 0.
[[nodiscard]] constexpr std::uint32_t DisplayPoints(const std::uint32_t milliPoints) noexcept {
    return milliPoints / 1000 + (milliPoints % 1000 != 0 ? 1U : 0U);
}

// Damage dealt to a part: amount x the part's permille / 1000, at most `most`.
[[nodiscard]] std::uint32_t ScaledDamage(std::uint32_t amount, const BodyPart& part, std::uint32_t most) noexcept;

// The damage of one hit on a part: the weapon's shotDamage x the part's permille / 1000, at most the weapon's
// maximumShotDamage (both final values: world/FinalStats.hpp). What the target has left is Hurt's. HP and damage are in
// milli-points (100 HP is 100000).
[[nodiscard]] std::uint32_t ShotDamage(const WeaponRules& weapon, const BodyPart& part) noexcept;

// What a character has left where it is struck: its HP, and the struck part's own (0: the part has none).
struct HitPoints final {
    std::uint32_t hp = 0;
    std::uint32_t partHp = 0;
    friend bool operator==(const HitPoints&, const HitPoints&) = default;
};
// What a hurt leaves, and the damage recorded: what the amount took off the HP (what a lethal part's end takes besides
// is not the amount's).
struct Hurting final {
    HitPoints left;
    std::uint32_t damage = 0;
};

// The one place a character loses HP to damage, whatever deals it (a shot, a punch, a fall): amount comes off its HP and
// off the struck part's own, neither below 0; a lethal part whose own HP is gone takes the rest of the HP. part:
// nullptr when the damage meets no part (a fall).
[[nodiscard]] Hurting Hurt(const HitPoints& before, const BodyPart* part, std::uint32_t amount) noexcept;

// The damage of one hit on what has no body parts (a target of the scene): the weapon's shotDamage, at most its
// maximumShotDamage and at most what the target has left.
[[nodiscard]] std::uint32_t ShotDamage(const WeaponRules& weapon, std::uint32_t targetHp) noexcept;

// Steps of stepNanoseconds that cover seconds (durations are seconds; the Match's tick rate is the time Module's, not
// a number here): rounded up, at least 1.
[[nodiscard]] std::uint64_t TicksFor(double seconds, std::uint64_t stepNanoseconds) noexcept;

// The unit direction a view looks at: yaw 0 looks at +Z and turns toward +X; a positive pitch looks down.
[[nodiscard]] GYO::Engine::Math::Vec3 ViewDirection(float yaw, float pitch) noexcept;

// What a shot met first: nothing within range, the world (whatever it is: the core dealt no damage), or a character's
// body, a player's or a monster's (the core dealt the damage).
enum class ShotHitKind : std::uint8_t { Miss = 0, World = 1, Body = 2 };

// A shot's nearest hit on the world: how far, and the entity it met (0: none to name, as the floor or a wall nothing
// is to answer for).
struct WorldHitCandidate final {
    float distance = 0.0F;
    std::uint64_t target = 0;
};

// One body's candidate hit on a shot's ray: how far the ray first meets it, and the part it strikes.
struct BodyHitCandidate final {
    std::uint64_t body = 0;
    float distance = 0.0F;
    HitPart part = HitPart::None;
};

// What the shot met first: target is the character hit, or the world's entity the world candidate named (0: none).
struct ShotOutcome final {
    ShotHitKind kind = ShotHitKind::Miss;
    std::uint64_t target = 0;
    float distance = 0.0F;
    HitPart part = HitPart::None;
};

// The shot's outcome from the nearest world hit (nullopt: none within range) and each body's nearest hit: the
// nearest wins; a world hit at the same distance as a body wins; between bodies at one distance the lowest id.
[[nodiscard]] ShotOutcome ChooseShotOutcome(std::optional<WorldHitCandidate> world, std::span<const BodyHitCandidate> bodies,
                                            float range) noexcept;

// The spawn to (re)appear at: among the spawns where a body can be placed (placeable), the one whose nearest living
// enemy is the farthest (squared distances of the float differences, in double); equal distances keep the content
// order, and with no enemy the first placeable spawn. nullopt when no spawn can be placed (the caller tries again
// on a later step).
[[nodiscard]] std::optional<std::size_t> ChooseSpawn(std::span<const SpawnPoint> spawns,
                                                     std::span<const GYO::Engine::Math::Vec3> enemies,
                                                     const std::function<bool(const SpawnPoint&)>& placeable);

} // namespace object_fps_pvp::sim
