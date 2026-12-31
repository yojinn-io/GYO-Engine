#include "object_fps_pvp/sim/Moods.hpp"

#include "data/JsonFields.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace object_fps_pvp::sim {

std::uint8_t MoodNumber(const std::vector<std::string>& moods, const std::string_view name) noexcept {
    const auto found = std::ranges::find(moods, name);
    return found == moods.end() ? std::uint8_t{0} : static_cast<std::uint8_t>(found - moods.begin() + 1);
}

std::string_view MoodName(const std::vector<std::string>& moods, const std::uint8_t number) noexcept {
    return number == 0 || number > moods.size() ? std::string_view{} : std::string_view{moods[number - 1U]};
}

std::optional<std::vector<std::string>> ParseMoods(const std::string_view characterText, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(characterText);
        const auto character = data::AsObject(document.Root(), "the character");
        std::vector<std::string> moods;
        if (!data::HasMember(character, "moods")) return moods;
        const auto list = data::Member(character, "moods").AsArray();
        if (!list) throw std::runtime_error("moods is not an array");
        if (list.value().Size() == 0 || list.value().Size() > kMaxMoods) {
            throw std::runtime_error("moods does not have 1 to " + std::to_string(kMaxMoods) + " names");
        }
        for (const auto item : list.value()) {
            std::string name = data::String(item, "a mood");
            if (name.empty()) throw std::runtime_error("a mood's name is empty");
            if (MoodNumber(moods, name) != 0) throw std::runtime_error("moods has '" + name + "' twice");
            moods.push_back(std::move(name));
        }
        return moods;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

} // namespace object_fps_pvp::sim
