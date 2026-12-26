#pragma once

#include "object_fps_pvp/sim/DeathRules.hpp"

#include <chrono>
#include <cstdint>
#include <string>

namespace object_fps_pvp::present {

// What the HUD says of a round: apart from the System that draws it, as a picture of a text does not tell its words.

// The time left before the leg's limit: minutes and seconds, a part of a second counted as one ("残り 14:59").
[[nodiscard]] std::string TimeLeftText(std::chrono::nanoseconds left);

// How long a round was played: two digits of minutes and of seconds ("02:16"; an hour is 60 minutes).
[[nodiscard]] std::string PlayedText(std::uint32_t seconds);

// What a dead player waits for, by the death rules.
[[nodiscard]] std::string DeadText(const sim::DeathRules& rules);

} // namespace object_fps_pvp::present
