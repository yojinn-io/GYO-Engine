#include "object_fps_pvp/sim/WeaponRules.hpp"

#include "data/JsonFields.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace object_fps_pvp::sim {

namespace Json = GYO::Engine::Json;

namespace {

// A whole number of milli-points from 0 to 2^32 - 1, written in points.
std::uint32_t MilliPoints(const Json::Value& value, const std::string_view what) {
    const double milli = data::Number(value, what) * 1000.0;
    if (!std::isfinite(milli) || milli < 0 || milli > 4'294'967'295.0 || milli != std::floor(milli)) {
        throw std::runtime_error(std::string{what} + " is not a whole number of milli-points from 0 to 2^32 - 1");
    }
    return static_cast<std::uint32_t>(milli);
}

double PositiveSeconds(const Json::Value& value, const std::string_view what) {
    const double seconds = data::Number(value, what);
    if (!std::isfinite(seconds) || !(seconds > 0)) throw std::runtime_error(std::string{what} + " is not a finite positive number");
    return seconds;
}

// A name: a string of 1 byte or more.
std::string Named(const Json::Value& value, const std::string_view what) {
    std::string name = data::String(value, what);
    if (name.empty()) throw std::runtime_error(std::string{what} + " is empty");
    return name;
}

MagazineRules ReadMagazine(const Json::ObjectView& json) {
    MagazineRules magazine;
    const std::uint64_t capacity = data::Unsigned(data::Member(json, "capacity"), "magazine.capacity");
    if (capacity < 1 || capacity > 4'294'967'295ULL) throw std::runtime_error("magazine.capacity is not a whole number from 1 to 2^32 - 1");
    magazine.capacity = static_cast<std::uint32_t>(capacity);
    magazine.reloadSeconds = PositiveSeconds(data::Member(json, "reload_seconds"), "magazine.reload_seconds");
    magazine.caliber = data::String(data::Member(json, "caliber"), "magazine.caliber");
    if (magazine.caliber.empty() || magazine.caliber.size() > kMaxCaliberBytes) throw std::runtime_error("magazine.caliber is 1 to 32 bytes");
    return magazine;
}

} // namespace

std::optional<std::vector<std::string>> ParseWeaponList(const std::string_view text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the weapon table");
        if (data::Integer(data::Member(json, "version"), "version") != 1) throw std::runtime_error("unsupported version");
        const auto weapons = data::Member(json, "weapons").AsArray();
        if (!weapons) throw std::runtime_error("weapons is not an array");
        std::vector<std::string> paths;
        for (const auto item : weapons.value()) {
            std::string path = data::ContentPath(item, "a weapon file");
            if (std::find(paths.begin(), paths.end(), path) != paths.end()) throw std::runtime_error("the table names '" + path + "' twice");
            paths.push_back(std::move(path));
        }
        if (paths.empty()) throw std::runtime_error("the table names no weapon");
        return paths;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

std::optional<WeaponDefinition> ParseWeapon(const std::string_view text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the weapon");
        if (data::Integer(data::Member(json, "version"), "version") != 2) throw std::runtime_error("unsupported version");
        const auto rules = data::AsObject(data::Member(json, "rules"), "rules");
        WeaponDefinition weapon;
        weapon.rules.shotDamage = MilliPoints(data::Member(rules, "shot_damage"), "shot_damage");
        weapon.rules.maximumShotDamage = MilliPoints(data::Member(rules, "maximum_shot_damage"), "maximum_shot_damage");
        weapon.rules.shotRange = data::Positive(data::Member(rules, "shot_range"), "shot_range");
        weapon.rules.cooldownSeconds = PositiveSeconds(data::Member(rules, "cooldown_seconds"), "cooldown_seconds");
        weapon.rules.hideSeconds = PositiveSeconds(data::Member(rules, "hide_seconds"), "hide_seconds");
        weapon.rules.drawSeconds = PositiveSeconds(data::Member(rules, "draw_seconds"), "draw_seconds");
        weapon.rules.automatic = data::Boolean(data::Member(rules, "automatic"), "automatic");
        if (data::HasMember(rules, "magazine")) weapon.rules.magazine = ReadMagazine(data::AsObject(data::Member(rules, "magazine"), "magazine"));
        if (data::HasMember(json, "third_person")) {
            const auto table = data::AsObject(data::Member(json, "third_person"), "third_person");
            data::OnlyMembers(table, {"hold", "rules", "shot_seconds"}, "third_person");
            ThirdPersonHold read;
            read.hold = Named(data::Member(table, "hold"), "third_person hold");
            if (data::HasMember(table, "rules")) read.rules = Named(data::Member(table, "rules"), "third_person rules");
            if (data::HasMember(table, "shot_seconds")) read.shotSeconds = PositiveSeconds(data::Member(table, "shot_seconds"), "third_person shot_seconds");
            weapon.thirdPerson = std::move(read);
        }
        weapon.viewmodel = data::ContentPath(data::Member(json, "viewmodel"), "viewmodel");
        if (data::HasMember(json, "world")) weapon.world = data::ContentPath(data::Member(json, "world"), "world");
        return weapon;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

} // namespace object_fps_pvp::sim
