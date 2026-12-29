#pragma once

#include <chrono>
#include <cstdint>
#include <string>

namespace object_fps_pvp::present {

// What the interface says of a round's time.

// The time left before the leg's limit: minutes and seconds, a part of a second counted as one ("14:59"); as the pause
// says it ("残り 14:59").
[[nodiscard]] std::string ClockText(std::chrono::nanoseconds left);
[[nodiscard]] std::string TimeLeftText(std::chrono::nanoseconds left);

// How long a round was played: two digits of minutes and of seconds ("02:16"; an hour is 60 minutes).
[[nodiscard]] std::string PlayedText(std::uint32_t seconds);

} // namespace object_fps_pvp::present
