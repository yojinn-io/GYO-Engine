#include "object_fps_pvp/sim/EntryRules.hpp"

#include "data/JsonFields.hpp"

#include <stdexcept>

namespace object_fps_pvp::sim {

namespace {

CarriedEntry CarriedOf(const std::string& name) {
    if (name == "none") return CarriedEntry::None;
    if (name == "taken") return CarriedEntry::Taken;
    if (name == "worn") return CarriedEntry::Worn;
    throw std::runtime_error("carried '" + name + "' is none of none, taken, worn");
}

} // namespace

std::optional<EntryRules> ParseEntryRules(const std::string_view text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the entry rules");
        if (data::Integer(data::Member(json, "version"), "version") != 2) throw std::runtime_error("unsupported version");
        data::OnlyMembers(json, {"version", "carried"}, "the entry rules");
        EntryRules rules;
        rules.carried = CarriedOf(data::String(data::Member(json, "carried"), "carried"));
        return rules;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

} // namespace object_fps_pvp::sim
