#include "object_fps_pvp/sim/SearchRules.hpp"

#include "data/JsonFields.hpp"

#include <cmath>
#include <cstdint>
#include <stdexcept>

namespace object_fps_pvp::sim {

std::optional<SearchRules> ParseSearchRules(const std::string_view text, std::string& error) {
    constexpr std::string_view what = "the search rules";
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), what);
        if (data::Integer(data::Member(json, "version"), "version") != 1) throw std::runtime_error("unsupported version");
        data::OnlyMembers(json, {"version", "seconds", "order"}, what);
        SearchRules rules;
        rules.seconds = data::Number(data::Member(json, "seconds"), "seconds");
        if (!std::isfinite(rules.seconds) || !(rules.seconds > 0)) throw std::runtime_error("seconds is not a finite positive number");
        const std::string order = data::String(data::Member(json, "order"), "order");
        if (order != "slots") throw std::runtime_error("order: '" + order + "' is no order the game knows");
        rules.order = SearchOrder::Slots;
        return rules;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

} // namespace object_fps_pvp::sim
