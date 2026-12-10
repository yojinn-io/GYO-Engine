#include "object_fps_pvp/sim/DeathRules.hpp"

#include "data/JsonFields.hpp"

#include <cmath>
#include <stdexcept>

namespace object_fps_pvp::sim {

namespace {

ItemsOnDeath OnDeath(const std::string& value) {
    if (value == "keep") return ItemsOnDeath::Keep;
    if (value == "corpse") return ItemsOnDeath::Corpse;
    throw std::runtime_error("items.on_death is neither 'keep' nor 'corpse': '" + value + "'");
}

ItemsOnDeparture OnDeparture(const std::string& value) {
    if (value == "remove") return ItemsOnDeparture::Remove;
    if (value == "corpse") return ItemsOnDeparture::Corpse;
    throw std::runtime_error("items.on_departure is neither 'remove' nor 'corpse': '" + value + "'");
}

} // namespace

std::optional<DeathRules> ParseDeathRules(const std::string_view text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the death rules");
        if (data::Integer(data::Member(json, "version"), "version") != 2) throw std::runtime_error("unsupported version");
        data::OnlyMembers(json, {"version", "after_death", "items"}, "the death rules");
        const auto after = data::AsObject(data::Member(json, "after_death"), "after_death");
        std::size_t ways = 0;
        for (const auto way : after) {
            ++ways;
            if (way.key != "respawn") throw std::runtime_error("after_death names a way the game does not know: '" + std::string(way.key) + "'");
        }
        if (ways != 1) throw std::runtime_error("after_death names " + std::to_string(ways) + " ways, not one");
        const auto respawn = data::AsObject(data::Member(after, "respawn"), "after_death.respawn");
        DeathRules rules;
        rules.respawnSeconds = data::Number(data::Member(respawn, "seconds"), "after_death.respawn.seconds");
        if (!std::isfinite(rules.respawnSeconds) || !(rules.respawnSeconds > 0)) {
            throw std::runtime_error("after_death.respawn.seconds is not a finite positive number");
        }
        const auto items = data::AsObject(data::Member(json, "items"), "items");
        data::OnlyMembers(items, {"on_death", "on_departure"}, "items");
        rules.onDeath = OnDeath(data::String(data::Member(items, "on_death"), "items.on_death"));
        rules.onDeparture = OnDeparture(data::String(data::Member(items, "on_departure"), "items.on_departure"));
        return rules;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

} // namespace object_fps_pvp::sim
