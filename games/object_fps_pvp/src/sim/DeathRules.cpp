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

AfterDeath WayAfterDeath(const std::string_view name) {
    if (name == "respawn") return AfterDeath::Respawn;
    if (name == "end") return AfterDeath::End;
    throw std::runtime_error("after_death names a way the game does not know: '" + std::string(name) + "'");
}

} // namespace

std::optional<DeathRules> ParseDeathRules(const std::string_view text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the death rules");
        if (data::Integer(data::Member(json, "version"), "version") != 3) throw std::runtime_error("unsupported version");
        data::OnlyMembers(json, {"version", "after_death", "items"}, "the death rules");
        const auto after = data::AsObject(data::Member(json, "after_death"), "after_death");
        DeathRules rules;
        std::size_t ways = 0;
        std::string name;
        for (const auto way : after) {
            ++ways;
            name = std::string(way.key);
            rules.after = WayAfterDeath(way.key);
        }
        if (ways != 1) throw std::runtime_error("after_death names " + std::to_string(ways) + " ways, not one");
        const std::string where = "after_death." + name;
        const auto way = data::AsObject(data::Member(after, name), where);
        if (rules.after == AfterDeath::Respawn) {
            data::OnlyMembers(way, {"seconds", "refill_magazines"}, where);
            rules.refillMagazines = data::Boolean(data::Member(way, "refill_magazines"), where + ".refill_magazines");
        } else {
            data::OnlyMembers(way, {"seconds"}, where);
        }
        rules.afterSeconds = data::Number(data::Member(way, "seconds"), where + ".seconds");
        if (!std::isfinite(rules.afterSeconds) || !(rules.afterSeconds > 0)) {
            throw std::runtime_error(where + ".seconds is not a finite positive number");
        }
        const auto items = data::AsObject(data::Member(json, "items"), "items");
        data::OnlyMembers(items, {"on_death"}, "items");
        rules.onDeath = OnDeath(data::String(data::Member(items, "on_death"), "items.on_death"));
        return rules;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

} // namespace object_fps_pvp::sim
