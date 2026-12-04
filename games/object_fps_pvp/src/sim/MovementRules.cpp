#include "object_fps_pvp/sim/MovementRules.hpp"

#include "data/JsonFields.hpp"

#include <stdexcept>

namespace object_fps_pvp::sim {

std::optional<MovementRules> ParseMovementRules(const std::string_view text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the movement rules");
        if (data::Integer(data::Member(json, "version"), "version") != 4) throw std::runtime_error("unsupported version");
        data::OnlyMembers(json, {"version", "gravity", "hold_jump"}, "the movement rules");
        MovementRules rules;
        rules.gravity = data::PositiveOr(json, "gravity", rules.gravity);
        rules.holdJump = data::Boolean(data::Member(json, "hold_jump"), "hold_jump");
        return rules;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

Movement MovementOf(const MovementAbility& ability, const MovementRules& rules) noexcept {
    return Movement{ability.movementSpeed, ability.crouchSpeedScale, ability.jumpSpeed, rules.gravity};
}

float MoveSpeed(const Movement& movement, const bool crouched) noexcept {
    return crouched ? movement.movementSpeed * movement.crouchSpeedScale : movement.movementSpeed;
}

VerticalStep Fall(const float y, const float velocity, const float gravity, const double seconds, const std::optional<float> floor) noexcept {
    VerticalStep step;
    step.y = static_cast<float>(y + velocity * seconds - 0.5 * gravity * seconds * seconds);
    step.velocity = static_cast<float>(velocity - gravity * seconds);
    if (floor && step.y <= *floor) {
        step.y = *floor;
        step.impact = step.velocity < 0 ? -step.velocity : 0.0F;
        step.velocity = 0;
    }
    return step;
}

} // namespace object_fps_pvp::sim
