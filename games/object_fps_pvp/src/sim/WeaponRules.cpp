#include "object_fps_pvp/sim/WeaponRules.hpp"

#include "data/FieldTable.hpp"
#include "data/JsonFields.hpp"
#include "sim/Records.hpp"

#include <algorithm>
#include <stdexcept>

namespace object_fps_pvp::sim {

namespace {

template <typename Fields>
using Table = data::FieldTable<Fields, data::NoTables>;

constexpr double kMost32 = 4'294'967'295.0;

// A damage, in points: at most three decimals, so whole milli-points.
data::NumberSpec Points(const std::string& at, const double initial) {
    return {.range = {.min = 0.0, .max = kMost32 / 1000.0}, .initial = initial,
            .refusal = at + " is not a whole number of milli-points from 0 to 2^32 - 1", .decimals = 3};
}
// A span of time, as a double.
data::NumberSpec Seconds(const std::string& at, const std::optional<double> initial = {}, std::optional<data::Words> help = {}) {
    return {.range = {.above = 0.0}, .initial = initial, .unit = "s", .refusal = at + " is not a finite positive number", .help = std::move(help)};
}

// A weapon file has always been read past the members it does not know, but in third_person (tools-data declaration 4.2).
constexpr auto kAnyOther = [](std::string_view, const GYO::Engine::Json::Value&) { return true; };

const Table<WeaponDefinition>& WeaponTable() {
    static const Table<WeaponDefinition> table = [] {
        const auto magazine = Table<MagazineRules>()
                                  .Integer("capacity", &MagazineRules::capacity, {"弾数", "Capacity"}, 10, {.min = 1.0, .max = kMost32},
                                           "rules.magazine.capacity is not a whole number from 1 to 2^32 - 1")
                                  .Number("reload_seconds", &MagazineRules::reloadSeconds, {"リロードの時間", "Reload time"},
                                          Seconds("rules.magazine.reload_seconds", 1.5))
                                  .Text("caliber", &MagazineRules::caliber, {"口径", "Caliber"},
                                        {.notEmpty = true, .maxBytes = kMaxCaliberBytes, .initial = "nail"})
                                  .Others(kAnyOther);
        const auto rules =
            Table<WeaponRules>()
                .Number("shot_damage", &WeaponRules::shotDamage, {"ダメージ", "Damage"}, Points("rules.shot_damage", 10.0))
                .Number("maximum_shot_damage", &WeaponRules::maximumShotDamage, {"最大ダメージ", "Greatest damage"},
                        Points("rules.maximum_shot_damage", 20.0))
                .Number("shot_range", &WeaponRules::shotRange, {"射程", "Range"}, {.range = {.above = 0.0}, .initial = 100.0, .unit = "m"})
                .Number("noise_metres", &WeaponRules::noiseMetres, {"銃声が届く距離", "How far a shot is heard"},
                        {.range = {.min = 0.0}, .initial = 15.0, .unit = "m", .refusal = "rules.noise_metres is below 0",
                         .help = data::Words{"0 なら誰にも聞こえません", "0: nobody hears it"}})
                .Number("cooldown_seconds", &WeaponRules::cooldownSeconds, {"次に撃てるまで", "Cooldown"}, Seconds("rules.cooldown_seconds", 0.5))
                .Number("hide_seconds", &WeaponRules::hideSeconds, {"しまう時間", "Time to put away"}, Seconds("rules.hide_seconds", 0.4))
                .Number("draw_seconds", &WeaponRules::drawSeconds, {"取り出す時間", "Time to take out"}, Seconds("rules.draw_seconds", 0.6))
                .Boolean("automatic", &WeaponRules::automatic, {"連射", "Automatic"}, false)
                .Group("magazine", &WeaponRules::magazine, {"弾倉", "Magazine"}, magazine)
                .Others(kAnyOther);
        const auto hold = Table<ThirdPersonHold>()
                              .Text("hold", &ThirdPersonHold::hold, {"持ち方", "Hold"}, {.notEmpty = true, .initial = "pistol"})
                              .Text("rules", &ThirdPersonHold::rules, {"専用のアニメーションルール", "Animation rules of its own"}, {.notEmpty = true})
                              .Number("shot_seconds", &ThirdPersonHold::shotSeconds, {"撃つ動きの長さ", "Length of the shot"},
                                      Seconds("third_person.shot_seconds", {}, data::Words{"未入力なら、共通の長さを使います", "If empty, the common length is used"}));
        const auto path = [](const GYO::Engine::Json::Value& value, const std::string& at, const data::NoTables&) { return data::ContentPath(value, at); };
        return Table<WeaponDefinition>()
            .Version(3)
            .Group("rules", &WeaponDefinition::rules, {"性能", "Rules"}, rules)
            .Group("third_person", &WeaponDefinition::thirdPerson, {"体での持ち方", "How the body holds it"}, hold)
            .Raw("viewmodel", &WeaponDefinition::viewmodel, {"手元のモデル", "First-person model"}, path)
            .Raw("world", &WeaponDefinition::world, {"体が持つモデル", "Third-person model"}, path)
            .Others(kAnyOther);
    }();
    return table;
}

} // namespace

data::ContentList WeaponFiles() { return {"weapons", {"武器", "Weapons"}, data::ListedFiles{"weapons/weapons.json", "weapons"}}; }

data::RecordNote WeaponRecord() {
    return {.files = WeaponFiles(), .titleOf = data::RecordNote::TitleOf{"items", "weapon"}, .fields = WeaponTable().Notes()};
}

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
        return WeaponTable().Read(data::AsObject(document.Root(), "the weapon"), {}, "the weapon");
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

} // namespace object_fps_pvp::sim
