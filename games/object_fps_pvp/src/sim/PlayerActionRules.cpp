#include "object_fps_pvp/sim/PlayerActionRules.hpp"

#include "data/JsonFields.hpp"

#include <stdexcept>

namespace object_fps_pvp::sim {

std::optional<PlayerActionRules> ParsePlayerActionRules(const std::string_view text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the player action rules");
        if (data::Integer(data::Member(json, "version"), "version") != 2) throw std::runtime_error("unsupported version");
        data::OnlyMembers(json, {"version", "drop_and_take_items", "fire_guns", "use_items"}, "the player action rules");
        PlayerActionRules rules;
        rules.dropAndTakeItems = data::Boolean(data::Member(json, "drop_and_take_items"), "drop_and_take_items");
        rules.fireGuns = data::Boolean(data::Member(json, "fire_guns"), "fire_guns");
        rules.useItems = data::Boolean(data::Member(json, "use_items"), "use_items");
        return rules;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

} // namespace object_fps_pvp::sim
