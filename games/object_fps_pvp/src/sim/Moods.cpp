#include "object_fps_pvp/sim/Moods.hpp"

#include <algorithm>

namespace object_fps_pvp::sim {

std::uint8_t MoodNumber(const std::vector<std::string>& moods, const std::string_view name) noexcept {
    const auto found = std::ranges::find(moods, name);
    return found == moods.end() ? std::uint8_t{0} : static_cast<std::uint8_t>(found - moods.begin() + 1);
}

std::string_view MoodName(const std::vector<std::string>& moods, const std::uint8_t number) noexcept {
    return number == 0 || number > moods.size() ? std::string_view{} : std::string_view{moods[number - 1U]};
}

} // namespace object_fps_pvp::sim
