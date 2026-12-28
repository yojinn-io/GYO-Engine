#include "object_fps_pvp/sim/RecordRules.hpp"

#include "data/JsonFields.hpp"

#include <stdexcept>

namespace object_fps_pvp::sim {

std::optional<RecordRules> ParseRecordRules(const std::string_view text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the record rules");
        if (data::Integer(data::Member(json, "version"), "version") != 1) throw std::runtime_error("unsupported version");
        data::OnlyMembers(json, {"version", "counted"}, "the record rules");
        return RecordRules{data::Boolean(data::Member(json, "counted"), "counted")};
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

} // namespace object_fps_pvp::sim
