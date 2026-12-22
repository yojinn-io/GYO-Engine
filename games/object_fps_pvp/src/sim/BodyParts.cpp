#include "object_fps_pvp/sim/BodyParts.hpp"

#include "data/JsonFields.hpp"

#include <cmath>
#include <stdexcept>

namespace object_fps_pvp::sim {

namespace Json = GYO::Engine::Json;

const BodyPart* BodyParts::Find(const HitPart part) const noexcept {
    return part == HitPart::None || IndexOf(part) >= list.size() ? nullptr : &list[IndexOf(part)];
}

HitPart BodyParts::Named(const std::string_view name) const noexcept {
    for (std::size_t i = 0; i < list.size(); ++i) {
        if (list[i].name == name) return static_cast<HitPart>(i + 1);
    }
    return HitPart::None;
}

namespace {

// A whole number from least to 2^32 - 1.
std::uint32_t Whole(const double number, const double least, const std::string& what) {
    if (!std::isfinite(number) || number < least || number > 4'294'967'295.0 || number != std::floor(number)) {
        throw std::runtime_error(what + " from " + std::to_string(static_cast<int>(least)) + " to 2^32 - 1");
    }
    return static_cast<std::uint32_t>(number);
}

// HP, written in points, as milli-points.
std::uint32_t MilliPoints(const Json::ObjectView& object, const std::string& what) {
    return Whole(data::Number(data::Member(object, "maximum_hp"), what) * 1000.0, 1.0, what + " is not a whole number of milli-points");
}

std::uint32_t Count(const Json::ObjectView& object, const std::string_view key, const std::string& what) {
    return Whole(data::Number(data::Member(object, key), what), 0.0, what + " is not a whole number");
}

bool FlagOr(const Json::ObjectView& object, const std::string_view key, const bool fallback) {
    return data::HasMember(object, key) ? data::Boolean(data::Member(object, key), key) : fallback;
}

BodyPart ReadPart(const Json::Value& value) {
    const auto json = data::AsObject(value, "health.parts: a part");
    data::OnlyMembers(json, {"name", "permille", "rank", "blocks", "critical", "maximum_hp", "lethal"}, "health.parts: a part");
    BodyPart part;
    part.name = data::String(data::Member(json, "name"), "health.parts: a name");
    if (part.name.empty() || part.name.size() > kMaxPartNameBytes) {
        throw std::runtime_error("health.parts: a name is not of 1 to " + std::to_string(kMaxPartNameBytes) + " bytes");
    }
    const std::string where = "health.parts." + part.name;
    part.permille = Count(json, "permille", where + ".permille");
    if (data::HasMember(json, "rank")) part.rank = Count(json, "rank", where + ".rank");
    part.blocks = FlagOr(json, "blocks", part.blocks);
    part.critical = FlagOr(json, "critical", part.critical);
    if (data::HasMember(json, "maximum_hp")) part.maximumHp = MilliPoints(json, where + ".maximum_hp");
    part.lethal = FlagOr(json, "lethal", part.lethal);
    if (part.lethal && !part.maximumHp) throw std::runtime_error(where + " is lethal without a maximum_hp of its own");
    return part;
}

} // namespace

std::optional<CharacterHealth> ParseHealth(const std::string_view characterText, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(characterText);
        const auto character = data::AsObject(document.Root(), "the character");
        const auto json = data::AsObject(data::Member(character, "health"), "health");
        data::OnlyMembers(json, {"maximum_hp", "parts"}, "health");
        CharacterHealth health;
        health.stats.maximumHp = MilliPoints(json, "health.maximum_hp");
        const auto parts = data::Member(json, "parts").AsArray();
        if (!parts) throw std::runtime_error("health.parts is not an array");
        if (parts->Size() == 0 || parts->Size() > kMaxBodyParts) {
            throw std::runtime_error("health.parts does not have 1 to " + std::to_string(kMaxBodyParts) + " parts");
        }
        for (const auto item : parts.value()) {
            BodyPart part = ReadPart(item);
            if (health.parts.Named(part.name) != HitPart::None) throw std::runtime_error("health.parts has two parts '" + part.name + "'");
            health.parts.list.push_back(std::move(part));
        }
        return health;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

} // namespace object_fps_pvp::sim
