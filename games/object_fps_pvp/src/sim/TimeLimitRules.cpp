#include "object_fps_pvp/sim/TimeLimitRules.hpp"

#include "data/JsonFields.hpp"

#include <cmath>
#include <stdexcept>

namespace object_fps_pvp::sim {

std::optional<TimeLimitRules> ParseTimeLimitRules(const std::string_view text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the time limit rules");
        if (data::Integer(data::Member(json, "version"), "version") != 1) throw std::runtime_error("unsupported version");
        data::OnlyMembers(json, {"version", "seconds"}, "the time limit rules");
        const double seconds = data::Number(data::Member(json, "seconds"), "seconds");
        if (!std::isfinite(seconds) || !(seconds > 0)) throw std::runtime_error("seconds is not a finite positive number");
        return TimeLimitRules{seconds};
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

} // namespace object_fps_pvp::sim
