#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace object_fps_pvp::sim {

// A character's body (its character.json's body): the standing and the crouched
// capsule's height, its radius, and the eye's height in each stance. The one source of the body for collision, shots,
// the camera and the character's scale. Crouched, the eye is higher walking than still, as the pose's head is; the capsule
// is not, so that eye may be above it.
struct BodySize final {
    float height = 1.8F;
    float radius = 0.25F;
    float eyeHeight = 1.6F;
    float crouchHeight = 1.2F;
    float crouchEyeHeight = 1.0F;
    float crouchWalkEyeHeight = 1.0F;
    friend bool operator==(const BodySize&, const BodySize&) = default;
};

// Reads the body of a character file (its "body" member): height, radius and eye_height, and crouch_height with
// crouch_eye_height for a body that crouches (neither: it stands as tall crouched), whose crouch_walk_eye_height may be left
// out (it walks with its eye where it is still). nullopt with error when the file does not parse, body or a member of it is
// missing, a member is not a finite positive number, an eye is above the top of its body, the crouched walk's eye is lower
// than the crouched one or higher than the standing one, the crouched body is not shorter than the standing one, or a body
// is shorter than its two caps (2 x radius).
[[nodiscard]] std::optional<BodySize> ParseBodySize(std::string_view characterText, std::string& error);

[[nodiscard]] constexpr float BodyHeight(const BodySize& body, const bool crouched) noexcept {
    return crouched ? body.crouchHeight : body.height;
}
// walking: from 0, still, to 1, walking (world::PlayerBody::walking). Only a crouched eye goes by it.
[[nodiscard]] constexpr float EyeHeight(const BodySize& body, const bool crouched, const float walking = 0.0F) noexcept {
    return crouched ? body.crouchEyeHeight + (body.crouchWalkEyeHeight - body.crouchEyeHeight) * walking : body.eyeHeight;
}

} // namespace object_fps_pvp::sim
