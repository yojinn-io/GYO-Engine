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
        if (data::Integer(data::Member(json, "version"), "version") != 2) throw std::runtime_error("unsupported version");
        data::OnlyMembers(json, {"version", "faces", "hit", "windup", "covered", "marks", "dead"}, "the settings");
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
        if (data::HasMember(json, "windup")) {
            const auto windup = data::AsObject(data::Member(json, "windup"), "windup");
            data::OnlyMembers(windup, {"color", "share"}, "windup");
            settings.windup = BlockBodySettings::Windup{data::Color(data::Member(windup, "color"), "windup.color"), static_cast<float>(Within(windup, "share", 1))};
        }
        if (data::HasMember(json, "covered")) {
            const auto covered = data::AsObject(data::Member(json, "covered"), "covered");
            data::OnlyMembers(covered, {"shade"}, "covered");
            settings.covered = BlockBodySettings::Covered{static_cast<float>(Within(covered, "shade", 1))};
        }
        if (data::HasMember(json, "marks")) {
            const auto marks = data::AsObject(data::Member(json, "marks"), "marks");
            data::OnlyMembers(marks, {"whole", "filling", "lift_metres"}, "marks");
            const auto paint = [&marks](const std::string& key) {
                const auto object = data::AsObject(data::Member(marks, key), "marks." + key);
                data::OnlyMembers(object, {"color", "opacity"}, "marks." + key);
                return BlockBodySettings::Marks::Paint{data::Color(data::Member(object, "color"), "marks." + key + ".color"),
                                                       static_cast<float>(Within(object, "opacity", 1))};
            };
            settings.marks = BlockBodySettings::Marks{paint("whole"), paint("filling"), data::Positive(data::Member(marks, "lift_metres"), "marks.lift_metres")};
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
    if (!settings.windup) lines.emplace_back("the windup part (a body about to strike does not show it)");
    if (!settings.covered) lines.emplace_back("the covered part (a part that cannot be struck now looks as the others)");
    if (!settings.marks) lines.emplace_back("the marks part (where a blow lands is not marked on the ground)");
    if (!settings.dead) lines.emplace_back("the dead part (a dead body looks alive)");
    return lines;
}

BlockLook BlockLookAt(const BlockState& state, const double nowSeconds, const BlockBodySettings& settings) noexcept {
    if (!state.alive) return BlockLook::Dead;
    if (state.covered && settings.covered) return BlockLook::Covered;
    if (state.windup && settings.windup) return BlockLook::Windup;
    return settings.hit && state.lastHurt && nowSeconds - *state.lastHurt < settings.hit->seconds ? BlockLook::Hit : BlockLook::Whole;
}

LookTint TintOf(const BlockLook look, const BlockBodySettings& settings) noexcept {
    LookTint tint;
    if (look == BlockLook::Hit && settings.hit) tint.share = settings.hit->lighten;
    if (look == BlockLook::Windup && settings.windup) {
        tint.toward = settings.windup->color;
        tint.share = settings.windup->share;
    }
    if (look == BlockLook::Dead && settings.dead) tint.shade = settings.dead->shade;
    if (look == BlockLook::Covered && settings.covered) tint.shade = settings.covered->shade;
    return tint;
}

BoxFaceColors BlockFaceColors(const Math::Vec3 color, const BlockLook look, const BlockBodySettings& settings) noexcept {
    const BlockBodySettings::Faces faces = settings.faces.value_or(BlockBodySettings::Faces{1.0F, 1.0F, 1.0F, 1.0F});
    const LookTint tint = TintOf(look, settings);
    const auto face = [&](const float shade) {
        const auto component = [&](const float value, const float to) {
            return std::clamp((value + (to - value) * tint.share) * shade * tint.shade, 0.0F, 1.0F);
        };
        return Math::Vec3{component(color.x, tint.toward.x), component(color.y, tint.toward.y), component(color.z, tint.toward.z)};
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
