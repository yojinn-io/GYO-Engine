#include "object_fps_pvp/present/Skies.hpp"

#include "data/JsonFields.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace object_fps_pvp::present {

namespace {

const Sky* Find(const std::vector<Sky>& skies, const std::string& id) noexcept {
    const auto found = std::ranges::find(skies, id, &Sky::id);
    return found == skies.end() ? nullptr : &*found;
}

std::string ImageId(const GYO::Engine::Json::ObjectView& object, const std::string_view key, const std::string& sky) {
    std::string id = data::String(data::Member(object, key), key);
    if (id.empty()) throw std::runtime_error("the sky '" + sky + "' has an empty " + std::string(key));
    return id;
}

SkyLight ReadLight(const GYO::Engine::Json::Value& value, const std::string& sky) {
    const auto entry = data::AsObject(value, "light");
    data::OnlyMembers(entry, {"diffuse", "specular", "intensity", "diffuse_desaturation"}, "light");
    SkyLight light;
    light.diffuse = ImageId(entry, "diffuse", sky);
    light.specular = ImageId(entry, "specular", sky);
    if (data::HasMember(entry, "intensity")) light.intensity = data::Positive(data::Member(entry, "intensity"), "intensity");
    if (data::HasMember(entry, "diffuse_desaturation")) {
        light.diffuseDesaturation = data::Share(data::Member(entry, "diffuse_desaturation"), "diffuse_desaturation");
    }
    return light;
}

} // namespace

std::optional<SkySettings> ParseSkySettings(const std::string& text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the settings");
        if (data::Integer(data::Member(json, "version"), "version") != 1) throw std::runtime_error("unsupported version");
        data::OnlyMembers(json, {"version", "skies"}, "the settings");
        const auto skies = data::Member(json, "skies").AsArray();
        if (!skies) throw std::runtime_error("skies is not an array");
        SkySettings settings;
        for (const auto item : skies.value()) {
            const auto entry = data::AsObject(item, "a sky");
            data::OnlyMembers(entry, {"id", "image", "brightness", "rotation_degrees", "light"}, "a sky");
            Sky sky;
            sky.id = data::String(data::Member(entry, "id"), "id");
            if (sky.id.empty()) throw std::runtime_error("a sky's id is empty");
            if (Find(settings.skies, sky.id) != nullptr) throw std::runtime_error("the sky '" + sky.id + "' is written twice");
            sky.image = ImageId(entry, "image", sky.id);
            if (data::HasMember(entry, "brightness")) sky.brightness = data::Positive(data::Member(entry, "brightness"), "brightness");
            if (data::HasMember(entry, "rotation_degrees")) {
                sky.rotationDegrees = data::Finite(data::Member(entry, "rotation_degrees"), "rotation_degrees");
            }
            if (data::HasMember(entry, "light")) sky.light = ReadLight(data::Member(entry, "light"), sky.id);
            settings.skies.push_back(std::move(sky));
        }
        return settings;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

const Sky* SkyOf(const sim::ArenaContent& arena, const SkySettings& settings) noexcept {
    return arena.sky ? Find(settings.skies, *arena.sky) : nullptr;
}

std::vector<std::string> SkyProblems(const std::span<const sim::ArenaContent> arenas, const SkySettings& settings) {
    std::vector<std::string> lines;
    for (const sim::ArenaContent& arena : arenas) {
        if (arena.sky && SkyOf(arena, settings) == nullptr) {
            lines.push_back("does not have the sky '" + *arena.sky + "' the arena '" + arena.id + "' names (it shows none)");
        }
    }
    return lines;
}

} // namespace object_fps_pvp::present
