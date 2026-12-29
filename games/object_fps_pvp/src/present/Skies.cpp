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

std::string AssetIdOf(const GYO::Engine::Json::ObjectView& object, const std::string_view key, const std::string& sky) {
    std::string id = data::String(data::Member(object, key), key);
    if (id.empty()) throw std::runtime_error("the sky '" + sky + "' has an empty " + std::string(key));
    return id;
}

SkyLight ReadLight(const GYO::Engine::Json::Value& value, const std::string& sky) {
    const auto entry = data::AsObject(value, "light");
    data::OnlyMembers(entry, {"diffuse", "specular", "intensity", "diffuse_desaturation"}, "light");
    SkyLight light;
    light.diffuse = AssetIdOf(entry, "diffuse", sky);
    light.specular = AssetIdOf(entry, "specular", sky);
    if (data::HasMember(entry, "intensity")) light.intensity = data::Positive(data::Member(entry, "intensity"), "intensity");
    if (data::HasMember(entry, "diffuse_desaturation")) {
        light.diffuseDesaturation = data::Share(data::Member(entry, "diffuse_desaturation"), "diffuse_desaturation");
    }
    return light;
}

std::vector<double> ReadValues(const GYO::Engine::Json::Value& value, const std::string& name) {
    const auto list = value.AsArray();
    if (!list) return {data::Finite(value, name)};
    std::vector<double> values;
    for (const auto item : list.value()) values.push_back(data::Finite(item, name));
    return values;
}

// What a look of the course and one after the limit both say.
SkyLook ReadLook(const GYO::Engine::Json::ObjectView& entry) {
    SkyLook look;
    look.at = data::Share(data::Member(entry, "at"), "at");
    for (const auto& [name, number] : data::AsObject(data::Member(entry, "parameters"), "parameters")) {
        look.numbers.push_back({std::string(name), ReadValues(number, std::string(name))});
    }
    std::ranges::sort(look.numbers, {}, &SkyNumbers::name);
    if (data::HasMember(entry, "fog")) {
        const auto fog = data::AsObject(data::Member(entry, "fog"), "fog");
        data::OnlyMembers(fog, {"color", "density"}, "fog");
        look.fog = SkyFog{data::Color(data::Member(fog, "color"), "color"), data::Positive(data::Member(fog, "density"), "density")};
    }
    return look;
}

// Goes on from the looks before it: later than the last, with the same numbers.
void AddLook(std::vector<SkyLook>& looks, SkyLook look, const std::string& sky) {
    if (look.at <= looks.back().at) throw std::runtime_error("the looks of the sky '" + sky + "' do not go forward from 0");
    const auto same = [](const SkyNumbers& a, const SkyNumbers& b) { return a.name == b.name && a.values.size() == b.values.size(); };
    if (!std::ranges::equal(look.numbers, looks.front().numbers, same)) {
        throw std::runtime_error("the looks of the sky '" + sky + "' do not have the same parameters");
    }
    looks.push_back(std::move(look));
}

std::vector<SkyLook> ReadCourse(const GYO::Engine::Json::Value& value, const std::string& sky) {
    const auto looks = value.AsArray();
    if (!looks) throw std::runtime_error("the course of the sky '" + sky + "' is not an array");
    std::vector<SkyLook> course;
    for (const auto item : looks.value()) {
        const auto entry = data::AsObject(item, "a look");
        data::OnlyMembers(entry, {"at", "parameters", "light", "fog"}, "a look");
        SkyLook look = ReadLook(entry);
        look.light = ReadLight(data::Member(entry, "light"), sky);
        if (!course.empty()) {
            AddLook(course, std::move(look), sky);
            continue;
        }
        if (look.at != 0.0F) throw std::runtime_error("the course of the sky '" + sky + "' does not go forward from 0");
        course.push_back(std::move(look));
    }
    if (course.empty()) throw std::runtime_error("the course of the sky '" + sky + "' is empty");
    return course;
}

SkyAfterLimit ReadAfterLimit(const GYO::Engine::Json::Value& value, const std::string& sky, SkyLook last) {
    const auto object = data::AsObject(value, "after_limit");
    data::OnlyMembers(object, {"seconds", "course"}, "after_limit");
    SkyAfterLimit after;
    after.seconds = data::Positive(data::Member(object, "seconds"), "seconds");
    const auto looks = data::Member(object, "course").AsArray();
    if (!looks) throw std::runtime_error("the course after the limit of the sky '" + sky + "' is not an array");
    last.at = 0.0F;
    after.looks.push_back(std::move(last));
    for (const auto item : looks.value()) {
        const auto entry = data::AsObject(item, "a look after the limit");
        data::OnlyMembers(entry, {"at", "parameters", "light_scale", "fog"}, "a look after the limit");
        SkyLook look = ReadLook(entry);
        look.light = after.looks.front().light;
        look.lightScale = data::Finite(data::Member(entry, "light_scale"), "light_scale");
        if (look.lightScale < 0.0F) throw std::runtime_error("light_scale is not negative");
        // Left out, the fog would thin out as the sky goes dark, and show the arena behind it.
        if (after.looks.front().fog && !look.fog) throw std::runtime_error("the sky '" + sky + "' has no fog in a look after the limit");
        AddLook(after.looks, std::move(look), sky);
    }
    if (after.looks.size() == 1) throw std::runtime_error("the course after the limit of the sky '" + sky + "' is empty");
    return after;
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
            Sky sky;
            sky.id = data::String(data::Member(entry, "id"), "id");
            if (sky.id.empty()) throw std::runtime_error("a sky's id is empty");
            if (Find(settings.skies, sky.id) != nullptr) throw std::runtime_error("the sky '" + sky.id + "' is written twice");
            if (data::HasMember(entry, "material")) {
                data::OnlyMembers(entry, {"id", "material", "course", "after_limit"}, "a sky with a material");
                sky.material = AssetIdOf(entry, "material", sky.id);
                sky.course = ReadCourse(data::Member(entry, "course"), sky.id);
                if (data::HasMember(entry, "after_limit")) {
                    sky.afterLimit = ReadAfterLimit(data::Member(entry, "after_limit"), sky.id, sky.course.back());
                }
                settings.skies.push_back(std::move(sky));
                continue;
            }
            data::OnlyMembers(entry, {"id", "image", "brightness", "rotation_degrees", "light"}, "a sky with a picture");
            sky.image = AssetIdOf(entry, "image", sky.id);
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
