#include "object_fps_pvp/sim/BlockColors.hpp"

#include "data/JsonFields.hpp"

#include <stdexcept>

namespace object_fps_pvp::sim {

std::optional<std::vector<GYO::Engine::Math::Vec3>> ParseBlockColors(const std::string_view characterText, const BodyParts& parts,
                                                                     std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(characterText);
        const auto character = data::AsObject(document.Root(), "the character");
        const auto json = data::AsObject(data::Member(character, "blocks"), "blocks");
        for (const auto member : json) {
            if (parts.Named(member.key) == HitPart::None) {
                throw std::runtime_error("blocks: the character has no part '" + std::string(member.key) + "'");
            }
        }
        std::vector<GYO::Engine::Math::Vec3> colors;
        for (const BodyPart& part : parts.list) {
            if (!data::HasMember(json, part.name)) throw std::runtime_error("blocks has no color for the part '" + part.name + "'");
            colors.push_back(data::Color(data::Member(json, part.name), "blocks." + part.name));
        }
        return colors;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

} // namespace object_fps_pvp::sim
