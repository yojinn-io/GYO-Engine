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

SkyLook ReadLook(const GYO::Engine::Json::Value& value, const std::string& sky) {
    const auto entry = data::AsObject(value, "a look");
    data::OnlyMembers(entry, {"at", "parameters", "light"}, "a look");
    SkyLook look;
    look.at = data::Share(data::Member(entry, "at"), "at");
    for (const auto& [name, number] : data::AsObject(data::Member(entry, "parameters"), "parameters")) {
        look.numbers.push_back({std::string(name), ReadValues(number, std::string(name))});
    }
    std::ranges::sort(look.numbers, {}, &SkyNumbers::name);
    look.light = ReadLight(data::Member(entry, "light"), sky);
    return look;
}

SkyFog ReadFog(const GYO::Engine::Json::Value& value) {
    const auto entry = data::AsObject(value, "a fog");
    data::OnlyMembers(entry, {"at", "color", "density"}, "a fog");
    return {data::Share(data::Member(entry, "at"), "at"), data::Color(data::Member(entry, "color"), "color"),
            data::NonNegative(data::Member(entry, "density"), "density")};
}

// A sky's list of what it is at moments of the round, each entry by read; an error says the sky, the list and the entry.
template <typename Entry, typename Read>
std::vector<Entry> ReadMoments(const GYO::Engine::Json::ObjectView& sky, const std::string& id, const std::string& list, const Read& read) {
    const std::string whose = "the " + list + " of the sky '" + id + "'";
    const auto items = data::Member(sky, list).AsArray();
    if (!items) throw std::runtime_error(whose + " is not an array");
    std::vector<Entry> entries;
    for (const auto item : items.value()) {
        try {
            Entry entry = read(item);
            if (entries.empty() && entry.at != 0.0F) throw std::runtime_error("at is not 0, as the first's is");
            if (!entries.empty() && entry.at <= entries.back().at) throw std::runtime_error("at is not later than the one before");
            entries.push_back(std::move(entry));
        } catch (const std::exception& exception) {
            throw std::runtime_error(whose + ", entry " + std::to_string(entries.size() + 1) + ": " + exception.what());
        }
    }
    if (entries.empty()) throw std::runtime_error(whose + " is empty");
    return entries;
}

std::vector<SkyLook> ReadCourse(const GYO::Engine::Json::ObjectView& entry, const std::string& sky) {
    std::vector<SkyLook> course = ReadMoments<SkyLook>(entry, sky, "course", [&](const auto& item) { return ReadLook(item, sky); });
    const auto same = [](const SkyNumbers& a, const SkyNumbers& b) { return a.name == b.name && a.values.size() == b.values.size(); };
    for (const SkyLook& look : course) {
        if (std::ranges::equal(look.numbers, course.front().numbers, same)) continue;
        throw std::runtime_error("the looks of the sky '" + sky + "' do not have the same parameters");
    }
    return course;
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
                data::OnlyMembers(entry, {"id", "material", "course", "fog"}, "a sky with a material");
                sky.material = AssetIdOf(entry, "material", sky.id);
                sky.course = ReadCourse(entry, sky.id);
                if (data::HasMember(entry, "fog")) sky.fog = ReadMoments<SkyFog>(entry, sky.id, "fog", ReadFog);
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
