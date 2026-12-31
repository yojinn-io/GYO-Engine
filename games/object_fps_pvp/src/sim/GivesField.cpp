#include "sim/GivesField.hpp"

#include "object_fps_pvp/sim/EffectDefinition.hpp"

#include "sim/Records.hpp"

#include <set>
#include <utility>

namespace object_fps_pvp::sim {

data::FieldRange EffectSeconds() noexcept { return {.max = kMostEffectSeconds, .above = 0.0}; }

data::FieldElement<GivenFields, data::NoTables> GivenElement() {
    return data::GroupElement({"効果", "Effect"},
                              data::FieldTable<GivenFields, data::NoTables>()
                                  .Reference("effect", &GivenFields::effect, {"効果", "Effect"}, EffectFiles(),
                                             [](const std::string& id, const std::string&, const data::NoTables&) { return id; })
                                  .Help({"効果の一覧から選びます", "One of the effects there are"})
                                  .Number("seconds", &GivenFields::seconds, {"続く時間", "Lasts"},
                                          {.range = EffectSeconds(), .initial = 30.0, .unit = "s", .refusal = kNotEffectSeconds,
                                           .help = data::Words{"なければ、治すまで続く", "Without it, until it is cured"}}));
}

std::optional<std::string> WrongWithGives(const GivesList& gives) {
    if (!gives) return std::nullopt;
    std::set<std::string> before;
    for (const GivenFields& each : *gives) {
        if (!before.insert(each.effect).second) return "gives the effect '" + each.effect + "' twice";
    }
    return std::nullopt;
}

std::vector<GivenEffect> GivenOf(GivesList read) {
    std::vector<GivenEffect> gives;
    if (!read) return gives;
    for (GivenFields& each : *read) gives.push_back({.effect = {.id = std::move(each.effect), .effect = std::nullopt}, .seconds = each.seconds});
    return gives;
}

} // namespace object_fps_pvp::sim
