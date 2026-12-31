#include "object_fps_pvp/sim/LagCompensationRules.hpp"

#include "data/JsonFields.hpp"

#include <stdexcept>

namespace object_fps_pvp::sim {

std::optional<LagCompensationRules> ParseLagCompensationRules(const std::string_view text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the lag compensation rules");
        if (data::Integer(data::Member(json, "version"), "version") != 1) throw std::runtime_error("unsupported version");
        data::OnlyMembers(json, {"version", "max_rewind_ms"}, "the lag compensation rules");
        const std::int64_t most = data::Integer(data::Member(json, "max_rewind_ms"), "max_rewind_ms");
        if (most < 1 || most > std::int64_t{kLongestRewindMs}) {
            throw std::runtime_error("max_rewind_ms is not from 1 to " + std::to_string(kLongestRewindMs));
        }
        return LagCompensationRules{static_cast<std::uint32_t>(most)};
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

} // namespace object_fps_pvp::sim
