#include "object_fps_pvp/sim/MeleeAttack.hpp"

#include "data/JsonFields.hpp"
#include "object_fps_pvp/sim/CombatRules.hpp"
#include "object_fps_pvp/sim/GroundDirection.hpp"

#include "engine/math/scalar/Angle.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace object_fps_pvp::sim {

namespace Json = GYO::Engine::Json;
namespace Math = GYO::Engine::Math;

namespace {

MeleeAttack ReadAttack(const Json::Value& value) {
    const auto json = data::AsObject(value, "an attack");
    MeleeAttack attack;
    attack.name = data::String(data::Member(json, "name"), "name");
    if (attack.name.empty()) throw std::runtime_error("an attack's name is empty");
    try {
        data::OnlyMembers(json, {"name", "damage", "reach_metres", "arc_degrees", "windup_seconds", "recovery_seconds", "cooldown_seconds"}, "an attack");
        attack.damage = data::MilliPoints(data::Member(json, "damage"), "damage");
        attack.reachMetres = data::Positive(data::Member(json, "reach_metres"), "reach_metres");
        attack.arcDegrees = data::Positive(data::Member(json, "arc_degrees"), "arc_degrees");
        if (attack.arcDegrees > 360.0F) throw std::runtime_error("arc_degrees is above 360");
        attack.windupSeconds = data::PositiveSeconds(data::Member(json, "windup_seconds"), "windup_seconds");
        attack.recoverySeconds = data::PositiveSeconds(data::Member(json, "recovery_seconds"), "recovery_seconds");
        attack.cooldownSeconds = data::PositiveSeconds(data::Member(json, "cooldown_seconds"), "cooldown_seconds");
    } catch (const std::exception& exception) {
        throw std::runtime_error("attack '" + attack.name + "': " + exception.what());
    }
    return attack;
}

} // namespace

std::optional<std::vector<MeleeAttack>> ParseAttacks(const std::string_view characterText, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(characterText);
        const auto character = data::AsObject(document.Root(), "the character");
        const auto list = data::Member(character, "attacks").AsArray();
        if (!list) throw std::runtime_error("attacks is not an array");
        if (list.value().Size() < 1 || list.value().Size() > kMaxAttacks) {
            throw std::runtime_error("attacks does not have 1 to " + std::to_string(kMaxAttacks) + " attacks");
        }
        std::vector<MeleeAttack> attacks;
        for (const auto item : list.value()) {
            MeleeAttack attack = ReadAttack(item);
            if (std::any_of(attacks.begin(), attacks.end(), [&](const MeleeAttack& before) { return before.name == attack.name; })) {
                throw std::runtime_error("another attack has the name '" + attack.name + "'");
            }
            attacks.push_back(std::move(attack));
        }
        return attacks;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

AttackSteps StepsOf(const MeleeAttack& attack, const std::uint64_t stepNanoseconds) noexcept {
    const std::uint64_t strike = TicksFor(attack.windupSeconds, stepNanoseconds);
    return {strike, strike + TicksFor(attack.recoverySeconds, stepNanoseconds), TicksFor(attack.cooldownSeconds, stepNanoseconds)};
}

float GapBetween(const UprightBody& a, const UprightBody& b) noexcept {
    return std::max(OverGround(a.feet, b.feet) - a.radius - b.radius, 0.0F);
}

bool Aimed(const MeleeAttack& attack, const UprightBody& striker, const float yaw, const UprightBody& struck) noexcept {
    // One standing right under or over it is at any side.
    if (const std::optional<float> to = YawTo(striker.feet, struck.feet)) {
        if (std::abs(Math::WrapRadians(*to - yaw)) > Math::DegreesToRadians(0.5F * attack.arcDegrees)) return false;
    }
    return striker.feet.y < struck.feet.y + struck.height && struck.feet.y < striker.feet.y + striker.height;
}

bool Reaches(const MeleeAttack& attack, const UprightBody& striker, const float yaw, const UprightBody& struck) noexcept {
    return GapBetween(striker, struck) <= attack.reachMetres && Aimed(attack, striker, yaw, struck);
}

std::uint32_t AttackDamage(const MeleeAttack& attack, const BodyPart& part) noexcept {
    return static_cast<std::uint32_t>(std::min<std::uint64_t>(std::uint64_t{attack.damage} * part.permille / 1000, std::numeric_limits<std::uint32_t>::max()));
}

} // namespace object_fps_pvp::sim
