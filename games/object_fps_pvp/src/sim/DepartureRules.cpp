#include "object_fps_pvp/sim/DepartureRules.hpp"

#include "data/JsonFields.hpp"

#include <stdexcept>

namespace object_fps_pvp::sim {

std::optional<DepartureRules> ParseDepartureRules(const std::string_view text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the departure rules");
        if (data::Integer(data::Member(json, "version"), "version") != 1) throw std::runtime_error("unsupported version");
        data::OnlyMembers(json, {"version", "together"}, "the departure rules");
        DepartureRules rules;
        rules.together = data::Boolean(data::Member(json, "together"), "together");
        return rules;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

} // namespace object_fps_pvp::sim
