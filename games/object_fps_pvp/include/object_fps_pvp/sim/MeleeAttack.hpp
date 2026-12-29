#pragma once

// A blow a character deals with its own body (its character.json's attacks; monster-brain declaration 4.2, 5.5): told by
// its windup, it strikes once, everybody it reaches at that moment, and is followed by its recovery. When it is dealt is
// not said here (a monster's brain does).

#include "object_fps_pvp/sim/BodyParts.hpp"

#include "engine/math/linear/Vec3.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::sim {

struct MeleeAttack final {
    // What a brain names it by.
    std::string name;
    // In milli-points, on a part that takes all of it.
    std::uint32_t damage = 0;
    // From the surface of its body to the surface of another's, over the ground.
    float reachMetres = 0.0F;
    // The whole angle it reaches to its front, over the ground.
    float arcDegrees = 0.0F;
    // From its begin to its strike, from there to its end, and from its begin to when it may begin again.
    double windupSeconds = 0.0;
    double recoverySeconds = 0.0;
    double cooldownSeconds = 0.0;
    friend bool operator==(const MeleeAttack&, const MeleeAttack&) = default;
};

// An attack goes by its place in its kind's list, a byte on the wire.
inline constexpr std::size_t kMaxAttacks = std::numeric_limits<std::uint8_t>::max();

// Reads the attacks of a character file (its "attacks" member: a list of one or more), in the file's order. nullopt with
// error: a member of one missing or unknown, an empty name or one twice, a damage that is not a whole number of
// milli-points, another number that is not finite and positive, an arc above 360, more than kMaxAttacks.
[[nodiscard]] std::optional<std::vector<MeleeAttack>> ParseAttacks(std::string_view characterText, std::string& error);

// The steps after its begin at which it strikes, is over, and may begin again.
struct AttackSteps final {
    std::uint64_t strike = 0;
    std::uint64_t over = 0;
    std::uint64_t ready = 0;
};
[[nodiscard]] AttackSteps StepsOf(const MeleeAttack& attack, std::uint64_t stepNanoseconds) noexcept;

// A body as a blow meets it: upright, from its feet up.
struct UprightBody final {
    GYO::Engine::Math::Vec3 feet{};
    float height = 0.0F;
    float radius = 0.0F;
};

// How far over the ground the surfaces of two bodies are from one another (0: they touch or overlap).
[[nodiscard]] float GapBetween(const UprightBody& a, const UprightBody& b) noexcept;

// Whether a body is where an attack of a striker facing yaw goes: within its arc, and at a height the striker's own body
// is at too. However far it is.
[[nodiscard]] bool Aimed(const MeleeAttack& attack, const UprightBody& striker, float yaw, const UprightBody& struck) noexcept;
// ... and near enough.
[[nodiscard]] bool Reaches(const MeleeAttack& attack, const UprightBody& striker, float yaw, const UprightBody& struck) noexcept;

// The damage of an attack on a part: its damage x the part's permille / 1000. What the struck has left is Hurt's.
[[nodiscard]] std::uint32_t AttackDamage(const MeleeAttack& attack, const BodyPart& part) noexcept;

} // namespace object_fps_pvp::sim
