#pragma once

#include "engine/math/linear/Vec3.hpp"

#include <string>

namespace object_fps_pvp::data {

// A sound at a place of a map (a radio, a fire, a drip): over and over, louder the nearer one stands.
struct PlacedSound final {
    GYO::Engine::Math::Vec3 at{};
    std::string clip;     // an asset id of type sound
    float volume = 0.0F;  // 0 to 4
    // As loud as it is up to here, and not heard from there on, in metres.
    float fullWithin = 0.0F;
    float heardWithin = 0.0F;
};

} // namespace object_fps_pvp::data
