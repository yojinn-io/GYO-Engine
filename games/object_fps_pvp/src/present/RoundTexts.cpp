#include "object_fps_pvp/present/RoundTexts.hpp"

namespace object_fps_pvp::present {

std::string TimeLeftText(const std::chrono::nanoseconds left) {
    const auto seconds = std::chrono::ceil<std::chrono::seconds>(left);
    const auto minutes = std::chrono::floor<std::chrono::minutes>(seconds);
    const std::string rest = std::to_string((seconds - minutes).count());
    return "残り " + std::to_string(minutes.count()) + ":" + (rest.size() < 2 ? "0" : "") + rest;
}

std::string PlayedText(const std::uint32_t seconds) {
    const auto digits = [](const std::uint32_t value) { return (value < 10 ? "0" : "") + std::to_string(value); };
    return digits(seconds / 60) + ":" + digits(seconds % 60);
}

std::string DeadText(const sim::DeathRules& rules) {
    return rules.after == sim::AfterDeath::Respawn ? "倒されました。まもなく復活します" : "倒されました。この出撃は終わりです";
}

} // namespace object_fps_pvp::present
