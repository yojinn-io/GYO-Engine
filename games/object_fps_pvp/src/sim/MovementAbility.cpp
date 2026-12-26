#include "object_fps_pvp/sim/MovementAbility.hpp"

#include "data/JsonFields.hpp"

#include <stdexcept>

namespace object_fps_pvp::sim {

std::optional<MovementAbility> ParseMovementAbility(const std::string_view characterText, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(characterText);
        const auto character = data::AsObject(document.Root(), "the character");
        MovementAbility ability;
        const auto json = data::AsObject(data::Member(character, "movement"), "movement");
        data::OnlyMembers(json, {"mode", "movement_speed", "crouch_speed_scale", "jump_speed", "sprint_speed_scale"}, "movement");
        if (const std::string mode = data::String(data::Member(json, "mode"), "mode"); mode != "walk") {
            throw std::runtime_error("movement has no mode '" + mode + "'");
        }
        ability.movementSpeed = data::PositiveOr(json, "movement_speed", ability.movementSpeed);
        ability.crouchSpeedScale = data::PositiveOr(json, "crouch_speed_scale", ability.crouchSpeedScale);
        ability.jumpSpeed = data::PositiveOr(json, "jump_speed", ability.jumpSpeed);
        ability.sprintSpeedScale = data::PositiveOr(json, "sprint_speed_scale", ability.sprintSpeedScale);
        if (ability.crouchSpeedScale > 1) throw std::runtime_error("crouch_speed_scale is above 1");
        if (ability.sprintSpeedScale > 3) throw std::runtime_error("sprint_speed_scale is above 3");
        return ability;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

} // namespace object_fps_pvp::sim
