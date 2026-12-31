#pragma once

// Where the own player hears from: what sounds somewhere in the map, and what the place it is in sounds like, go by it.

#include "engine/math/linear/Vec3.hpp"

#include <optional>
#include <string_view>

namespace object_fps_pvp::client {

// A Resource of the game's World. Once the player is out of the World it goes on hearing where it last was, turned by the
// Client's own view as the cameras are.
struct OwnEar final {
    static constexpr bool kInSummary = false;
    std::optional<GYO::Engine::Math::Vec3> at;  // none: there was no player yet
    float yaw = 0.0F;
};
struct FollowOwnEarSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.FollowOwnEar";
};

} // namespace object_fps_pvp::client
