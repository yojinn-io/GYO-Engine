#include "object_fps_pvp/present/BlockBodies.hpp"

#include "data/JsonFields.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace object_fps_pvp::present {

namespace Json = GYO::Engine::Json;
namespace Math = GYO::Engine::Math;

namespace {

// The member's number, in [0, most].
double Within(const Json::ObjectView& object, const std::string& key, const double most) {
    const double number = data::Number(data::Member(object, key), key);
    if (!std::isfinite(number) || number < 0 || number > most) {
        throw std::runtime_error(key + " is in [0, " + std::to_string(static_cast<int>(most)) + "]");
    }
    return number;
}

} // namespace

std::optional<BlockBodySettings> ParseBlockBodySettings(const std::string& text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the settings");
        if (data::Integer(data::Member(json, "version"), "version") != 1) throw std::runtime_error("unsupported version");
        data::OnlyMembers(json, {"version", "faces", "hit", "dead"}, "the settings");
        BlockBodySettings settings;
        if (data::HasMember(json, "faces")) {
            const auto faces = data::AsObject(data::Member(json, "faces"), "faces");
            data::OnlyMembers(faces, {"top", "side", "front", "bottom"}, "faces");
            const auto shade = [&faces](const char* key) { return static_cast<float>(Within(faces, key, 4)); };
            settings.faces = BlockBodySettings::Faces{shade("top"), shade("side"), shade("front"), shade("bottom")};
        }
        if (data::HasMember(json, "hit")) {
            const auto hit = data::AsObject(data::Member(json, "hit"), "hit");
            data::OnlyMembers(hit, {"lighten", "seconds"}, "hit");
            settings.hit = BlockBodySettings::Hit{static_cast<float>(Within(hit, "lighten", 1)), Within(hit, "seconds", 10)};
            if (settings.hit->seconds <= 0) throw std::runtime_error("seconds is positive (leave the hit part out for none)");
        }
        if (data::HasMember(json, "dead")) {
            const auto dead = data::AsObject(data::Member(json, "dead"), "dead");
            data::OnlyMembers(dead, {"shade"}, "dead");
            settings.dead = BlockBodySettings::Dead{static_cast<float>(Within(dead, "shade", 1))};
        }
        return settings;
    } catch (const std::exception& exception) {
        error = "block body settings: " + std::string(exception.what());
        return std::nullopt;
    }
}

std::vector<std::string> LeftOut(const BlockBodySettings& settings) {
    std::vector<std::string> lines;
    if (!settings.faces) lines.emplace_back("the faces part (a block's faces are all of one colour)");
    if (!settings.hit) lines.emplace_back("the hit part (a hit does not lighten a body)");
    if (!settings.dead) lines.emplace_back("the dead part (a dead body looks alive)");
    return lines;
}

BlockLook BlockLookAt(const bool alive, const std::optional<double> lastHurt, const double nowSeconds, const BlockBodySettings& settings) noexcept {
    if (!alive) return BlockLook::Dead;
    return settings.hit && lastHurt && nowSeconds - *lastHurt < settings.hit->seconds ? BlockLook::Hit : BlockLook::Whole;
}

BoxFaceColors BlockFaceColors(const Math::Vec3 color, const BlockLook look, const BlockBodySettings& settings) noexcept {
    const BlockBodySettings::Faces faces = settings.faces.value_or(BlockBodySettings::Faces{1.0F, 1.0F, 1.0F, 1.0F});
    const float lighten = look == BlockLook::Hit && settings.hit ? settings.hit->lighten : 0.0F;
    const float dead = look == BlockLook::Dead && settings.dead ? settings.dead->shade : 1.0F;
    const auto face = [&](const float shade) {
        const auto component = [&](const float value) { return std::clamp((value + (1.0F - value) * lighten) * shade * dead, 0.0F, 1.0F); };
        return Math::Vec3{component(color.x), component(color.y), component(color.z)};
    };
    BoxFaceColors colors;
    const auto set = [&colors](const BoxFace which, const Math::Vec3& value) { colors[static_cast<std::size_t>(which)] = value; };
    set(BoxFace::PosX, face(faces.side));
    set(BoxFace::NegX, face(faces.side));
    set(BoxFace::PosY, face(faces.top));
    set(BoxFace::NegY, face(faces.bottom));
    set(BoxFace::PosZ, face(faces.front));
    set(BoxFace::NegZ, face(faces.front));
    return colors;
}

} // namespace object_fps_pvp::present
