#include "object_fps_pvp/sim/ReachRules.hpp"

#include "data/JsonFields.hpp"

#include <cstdint>
#include <stdexcept>
#include <utility>

namespace object_fps_pvp::sim {

namespace {

// The table's object once its version is the one read (read then gives its members), or nullopt with error.
template <class Read>
auto ParseTable(const std::string_view text, const std::string_view what, const std::int64_t version, std::string& error, Read read)
    -> std::optional<decltype(read(std::declval<const GYO::Engine::Json::ObjectView&>()))> {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), what);
        if (data::Integer(data::Member(json, "version"), "version") != version) throw std::runtime_error("unsupported version");
        return read(json);
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

} // namespace

std::optional<InteractionRules> ParseInteractionRules(const std::string_view text, std::string& error) {
    constexpr std::string_view what = "the interaction rules";
    return ParseTable(text, what, 1, error, [&](const GYO::Engine::Json::ObjectView& json) {
        data::OnlyMembers(json, {"version", "reach"}, what);
        return InteractionRules{data::Positive(data::Member(json, "reach"), "reach")};
    });
}

std::optional<GroundItemRules> ParseGroundItemRules(const std::string_view text, std::string& error) {
    constexpr std::string_view what = "the ground item rules";
    return ParseTable(text, what, 2, error, [&](const GYO::Engine::Json::ObjectView& json) {
        data::OnlyMembers(json, {"version", "reach", "drop_distance"}, what);
        return GroundItemRules{data::Positive(data::Member(json, "reach"), "reach"),
                               data::Positive(data::Member(json, "drop_distance"), "drop_distance")};
    });
}

} // namespace object_fps_pvp::sim
