#include "object_fps_pvp/present/RoundTexts.hpp"

namespace object_fps_pvp::present {

std::string ClockText(const std::chrono::nanoseconds left) {
    const auto seconds = std::chrono::ceil<std::chrono::seconds>(left);
    const auto minutes = std::chrono::floor<std::chrono::minutes>(seconds);
    const std::string rest = std::to_string((seconds - minutes).count());
    return std::to_string(minutes.count()) + ":" + (rest.size() < 2 ? "0" : "") + rest;
}

std::string TimeLeftText(const std::chrono::nanoseconds left) { return "残り " + ClockText(left); }

std::string PlayedText(const std::uint32_t seconds) {
    const auto digits = [](const std::uint32_t value) { return (value < 10 ? "0" : "") + std::to_string(value); };
    return digits(seconds / 60) + ":" + digits(seconds % 60);
}

} // namespace object_fps_pvp::present
