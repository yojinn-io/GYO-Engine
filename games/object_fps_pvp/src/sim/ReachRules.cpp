#include "object_fps_pvp/sim/ReachRules.hpp"

#include "data/JsonFields.hpp"

#include <stdexcept>

namespace object_fps_pvp::sim {

namespace {

std::optional<float> ParseReach(const std::string_view text, const std::string_view what, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), what);
        data::OnlyMembers(json, {"version", "reach"}, what);
        if (data::Integer(data::Member(json, "version"), "version") != 1) throw std::runtime_error("unsupported version");
        return data::Positive(data::Member(json, "reach"), "reach");
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

} // namespace

std::optional<InteractionRules> ParseInteractionRules(const std::string_view text, std::string& error) {
    const auto reach = ParseReach(text, "the interaction rules", error);
    if (!reach) return std::nullopt;
    return InteractionRules{*reach};
}

std::optional<GroundItemRules> ParseGroundItemRules(const std::string_view text, std::string& error) {
    const auto reach = ParseReach(text, "the ground item rules", error);
    if (!reach) return std::nullopt;
    return GroundItemRules{*reach};
}

} // namespace object_fps_pvp::sim
