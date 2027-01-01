#pragma once

#include <string>

namespace object_fps_pvp::data {

// What a place sounds like all the time it is played (wind, the hum of machines): one sound, over and over, as loud wherever
// one stands in it.
struct Ambience final {
    std::string clip;     // an asset id of type sound
    float volume = 0.0F;  // 0 to 4
    friend bool operator==(const Ambience&, const Ambience&) = default;
};

} // namespace object_fps_pvp::data
