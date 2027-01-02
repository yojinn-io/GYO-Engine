#pragma once

namespace object_fps_pvp::sim {

// A character's body (its character.json's body): the standing and the crouched
// capsule's height, its radius, and the eye's height in each stance. The one source of the body for collision, shots,
// the camera and the character's scale.
struct BodySize final {
    float height = 1.8F;
    float radius = 0.25F;
    float eyeHeight = 1.6F;
    float crouchHeight = 1.2F;
    float crouchEyeHeight = 1.0F;
    friend bool operator==(const BodySize&, const BodySize&) = default;
};

[[nodiscard]] constexpr float BodyHeight(const BodySize& body, const bool crouched) noexcept {
    return crouched ? body.crouchHeight : body.height;
}
[[nodiscard]] constexpr float EyeHeight(const BodySize& body, const bool crouched) noexcept {
    return crouched ? body.crouchEyeHeight : body.eyeHeight;
}

} // namespace object_fps_pvp::sim
