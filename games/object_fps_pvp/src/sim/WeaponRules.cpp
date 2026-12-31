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

// A damage, in points: at most three decimals, so whole milli-points.
data::NumberSpec Points(const double initial) {
    return {.range = {.min = 0.0, .max = data::kMostUnsigned32 / 1000.0}, .initial = initial, .unit = "HP",
            .refusal = "is not a whole number of milli-points from 0 to 2^32 - 1", .decimals = 3};
}
// A span of time, as a double.
data::NumberSpec Seconds(const std::optional<double> initial = {}, std::optional<data::Words> help = {}) {
    return {.range = {.above = 0.0}, .initial = initial, .unit = "s", .refusal = "is not a finite positive number", .help = std::move(help)};
}

// A weapon file has always been read past the members it does not know, but in third_person (tools-data declaration 4.2).
const Table<WeaponDefinition>& WeaponTable() {
    static const Table<WeaponDefinition> table = [] {
        const auto magazine = Table<MagazineRules>()
                                  .Integer("capacity", &MagazineRules::capacity, {"弾数", "Capacity"}, 10, {.min = 1.0, .max = data::kMostUnsigned32})
                                  .Help({"弾倉に入る弾の数。この数を撃つと、リロードが必要です", "How many rounds it holds: after that many shots it is reloaded"})
                                  .Number("reload_seconds", &MagazineRules::reloadSeconds, {"リロードの時間", "Reload time"},
                                          Seconds(1.5))
                                  .Help({"リロードを始めてから、また撃てるようになるまで", "From the start of a reload until it can fire again"})
                                  .Text("caliber", &MagazineRules::caliber, {"口径", "Caliber"},
                                        {.notEmpty = true, .maxBytes = kMaxCaliberBytes, .initial = "nail"})
                                  .Help({"使う弾の種類。アイテムの「弾薬」の「口径」と同じ文字にすると、その弾薬でリロードできます。例：nail、rifle", "What ammunition it takes: the same letters as the caliber of the ammunition item. For example nail, rifle"})
                                  .Others(&data::AnyOther);
        const auto rules =
            Table<WeaponRules>()
                .Number("shot_damage", &WeaponRules::shotDamage, {"ダメージ", "Damage"}, Points(10.0))
                .Help({"1 発で減らす体力。当たった部位の倍率を掛けます", "How much HP one shot takes, times the part it hits"})
                .Number("maximum_shot_damage", &WeaponRules::maximumShotDamage, {"最大ダメージ", "Greatest damage"},
                        Points(20.0))
                .Help({"部位の倍率を掛けたあと、1 発でこれより多くは減りません", "One shot takes no more than this, once multiplied by the part it hits"})
                .Number("shot_range", &WeaponRules::shotRange, {"射程", "Range"}, {.range = {.above = 0.0}, .initial = 100.0, .unit = "m"})
                .Help({"弾が届く距離。これより遠くには当たりません", "How far a shot reaches: nothing farther away is hit"})
                .Number("noise_metres", &WeaponRules::noiseMetres, {"銃声が届く距離", "How far a shot is heard"},
                        {.range = {.min = 0.0}, .initial = 15.0, .unit = "m", .refusal = "is below 0",
                         .help = data::Words{"0 なら誰にも聞こえません", "0: nobody hears it"}})
                .Number("cooldown_seconds", &WeaponRules::cooldownSeconds, {"次に撃てるまで", "Cooldown"}, Seconds(0.5))
                .Help({"1 発撃ってから次の 1 発までの時間。短いほど速く撃てます", "From one shot to the next: the shorter, the faster it fires"})
                .Number("hide_seconds", &WeaponRules::hideSeconds, {"しまう時間", "Time to put away"}, Seconds(0.4))
                .Help({"ほかの武器に替えるとき、これをしまい終わるまで", "As another weapon is taken, how long this one takes to be put away"})
                .Number("draw_seconds", &WeaponRules::drawSeconds, {"取り出す時間", "Time to take out"}, Seconds(0.6))
                .Help({"手に取ってから、撃てるようになるまで", "From when it is taken in hand until it can fire"})
                .Boolean("automatic", &WeaponRules::automatic, {"連射", "Automatic"}, false)
                .Help({"入れると、押している間は撃ち続けます。切ると、1 回押すごとに 1 発です", "On: it keeps firing while the button is held. Off: one shot each press"})
                .Group("magazine", &WeaponRules::magazine, {"弾倉", "Magazine"}, magazine)
                .Help({"クリアすると、弾もリロードも要らない武器になります（素手など）", "Cleared, it needs no ammunition and no reload, as bare hands"})
                .Others(&data::AnyOther);
        const auto hold = Table<ThirdPersonHold>()
                              .Text("hold", &ThirdPersonHold::hold, {"持ち方", "Hold"}, {.notEmpty = true, .initial = "pistol"})
                              .Help({"ほかの人から見た構え方。pistol（片手の銃）、rifle（両手の銃）、unarmed（素手）、none（何も持たない）のどれか", "How others see it held. One of pistol (one hand), rifle (both hands), unarmed (bare hands), none (nothing)"})
                              .Text("rules", &ThirdPersonHold::rules, {"専用のアニメーションルール", "Animation rules of its own"}, {.notEmpty = true})
                              .Help({"この武器だけの動きを付けるときの、動きの設定の素材 ID。ふつうは空のままにします", "The asset id of its own animation rules, for a weapon that moves unlike the others. Usually left empty"})
                              .Number("shot_seconds", &ThirdPersonHold::shotSeconds, {"撃つ動きの長さ", "Length of the shot"},
                                      Seconds({}, data::Words{"未入力なら、共通の長さを使います", "If empty, the common length is used"}));
        const auto path = [](const GYO::Engine::Json::Value& value, const std::string& at, const data::NoTables&) { return data::ContentPath(value, at); };
        return Table<WeaponDefinition>()
            .Version(3)
            .Group("rules", &WeaponDefinition::rules, {"性能", "Rules"}, rules)
            .Help({"強さ、速さ、弾の数", "How strong and how fast it is, and its rounds"})
            .Group("third_person", &WeaponDefinition::thirdPerson, {"体での持ち方", "How the body holds it"}, hold)
            .Help({"ほかの人から見た、この武器の持ち方と動き", "How others see it held and fired"})
            .Raw("viewmodel", &WeaponDefinition::viewmodel, {"手元のモデル", "First-person model"}, path)
            .Help({"持っている本人に見えるモデル。まだここでは変えられません", "The model whoever holds it sees. Not changed here yet"})
            .Raw("world", &WeaponDefinition::world, {"体が持つモデル", "Third-person model"}, path)
            .Help({"ほかの人に見えるモデル。まだここでは変えられません", "The model the others see. Not changed here yet"})
            .Others(&data::AnyOther);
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

std::optional<WeaponDefinition> ParseWeapon(const std::string_view text, data::Refusal& refusal) {
    return data::ReadOrRefuse(refusal, [&] {
        const auto document = data::ParseDocument(text);
        return WeaponTable().Read(data::AsObject(document.Root(), "the weapon"), {}, "the weapon");
    });
}

std::optional<WeaponDefinition> ParseWeapon(const std::string_view text, std::string& error) {
    data::Refusal refusal;
    auto weapon = ParseWeapon(text, refusal);
    error = std::move(refusal.detail);
    return weapon;
}

} // namespace object_fps_pvp::sim
