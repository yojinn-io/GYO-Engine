#include "object_fps_pvp/sim/CharacterList.hpp"

#include "data/JsonFields.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace object_fps_pvp::sim {

std::optional<CharacterList> ParseCharacterList(const std::string_view text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the character list");
        data::OnlyMembers(json, {"version", "player", "characters"}, "the character list");
        if (data::Integer(data::Member(json, "version"), "version") != 1) throw std::runtime_error("unsupported version");
        const auto characters = data::Member(json, "characters").AsArray();
        if (!characters) throw std::runtime_error("characters is not an array");
        if (characters->Size() == 0 || characters->Size() > kMaxCharacterKinds) {
            throw std::runtime_error("characters does not have 1 to " + std::to_string(kMaxCharacterKinds) + " names");
        }
        CharacterList list;
        for (const auto item : characters.value()) {
            std::string name = data::PlainFileName(item, "a character");
            if (std::find(list.names.begin(), list.names.end(), name) != list.names.end()) {
                throw std::runtime_error("characters has '" + name + "' twice");
            }
            list.names.push_back(std::move(name));
        }
        const std::string player = data::String(data::Member(json, "player"), "player");
        const auto played = std::find(list.names.begin(), list.names.end(), player);
        if (played == list.names.end()) throw std::runtime_error("player names '" + player + "', none of the characters");
        list.player = static_cast<std::uint8_t>(played - list.names.begin());
        return list;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

} // namespace object_fps_pvp::sim
