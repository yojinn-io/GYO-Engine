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
        if (data::Integer(data::Member(json, "version"), "version") != 2) throw std::runtime_error("unsupported version");
        const auto characters = data::Member(json, "characters").AsArray();
        if (!characters) throw std::runtime_error("characters is not an array");
        if (characters->Size() == 0 || characters->Size() > kMaxCharacterKinds) {
            throw std::runtime_error("characters does not have 1 to " + std::to_string(kMaxCharacterKinds) + " files");
        }
        CharacterList list;
        for (const auto item : characters.value()) {
            std::string file = data::ContentPath(item, "a character file");
            if (std::find(list.files.begin(), list.files.end(), file) != list.files.end()) {
                throw std::runtime_error("characters has '" + file + "' twice");
            }
            list.files.push_back(std::move(file));
        }
        list.player = data::String(data::Member(json, "player"), "player");
        if (list.player.empty()) throw std::runtime_error("player is empty");
        return list;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

} // namespace object_fps_pvp::sim
