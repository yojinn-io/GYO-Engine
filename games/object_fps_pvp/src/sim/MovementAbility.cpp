#include "object_fps_pvp/sim/MovementAbility.hpp"

#include "data/JsonFields.hpp"

#include <stdexcept>
#include <vector>

namespace object_fps_pvp::sim {

std::optional<MovementAbility> ParseMovementAbility(const std::string_view characterText, const bool player, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(characterText);
        const auto character = data::AsObject(document.Root(), "the character");
        const auto json = data::AsObject(data::Member(character, "movement"), "movement");
        std::vector<std::string_view> known{"mode"};
        for (const MovementField& field : kMovementFields) known.push_back(field.name);
        data::OnlyMembers(json, known, "movement");
        if (const std::string mode = data::String(data::Member(json, "mode"), "mode"); mode != "walk") {
            throw std::runtime_error("movement has no mode '" + mode + "'");
        }
        MovementAbility ability;
        for (const MovementField& field : kMovementFields) {
            const MemberUse use = player ? field.players : field.others;
            const std::string name(field.name);
            if (!data::HasMember(json, field.name) && use != MemberUse::Required) continue;
            // Before its value is read: a value put right would only be refused again.
            if (use == MemberUse::Refused) throw std::runtime_error(name + " of the players' character");
            const float value = data::Positive(data::Member(json, field.name), field.name);
            if (field.most && value > static_cast<float>(*field.most)) throw std::runtime_error(name + " is above " + std::to_string(*field.most));
            ability.*field.value = value;
        }
        return ability;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

} // namespace object_fps_pvp::sim
