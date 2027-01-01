#pragma once

// An attack of a character's file as it is written (its "attacks"), and what is made of it (sim::MeleeAttack).

#include "object_fps_pvp/sim/BodyParts.hpp"
#include "object_fps_pvp/sim/MeleeAttack.hpp"

#include "data/FieldTable.hpp"
#include "sim/CueFields.hpp"
#include "sim/GivesField.hpp"

#include "engine/math/linear/Vec3.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace object_fps_pvp::sim {

struct MoveFields final {
    std::string part;
    // From 1.
    std::uint32_t landing = 1;
    GYO::Engine::Math::Vec3 offset{};
    float aboveMetres = 0.0F;
    double dropSeconds = 0.0;
    double returnSeconds = 0.0;
};
// What a circle and a box both say.
struct LandingFields final {
    float heightMetres = 0.0F;
    std::optional<float> facingDegrees;
    std::optional<AttackAim> aim;
    std::optional<std::uint32_t> landings;
    std::optional<std::vector<MoveFields>> moves;
};
struct ArcFields final {
    float degrees = 0.0F;
};
struct CircleFields final {
    float radiusMetres = 0.0F;
    LandingFields landing;
};
struct BoxFields final {
    float widthMetres = 0.0F;
    LandingFields landing;
};
struct ExposureFields final {
    std::string part;
    double seconds = 0.0;
};
struct AttackFields final {
    std::string name;
    std::uint32_t damage = 0;
    float reachMetres = 0.0F;
    double windupSeconds = 0.0;
    double recoverySeconds = 0.0;
    double cooldownSeconds = 0.0;
    std::optional<ExposureFields> exposes;
    GivesList gives;
    // As it begins, as it strikes, and as the part it exposes is covered again.
    std::optional<CueFields> begins, strikes, covers;
    // A bolt is written as it is kept.
    std::variant<ArcFields, CircleFields, BoxFields, BoltThrow> shape;
};

[[nodiscard]] data::FieldTable<AttackFields, data::NoTables> AttackTable();

// The attacks of a character of these parts. Throws data::FieldRefused of a part that is none of them, of a move longer
// than the time of the attack it is in, and of a bolt whose way is not chosen after it begins or that exposes a part.
[[nodiscard]] std::vector<MeleeAttack> MeleeAttacksOf(const std::vector<AttackFields>& read, const BodyParts& parts);

} // namespace object_fps_pvp::sim
