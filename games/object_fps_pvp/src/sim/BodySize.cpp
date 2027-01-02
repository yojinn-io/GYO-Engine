#include "object_fps_pvp/sim/BodySize.hpp"

#include "data/JsonFields.hpp"

#include <cmath>
#include <stdexcept>

namespace object_fps_pvp::sim {

std::optional<BodySize> ParseBodySize(const std::string_view characterText, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(characterText);
        const auto character = data::AsObject(document.Root(), "the character");
        BodySize body;
        const auto json = data::AsObject(data::Member(character, "body"), "body");
        data::OnlyMembers(json, {"height", "radius", "eye_height", "crouch_height", "crouch_eye_height", "crouch_walk_eye_height"}, "body");
        const auto size = [&json](const std::string_view member) { return data::Positive(data::Member(json, member), member); };
        body.height = size("height");
        body.radius = size("radius");
        body.eyeHeight = size("eye_height");
        // Written together or not at all: a body that does not crouch is as tall crouched.
        const bool walksCrouched = data::HasMember(json, "crouch_walk_eye_height");
        const bool crouches = data::HasMember(json, "crouch_height") || data::HasMember(json, "crouch_eye_height") || walksCrouched;
        body.crouchHeight = crouches ? size("crouch_height") : body.height;
        body.crouchEyeHeight = crouches ? size("crouch_eye_height") : body.eyeHeight;
        body.crouchWalkEyeHeight = walksCrouched ? size("crouch_walk_eye_height") : body.crouchEyeHeight;
        if (body.eyeHeight > body.height || body.crouchEyeHeight > body.crouchHeight) throw std::runtime_error("an eye is above the top of its body");
        // Not held to the crouched body's top: that one is what it collides with, and stays as low while it walks.
        if (walksCrouched && (body.crouchWalkEyeHeight < body.crouchEyeHeight || body.crouchWalkEyeHeight > body.eyeHeight)) {
            throw std::runtime_error("the crouched walk's eye is not between the crouched one and the standing one");
        }
        if (crouches && !(body.crouchHeight < body.height)) throw std::runtime_error("the crouched body is not shorter than the standing one");
        if (body.crouchHeight < 2 * body.radius) throw std::runtime_error("a body is shorter than its two caps");
        return body;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

} // namespace object_fps_pvp::sim
