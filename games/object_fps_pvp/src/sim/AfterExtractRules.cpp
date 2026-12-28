#include "object_fps_pvp/sim/AfterExtractRules.hpp"

#include "data/JsonFields.hpp"

#include <cmath>
#include <stdexcept>

namespace object_fps_pvp::sim {

namespace {

AfterExtract AfterOf(const std::string& name) {
    if (name == "leave") return AfterExtract::Leave;
    if (name == "wait") return AfterExtract::Wait;
    throw std::runtime_error("after '" + name + "' is none of leave, wait");
}

} // namespace

std::optional<AfterExtractRules> ParseAfterExtractRules(const std::string_view text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the after-extract rules");
        if (data::Integer(data::Member(json, "version"), "version") != 1) throw std::runtime_error("unsupported version");
        AfterExtractRules rules{.after = AfterOf(data::String(data::Member(json, "after"), "after"))};
        if (!rules.Waits()) {
            data::OnlyMembers(json, {"version", "after"}, "the after-extract rules");
            return rules;
        }
        data::OnlyMembers(json, {"version", "after", "away_seconds"}, "the after-extract rules");
        rules.awaySeconds = data::Number(data::Member(json, "away_seconds"), "away_seconds");
        if (!std::isfinite(rules.awaySeconds) || rules.awaySeconds < 0) throw std::runtime_error("away_seconds is not a finite number of 0 or more");
        return rules;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

} // namespace object_fps_pvp::sim
