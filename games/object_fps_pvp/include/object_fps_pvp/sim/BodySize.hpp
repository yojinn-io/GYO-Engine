#pragma once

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

[[nodiscard]] constexpr float BodyHeight(const BodySize& body, const bool crouched) noexcept {
    return crouched ? body.crouchHeight : body.height;
}
// walking: from 0, still, to 1, walking (world::PlayerBody::walking). Only a crouched eye goes by it.
[[nodiscard]] constexpr float EyeHeight(const BodySize& body, const bool crouched, const float walking = 0.0F) noexcept {
    return crouched ? body.crouchEyeHeight + (body.crouchWalkEyeHeight - body.crouchEyeHeight) * walking : body.eyeHeight;
}

} // namespace object_fps_pvp::sim
