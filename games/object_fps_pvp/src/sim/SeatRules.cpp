#include "object_fps_pvp/sim/SeatRules.hpp"

#include "data/JsonFields.hpp"

#include <cmath>
#include <stdexcept>

namespace object_fps_pvp::sim {

std::optional<SeatRules> ParseSeatRules(const std::string_view text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the seat rules");
        if (data::Integer(data::Member(json, "version"), "version") != 1) throw std::runtime_error("unsupported version");
        data::OnlyMembers(json, {"version", "hold_seconds"}, "the seat rules");
        SeatRules rules;
        if (data::HasMember(json, "hold_seconds")) {
            const double seconds = data::Number(data::Member(json, "hold_seconds"), "hold_seconds");
            if (!std::isfinite(seconds) || seconds < 0) throw std::runtime_error("hold_seconds is not a finite number of 0 or more");
            rules.holdSeconds = seconds;
        }
        return rules;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

} // namespace object_fps_pvp::sim
