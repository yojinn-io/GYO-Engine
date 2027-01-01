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

std::vector<SkyNumbers> ReadNumbers(const GYO::Engine::Json::ObjectView& entry) {
    std::vector<SkyNumbers> numbers;
    for (const auto& [name, number] : data::AsObject(data::Member(entry, "parameters"), "parameters")) {
        numbers.push_back({std::string(name), ReadValues(number, std::string(name))});
    }
    std::ranges::sort(numbers, {}, &SkyNumbers::name);
    return numbers;
}

SkyFog ReadFog(const GYO::Engine::Json::Value& value) {
    const auto entry = data::AsObject(value, "a fog");
    data::OnlyMembers(entry, {"at", "color", "density"}, "a fog");
    return {data::Share(data::Member(entry, "at"), "at"), data::Color(data::Member(entry, "color"), "color"),
            data::NonNegative(data::Member(entry, "density"), "density")};
}

// The list of what a sky is at some moments, each entry by read, after those it goes on from (none: its first is at 0); an
// error says whose it is, the list and the entry.
template <typename Entry, typename Read>
std::vector<Entry> ReadMoments(const GYO::Engine::Json::ObjectView& object, const std::string& owner, const std::string& list, const Read& read,
                               std::vector<Entry> entries = {}) {
    const std::string whose = "the " + list + " of " + owner;
    const auto items = data::Member(object, list).AsArray();
    if (!items) throw std::runtime_error(whose + " is not an array");
    std::size_t number = 0;
    for (const auto item : items.value()) {
        ++number;
        try {
            Entry entry = read(item);
            if (entries.empty() && entry.at != 0.0F) throw std::runtime_error("at is not 0, as the first's is");
            if (!entries.empty() && entry.at <= entries.back().at) throw std::runtime_error("at is not later than the one before");
            entries.push_back(std::move(entry));
        } catch (const std::exception& exception) {
            throw std::runtime_error(whose + ", entry " + std::to_string(number) + ": " + exception.what());
        }
    }
    if (number == 0) throw std::runtime_error(whose + " is empty");
    return entries;
}

std::string TheSky(const std::string& id) { return "the sky '" + id + "'"; }

bool Same(const SkyNumbers& a, const SkyNumbers& b) { return a.name == b.name && a.values.size() == b.values.size(); }

void RequireSameNumbers(const std::vector<SkyLook>& looks, const std::string& sky) {
    for (const SkyLook& look : looks) {
        if (std::ranges::equal(look.numbers, looks.front().numbers, Same)) continue;
        throw std::runtime_error("the looks of " + TheSky(sky) + " do not have the same parameters");
    }
}

SkyCameraShake ReadCameraShake(const GYO::Engine::Json::Value& value) {
    const auto entry = data::AsObject(value, "a camera shake");
    data::OnlyMembers(entry, {"at", "degrees"}, "a camera shake");
    return {data::Share(data::Member(entry, "at"), "at"), data::NonNegative(data::Member(entry, "degrees"), "degrees")};
}

std::vector<SkyLook> ReadCourse(const GYO::Engine::Json::ObjectView& entry, const std::string& sky) {
    const auto read = [&](const auto& item) {
        const auto written = data::AsObject(item, "a look");
        data::OnlyMembers(written, {"at", "parameters", "light"}, "a look");
        SkyLook look;
        look.at = data::Share(data::Member(written, "at"), "at");
        look.numbers = ReadNumbers(written);
        look.light = ReadLight(data::Member(written, "light"), sky);
        return look;
    };
    std::vector<SkyLook> course = ReadMoments<SkyLook>(entry, TheSky(sky), "course", read);
    RequireSameNumbers(course, sky);
    return course;
}

SkyAfterLimit ReadAfterLimit(const GYO::Engine::Json::Value& value, const Sky& sky) {
    const auto object = data::AsObject(value, "after_limit");
    data::OnlyMembers(object, {"seconds", "course", "fog", "surge", "camera_shake"}, "after_limit");
    const std::string owner = "the after_limit of " + TheSky(sky.id);
    SkyAfterLimit after;
    after.seconds = data::Positive(data::Member(object, "seconds"), "seconds");
    after.looks = {sky.course.back()};
    after.looks.front().at = 0.0F;
    // Of the numbers a sky has, by name and count.
    const auto known = [&](const SkyNumbers& number) {
        const std::vector<SkyNumbers>& all = sky.course.back().numbers;
        const auto found = std::ranges::find_if(all, [&](const SkyNumbers& one) { return Same(one, number); });
        if (found == all.end()) throw std::runtime_error(number.name + " is not one of the course's parameters, by name and count");
        return static_cast<std::size_t>(std::distance(all.begin(), found));
    };
    if (data::HasMember(object, "surge")) {
        const auto written = data::AsObject(data::Member(object, "surge"), "surge");
        data::OnlyMembers(written, {"doubles_seconds", "parameters"}, "surge");
        after.surge = {data::Positive(data::Member(written, "doubles_seconds"), "doubles_seconds"), ReadNumbers(written)};
        for (const SkyNumbers& number : after.surge->to) static_cast<void>(known(number));
    }
    const auto read = [&](const auto& item) {
        const auto written = data::AsObject(item, "a look after the limit");
        data::OnlyMembers(written, {"at", "parameters", "light_scale"}, "a look after the limit");
        SkyLook look = sky.course.back();
        look.at = data::Share(data::Member(written, "at"), "at");
        for (SkyNumbers& number : ReadNumbers(written)) {
            if (after.surge && std::ranges::find(after.surge->to, number.name, &SkyNumbers::name) != after.surge->to.end()) {
                throw std::runtime_error("the surge has " + number.name + " already");
            }
            look.numbers[known(number)] = std::move(number);
        }
        look.lightScale = data::NonNegative(data::Member(written, "light_scale"), "light_scale");
        return look;
    };
    after.looks = ReadMoments<SkyLook>(object, owner, "course", read, std::move(after.looks));
    if (!sky.fog.empty()) after.fog = {{0.0F, sky.fog.back().color, sky.fog.back().density}};
    if (data::HasMember(object, "fog")) after.fog = ReadMoments<SkyFog>(object, owner, "fog", ReadFog, std::move(after.fog));
    if (data::HasMember(object, "camera_shake")) after.cameraShake = ReadMoments<SkyCameraShake>(object, owner, "camera_shake", ReadCameraShake);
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
                data::OnlyMembers(entry, {"id", "material", "course", "fog", "after_limit", "time_up_show"}, "a sky with a material");
                sky.material = AssetIdOf(entry, "material", sky.id);
                sky.course = ReadCourse(entry, sky.id);
                if (data::HasMember(entry, "fog")) sky.fog = ReadMoments<SkyFog>(entry, TheSky(sky.id), "fog", ReadFog);
                if (data::HasMember(entry, "after_limit")) sky.afterLimit = ReadAfterLimit(data::Member(entry, "after_limit"), sky);
                if (data::HasMember(entry, "time_up_show")) {
                    sky.timeUpShow = AssetIdOf(entry, "time_up_show", sky.id);
                    // How long the show goes on after the limit is the after_limit's to say.
                    if (!sky.afterLimit) throw std::runtime_error(TheSky(sky.id) + " has a time_up_show without an after_limit");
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
