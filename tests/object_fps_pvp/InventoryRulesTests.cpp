// The weapons, the items, the death and the search rules as their files say them (sim/WeaponRules.hpp, sim/ItemDefinition.hpp,
// sim/DeathRules.hpp, sim/SearchRules.hpp; inventory-i1 declaration 2.3, 2.6, 3.1): the shipped files read, and each thing a file may not
// say is refused, naming what was wrong.
#include <doctest/doctest.h>

#include "object_fps_pvp/sim/DeathRules.hpp"
#include "object_fps_pvp/sim/ItemDefinition.hpp"
#include "object_fps_pvp/sim/PlayerAnimation.hpp"
#include "object_fps_pvp/sim/SearchRules.hpp"
#include "object_fps_pvp/sim/WeaponRules.hpp"

#include <bit>
#include <cstdint>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {
using namespace object_fps_pvp::sim;

std::string ReadShipped(const std::string& path) {
    std::ifstream in(std::string(PVP_CONTENT_ROOT) + "/" + path, std::ios::binary);
    REQUIRE_MESSAGE(in.good(), path);
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

// A JSON object of the members given (a member whose text is empty is left out).
std::string Members(const std::vector<std::pair<std::string, std::string>>& members) {
    std::string text = "{";
    for (const auto& pair : members) {
        const auto& key = pair.first;
        const std::string& value = pair.second;
        if (value.empty()) continue;
        if (text.size() > 1) text += ", ";
        text += "\"" + key + "\": " + value;
    }
    return text + "}";
}

// A weapon file's magazine, each member's text (empty: left out).
struct MagazineText {
    std::string capacity = "12";
    std::string reloadSeconds = "1.5";
    std::string caliber = R"("nail")";
};
std::string Text(const MagazineText& m) {
    return Members({{"capacity", m.capacity}, {"reload_seconds", m.reloadSeconds}, {"caliber", m.caliber}});
}

// A third person: held as a pistol, its shot's span.
const std::string kNailerThirdPerson = R"({"hold": "pistol", "shot_seconds": 0.1666667})";

// A weapon file, each member's text (empty: left out); by default a pistol with a magazine.
struct WeaponText {
    std::string version = "3";
    std::string shotDamage = "25";
    std::string maximumShotDamage = "50";
    std::string shotRange = "100";
    std::string noiseMetres = "15";
    std::string cooldownSeconds = "0.16666666666666666";
    std::string hideSeconds = "0.367";
    std::string drawSeconds = "0.833";
    std::string automatic = "false";
    std::string magazine = Text(MagazineText{});
    std::string thirdPerson = kNailerThirdPerson;
    std::string viewmodel = R"("viewmodel/nailer_v2_viewmodel.json")";
    std::string world = R"("world/character.json")";
};
std::string Text(const WeaponText& w) {
    const std::string rules = Members({{"shot_damage", w.shotDamage},
                                       {"maximum_shot_damage", w.maximumShotDamage},
                                       {"shot_range", w.shotRange},
                                       {"noise_metres", w.noiseMetres},
                                       {"cooldown_seconds", w.cooldownSeconds},
                                       {"hide_seconds", w.hideSeconds},
                                       {"draw_seconds", w.drawSeconds},
                                       {"automatic", w.automatic},
                                       {"magazine", w.magazine}});
    return Members({{"version", w.version}, {"rules", rules}, {"third_person", w.thirdPerson}, {"viewmodel", w.viewmodel}, {"world", w.world}});
}

// An item file, each member's text (empty: left out); by default a weapon item.
struct ItemText {
    std::string version = "5";
    std::string id = R"("nailer_v2")";
    std::string name = R"({"line": "item.nailer_v2.name", "text": "ネイラー"})";
    std::string description = "";
    std::string slots = R"(["primary"])";
    std::string weapon = R"("nailer_v2/weapon.json")";
    std::string stack = "";
    std::string ammo = "";
    std::string container = "";
    std::string ground = R"({"size": [0.5, 0.1, 0.2]})";
    std::string look = "";
};
std::string Text(const ItemText& i) {
    return Members({{"version", i.version}, {"id", i.id}, {"name", i.name}, {"description", i.description}, {"slots", i.slots}, {"weapon", i.weapon},
                    {"stack", i.stack}, {"ammo", i.ammo}, {"container", i.container}, {"ground", i.ground}, {"look", i.look}});
}
// A { line, text } of the texts given.
std::string Line(const std::string& line, const std::string& text) { return R"({"line": ")" + line + R"(", "text": ")" + text + R"("})"; }

std::string Quoted(const std::string& text) { return "\"" + text + "\""; }

} // namespace

TEST_CASE("PvP weapons: the shipped weapon table and every weapon it lists read; a weapon file reads to what it says") {
    std::string error;
    const auto table = ParseWeaponList(ReadShipped("weapons/weapons.json"), error);
    REQUIRE_MESSAGE(table.has_value(), error);
    for (const std::string& path : *table) {
        CAPTURE(path);
        CHECK_MESSAGE(ParseWeapon(ReadShipped("weapons/" + path), error).has_value(), "[pvp-weapon-table-read] " << error);
    }
    // The values are the test's own text's: a shipped weapon's are its author's to change.
    const auto pistol = ParseWeapon(Text(WeaponText{}), error);
    REQUIRE_MESSAGE(pistol.has_value(), error);
    CHECK_MESSAGE(pistol->path.empty(), "[pvp-weapon-read] the path is the table's, not the file's");
    CHECK_MESSAGE(pistol->rules.shotDamage == 25'000U, "[pvp-weapon-read] points read as milli-points");
    CHECK_MESSAGE(pistol->rules.maximumShotDamage == 50'000U, "[pvp-weapon-read]");
    CHECK_MESSAGE(pistol->rules.shotRange == 100.0F, "[pvp-weapon-read]");
    CHECK_MESSAGE(pistol->rules.noiseMetres == 15.0F, "[pvp-weapon-read] how far it is heard");
    CHECK_MESSAGE(std::bit_cast<std::uint64_t>(pistol->rules.cooldownSeconds) == std::bit_cast<std::uint64_t>(1.0 / 6.0),
                  "[pvp-weapon-cooldown-bits] the cooldown is 1/6 to the bit");
    // Its third person: a hold, no rules of its own, its own shot span.
    REQUIRE_MESSAGE(pistol->thirdPerson.has_value(), "[pvp-weapon-third-person-read]");
    CHECK_MESSAGE(pistol->thirdPerson->hold == "pistol", "[pvp-weapon-third-person-read]");
    CHECK_MESSAGE(!pistol->thirdPerson->rules.has_value(), "[pvp-weapon-third-person-read]");
    CHECK_MESSAGE(pistol->thirdPerson->shotSeconds == std::optional<double>{0.1666667}, "[pvp-weapon-third-person-shot-seconds]");
    CHECK_MESSAGE(pistol->rules.hideSeconds == 0.367, "[pvp-weapon-switch-read]");
    CHECK_MESSAGE(pistol->rules.drawSeconds == 0.833, "[pvp-weapon-switch-read]");
    CHECK_MESSAGE(!pistol->rules.automatic, "[pvp-weapon-switch-read]");
    REQUIRE_MESSAGE(pistol->rules.magazine.has_value(), "[pvp-weapon-magazine-read]");
    CHECK_MESSAGE(pistol->rules.magazine->capacity == 12U, "[pvp-weapon-magazine-read]");
    CHECK_MESSAGE(pistol->rules.magazine->reloadSeconds == 1.5, "[pvp-weapon-magazine-read]");
    CHECK_MESSAGE(pistol->rules.magazine->caliber == "nail", "[pvp-weapon-magazine-read]");
    CHECK(pistol->viewmodel == "viewmodel/nailer_v2_viewmodel.json");
    CHECK_MESSAGE(pistol->world == std::optional<std::string>{"world/character.json"}, "[pvp-weapon-world-read]");
    // Another: automatic, another hold, other rounds.
    const auto rifle = ParseWeapon(Text(WeaponText{.automatic = "true",
                                                   .magazine = Text(MagazineText{.capacity = "30", .reloadSeconds = "2.0", .caliber = R"("rifle")"}),
                                                   .thirdPerson = R"({"hold": "rifle", "shot_seconds": 0.25})"}), error);
    REQUIRE_MESSAGE(rifle.has_value(), error);
    CHECK_MESSAGE(rifle->rules.automatic, "[pvp-weapon-automatic-read]");
    CHECK_MESSAGE(rifle->rules.magazine == (MagazineRules{30, 2.0, "rifle"}), "[pvp-weapon-magazine-read]");
    CHECK_MESSAGE(rifle->thirdPerson == (ThirdPersonHold{"rifle", std::nullopt, 0.25}), "[pvp-weapon-third-person-read]");
}

TEST_CASE("PvP weapons: a weapon table that is not version 1, not a list of paths, names one twice or none is refused") {
    const std::vector<std::pair<std::string, std::string>> refused = {
        {R"({"version": 2, "weapons": ["a/weapon.json"]})", "unsupported version"},
        {R"({"version": 1, "weapons": "a/weapon.json"})", "weapons is not an array"},
        {R"({"version": 1})", "missing member weapons"},
        {R"({"version": 1, "weapons": ["../a/weapon.json"]})", "a weapon file is not a path inside the content"},
        {R"({"version": 1, "weapons": ["/a/weapon.json"]})", "a weapon file is not a path inside the content"},
        {R"({"version": 1, "weapons": [5]})", "a weapon file"},
        {R"({"version": 1, "weapons": ["a/weapon.json", "a/weapon.json"]})", "names 'a/weapon.json' twice"},
        {R"({"version": 1, "weapons": []})", "names no weapon"},
    };
    for (const auto& pair : refused) {
        const auto& text = pair.first;
        const std::string& named = pair.second;
        CAPTURE(text);
        std::string error;
        CHECK_FALSE_MESSAGE(ParseWeaponList(text, error).has_value(), "[pvp-weapon-table-refused] " << text);
        CHECK_MESSAGE(error.find(named) != std::string::npos, "[pvp-weapon-table-refused] " << error << " names " << named);
    }
    std::string error;
    const auto two = ParseWeaponList(R"({"version": 1, "weapons": ["b/weapon.json", "a/weapon.json"]})", error);
    REQUIRE_MESSAGE(two.has_value(), error);
    CHECK_MESSAGE(*two == (std::vector<std::string>{"b/weapon.json", "a/weapon.json"}), "[pvp-weapon-table-order] in the table's order");
}

TEST_CASE("PvP weapons: a weapon without a magazine reads as one; without a world it reads; without a viewmodel it does not") {
    std::string error;
    const auto bare = ParseWeapon(Text(WeaponText{.magazine = ""}), error);
    REQUIRE_MESSAGE(bare.has_value(), "[pvp-weapon-no-magazine] " << error);
    CHECK_MESSAGE(!bare->rules.magazine.has_value(), "[pvp-weapon-no-magazine] no magazine, not a default one");
    CHECK(bare->rules.shotDamage == 25'000U);
    const auto unseen = ParseWeapon(Text(WeaponText{.world = ""}), error);
    REQUIRE_MESSAGE(unseen.has_value(), "[pvp-weapon-world-optional] " << error);
    CHECK_MESSAGE(!unseen->world.has_value(), "[pvp-weapon-world-optional]");
    CHECK_FALSE_MESSAGE(ParseWeapon(Text(WeaponText{.viewmodel = ""}), error).has_value(), "[pvp-weapon-viewmodel-required]");
    CHECK_MESSAGE(error.find("viewmodel") != std::string::npos, "[pvp-weapon-viewmodel-required] " << error);
    // Whole milli-points: 25.5 points are 25500.
    const auto half = ParseWeapon(Text(WeaponText{.shotDamage = "25.5", .maximumShotDamage = "0"}), error);
    REQUIRE_MESSAGE(half.has_value(), error);
    CHECK_MESSAGE(half->rules.shotDamage == 25'500U, "[pvp-weapon-milli-points]");
    CHECK(half->rules.maximumShotDamage == 0U);
    // By the number and not by its thousandfold, which is off a whole number for these: 1.001 * 1000 is below 1001, 16.1 *
    // 1000 above 16100.
    const auto thousandths = ParseWeapon(Text(WeaponText{.shotDamage = "1.001", .maximumShotDamage = "16.1"}), error);
    REQUIRE_MESSAGE(thousandths.has_value(), "[pvp-weapon-milli-points] " << error);
    CHECK_MESSAGE(thousandths->rules.shotDamage == 1'001U, "[pvp-weapon-milli-points]");
    CHECK_MESSAGE(thousandths->rules.maximumShotDamage == 16'100U, "[pvp-weapon-milli-points]");
    // Without third_person: it holds nothing; any hold (which holds there are is the character's), rules of its own, no
    // shot span.
    const auto plain = ParseWeapon(Text(WeaponText{.thirdPerson = ""}), error);
    REQUIRE_MESSAGE(plain.has_value(), "[pvp-weapon-third-person-optional] " << error);
    CHECK_MESSAGE(!plain->thirdPerson.has_value(), "[pvp-weapon-third-person-optional]");
    const auto bow = ParseWeapon(Text(WeaponText{.thirdPerson = R"({"hold": "bow", "rules": "test.bow_rules"})"}), error);
    REQUIRE_MESSAGE(bow.has_value(), error);
    CHECK_MESSAGE(bow->thirdPerson == (ThirdPersonHold{"bow", "test.bow_rules", std::nullopt}), "[pvp-weapon-third-person-rules]");
    // A magazine of one round.
    const auto one = ParseWeapon(Text(WeaponText{.magazine = Text(MagazineText{.capacity = "1"})}), error);
    REQUIRE_MESSAGE(one.has_value(), error);
    CHECK_MESSAGE(one->rules.magazine->capacity == 1U, "[pvp-weapon-capacity-least]");
}

TEST_CASE("PvP weapons: each thing a weapon file may not say is refused, naming it") {
    const std::string long33 = Quoted(std::string(33, 'c'));
    const std::vector<std::pair<WeaponText, std::string>> refused = {
        {WeaponText{.version = "2"}, "unsupported version"},
        {WeaponText{.version = "4"}, "unsupported version"},
        {WeaponText{.shotDamage = ""}, "missing member shot_damage"},
        {WeaponText{.maximumShotDamage = ""}, "missing member maximum_shot_damage"},
        {WeaponText{.shotRange = ""}, "missing member shot_range"},
        {WeaponText{.noiseMetres = ""}, "missing member noise_metres"},
        {WeaponText{.noiseMetres = "-1"}, "noise_metres is below 0"},
        {WeaponText{.noiseMetres = R"("loud")"}, "noise_metres"},
        {WeaponText{.cooldownSeconds = ""}, "missing member cooldown_seconds"},
        {WeaponText{.hideSeconds = ""}, "missing member hide_seconds"},
        {WeaponText{.drawSeconds = ""}, "missing member draw_seconds"},
        {WeaponText{.automatic = ""}, "missing member automatic"},
        {WeaponText{.hideSeconds = "0"}, "hide_seconds is not a finite positive number"},
        {WeaponText{.hideSeconds = "-0.1"}, "hide_seconds is not a finite positive number"},
        {WeaponText{.drawSeconds = "0"}, "draw_seconds is not a finite positive number"},
        {WeaponText{.drawSeconds = R"("slow")"}, "draw_seconds"},
        {WeaponText{.automatic = "1"}, "automatic"},
        {WeaponText{.automatic = R"("true")"}, "automatic"},
        {WeaponText{.shotDamage = R"("25")"}, "shot_damage"},
        {WeaponText{.shotDamage = "25.0005"}, "shot_damage is not a whole number of milli-points"},
        {WeaponText{.shotDamage = "0.043000000000000003"}, "shot_damage is not a whole number of milli-points"},  // times 1000 it is 43
        {WeaponText{.shotDamage = "-1"}, "shot_damage is not a whole number of milli-points"},
        {WeaponText{.maximumShotDamage = "4294967.296"}, "maximum_shot_damage is not a whole number of milli-points"},
        {WeaponText{.shotRange = "0"}, "shot_range is not a finite positive number"},
        {WeaponText{.shotRange = "-3"}, "shot_range is not a finite positive number"},
        {WeaponText{.cooldownSeconds = "0"}, "cooldown_seconds is not a finite positive number"},
        {WeaponText{.cooldownSeconds = "-0.5"}, "cooldown_seconds is not a finite positive number"},
        {WeaponText{.cooldownSeconds = R"("fast")"}, "cooldown_seconds"},
        {WeaponText{.thirdPerson = "1"}, "third_person"},
        {WeaponText{.thirdPerson = R"({"shot_seconds": 0.5})"}, "missing member hold"},
        {WeaponText{.thirdPerson = R"({"hold": 5})"}, "third_person.hold"},
        {WeaponText{.thirdPerson = R"({"hold": ""})"}, "third_person.hold is empty"},
        {WeaponText{.thirdPerson = R"({"hold": "pistol", "rules": 3})"}, "third_person.rules"},
        {WeaponText{.thirdPerson = R"({"hold": "pistol", "rules": ""})"}, "third_person.rules is empty"},
        {WeaponText{.thirdPerson = R"({"hold": "pistol", "shot_seconds": 0})"}, "third_person.shot_seconds is not a finite positive number"},
        {WeaponText{.thirdPerson = R"({"hold": "pistol", "shot_seconds": -0.5})"}, "third_person.shot_seconds is not a finite positive number"},
        {WeaponText{.thirdPerson = R"({"hold": "pistol", "shot_seconds": "fast"})"}, "third_person.shot_seconds"},
        {WeaponText{.thirdPerson = R"({"hold": "pistol", "rule": "test.rules"})"}, "third_person takes no 'rule'"},
        {WeaponText{.magazine = "12"}, "magazine"},
        {WeaponText{.magazine = Text(MagazineText{.capacity = ""})}, "missing member capacity"},
        {WeaponText{.magazine = Text(MagazineText{.reloadSeconds = ""})}, "missing member reload_seconds"},
        {WeaponText{.magazine = Text(MagazineText{.caliber = ""})}, "missing member caliber"},
        {WeaponText{.magazine = Text(MagazineText{.capacity = "0"})}, "magazine.capacity is not a whole number from 1"},
        {WeaponText{.magazine = Text(MagazineText{.capacity = "1.5"})}, "magazine.capacity"},
        {WeaponText{.magazine = Text(MagazineText{.capacity = "4294967296"})}, "magazine.capacity is not a whole number from 1"},
        {WeaponText{.magazine = Text(MagazineText{.reloadSeconds = "0"})}, "magazine.reload_seconds is not a finite positive number"},
        {WeaponText{.magazine = Text(MagazineText{.reloadSeconds = "-1"})}, "magazine.reload_seconds is not a finite positive number"},
        {WeaponText{.magazine = Text(MagazineText{.caliber = R"("")"})}, "magazine.caliber is 1 to 32 bytes"},
        {WeaponText{.magazine = Text(MagazineText{.caliber = long33})}, "magazine.caliber is 1 to 32 bytes"},
        {WeaponText{.magazine = Text(MagazineText{.caliber = "7"})}, "magazine.caliber"},
        {WeaponText{.viewmodel = R"("../viewmodel.json")"}, "viewmodel is not a path inside the content"},
        {WeaponText{.world = R"("world//character.json")"}, "world is not a path inside the content"},
        {WeaponText{.world = R"("C:/character.json")"}, "world is not a path inside the content"},
    };
    for (const auto& pair : refused) {
        const auto& weapon = pair.first;
        const std::string& named = pair.second;
        const std::string text = Text(weapon);
        CAPTURE(text);
        std::string error;
        CHECK_FALSE_MESSAGE(ParseWeapon(text, error).has_value(), "[pvp-weapon-refused] " << text);
        CHECK_MESSAGE(error.find(named) != std::string::npos, "[pvp-weapon-refused] " << error << " names " << named);
    }
    // A caliber of 32 bytes is the longest.
    std::string error;
    CHECK_MESSAGE(ParseWeapon(Text(WeaponText{.magazine = Text(MagazineText{.caliber = Quoted(std::string(32, 'c'))})}), error).has_value(),
                  "[pvp-weapon-caliber-longest] " << error);
}

TEST_CASE("PvP items: the shipped item table and every item it lists read; an item file reads to what it says") {
    std::string error;
    const auto table = ParseItemList(ReadShipped("items/items.json"), error);
    REQUIRE_MESSAGE(table.has_value(), error);
    for (const std::string& path : *table) {
        CAPTURE(path);
        const auto item = ParseItem(ReadShipped("items/" + path), error);
        REQUIRE_MESSAGE(item.has_value(), "[pvp-item-table-read] " << error);
        const auto look = ParseItemLook(ReadShipped("items/" + path), error);
        REQUIRE_MESSAGE(look.has_value(), "[pvp-item-look-read] " << error);
        CHECK_MESSAGE(look->id == item->id, "[pvp-item-look-read]");
    }
    // The values are the test's own text's: a shipped item's are its author's to change. A weapon:
    const auto gun = ParseItem(Text(ItemText{.slots = R"(["weapon", "pocket", "pack"])"}), error);
    REQUIRE_MESSAGE(gun.has_value(), error);
    CHECK(gun->id == "nailer_v2");
    CHECK_MESSAGE(gun->name == (ItemLine{"item.nailer_v2.name", "ネイラー"}), "[pvp-item-name-read]");
    CHECK_MESSAGE(!gun->description.has_value(), "[pvp-item-description-read] none written");
    CHECK(gun->slots == (std::vector<std::string>{"weapon", "pocket", "pack"}));
    CHECK_MESSAGE(gun->container.empty(), "[pvp-item-container-read] not a container");
    CHECK_MESSAGE(gun->weaponPath == std::optional<std::string>{"nailer_v2/weapon.json"}, "[pvp-item-read]");
    CHECK_MESSAGE(!gun->weapon.has_value(), "[pvp-item-read] the weapon's index is the content's to resolve");
    CHECK(!gun->stack.has_value());
    CHECK(!gun->ammoCaliber.has_value());
    // Rounds:
    const auto ammo = ParseItem(Text(ItemText{.id = R"("box")", .slots = R"(["pocket", "pack"])", .weapon = "", .stack = "60",
                                              .ammo = R"({"caliber": "nail"})"}), error);
    REQUIRE_MESSAGE(ammo.has_value(), error);
    CHECK(ammo->id == "box");
    CHECK(!ammo->weaponPath.has_value());
    CHECK_MESSAGE(ammo->stack == std::optional<std::uint32_t>{60}, "[pvp-item-stack-read]");
    CHECK_MESSAGE(ammo->ammoCaliber == std::optional<std::string>{"nail"}, "[pvp-item-ammo-read]");
    // A backpack:
    const auto pack = ParseItem(Text(ItemText{.slots = R"(["backpack", "pocket"])", .weapon = "",
                                              .container = R"([{"name": "pack_1", "kind": "pack"}, {"name": "pack_2", "kind": "pack"}])"}), error);
    REQUIRE_MESSAGE(pack.has_value(), error);
    CHECK_MESSAGE(pack->container == (std::vector<EquipmentSlot>{{"pack_1", "pack"}, {"pack_2", "pack"}}), "[pvp-item-container-read] its slots in order");
}

TEST_CASE("PvP items: an item table that is not version 1, not a list of paths, names one twice or none is refused") {
    const std::vector<std::pair<std::string, std::string>> refused = {
        {R"({"version": 2, "items": ["a/item.json"]})", "unsupported version"},
        {R"({"version": 1, "items": {}})", "items is not an array"},
        {R"({"version": 1, "items": ["a/../item.json"]})", "an item file is not a path inside the content"},
        {R"({"version": 1, "items": [true]})", "an item file"},
        {R"({"version": 1, "items": ["a/item.json", "b/item.json", "a/item.json"]})", "names 'a/item.json' twice"},
        {R"({"version": 1, "items": []})", "names no item"},
    };
    for (const auto& pair : refused) {
        const auto& text = pair.first;
        const std::string& named = pair.second;
        CAPTURE(text);
        std::string error;
        CHECK_FALSE_MESSAGE(ParseItemList(text, error).has_value(), "[pvp-item-table-refused] " << text);
        CHECK_MESSAGE(error.find(named) != std::string::npos, "[pvp-item-table-refused] " << error << " names " << named);
    }
}

TEST_CASE("PvP items: each thing an item file may not say is refused, naming it") {
    const std::string ammo = R"({"caliber": "nail"})";
    const std::vector<std::pair<ItemText, std::string>> refused = {
        // Version 5 only (effects declaration: use and the look's icon came in it).
        {ItemText{.version = "2"}, "unsupported version"},
        {ItemText{.version = "3"}, "unsupported version"},
        {ItemText{.version = "4"}, "unsupported version"},
        {ItemText{.id = ""}, "missing member id"},
        {ItemText{.id = R"("")"}, "id is 1 to 64 bytes"},
        {ItemText{.id = Quoted(std::string(65, 'i'))}, "id is 1 to 64 bytes"},
        {ItemText{.id = "3"}, "id"},
        // What it reads as: a line and a text, each not empty and not too long; a description the same, its text longer.
        {ItemText{.name = ""}, "missing member name"},
        {ItemText{.name = R"("釘")"}, "name"},
        {ItemText{.name = R"({"text": "釘"})"}, "missing member line"},
        {ItemText{.name = R"({"line": "item.a.name"})"}, "missing member text"},
        {ItemText{.name = R"({"line": "item.a.name", "text": "釘", "color": [1, 1, 1]})"}, "color"},
        {ItemText{.name = Line("", "釘")}, "name.line is 1 to 96 bytes"},
        {ItemText{.name = Line(std::string(97, 'l'), "釘")}, "name.line is 1 to 96 bytes"},
        {ItemText{.name = Line("item.a.name", "")}, "name.text is 1 to 128 bytes"},
        {ItemText{.name = Line("item.a.name", std::string(129, 't'))}, "name.text is 1 to 128 bytes"},
        {ItemText{.description = R"({"line": "item.a.description"})"}, "missing member text"},
        {ItemText{.description = Line("item.a.description", "")}, "description.text is 1 to 1024 bytes"},
        {ItemText{.description = Line("item.a.description", std::string(1025, 't'))}, "description.text is 1 to 1024 bytes"},
        {ItemText{.description = Line(std::string(97, 'l'), "d")}, "description.line is 1 to 96 bytes"},
        {ItemText{.slots = ""}, "missing member slots"},
        {ItemText{.slots = R"("primary")"}, "slots is not an array"},
        {ItemText{.slots = "[]"}, "slots names no kind"},
        {ItemText{.slots = R"(["primary", ""])"}, "slots[1] is 1 to 32 bytes"},
        {ItemText{.slots = "[" + Quoted(std::string(33, 'k')) + "]"}, "slots[0] is 1 to 32 bytes"},
        {ItemText{.slots = "[1]"}, "slots[0]"},
        {ItemText{.weapon = R"("../nailer_v2/weapon.json")"}, "weapon is not a path inside the content"},
        {ItemText{.weapon = "", .stack = "0"}, "stack is not a whole number from 1"},
        {ItemText{.weapon = "", .stack = "-1"}, "stack"},
        {ItemText{.weapon = "", .stack = "2.5"}, "stack"},
        {ItemText{.weapon = "", .stack = "4294967296"}, "stack is not a whole number from 1"},
        {ItemText{.weapon = "", .stack = "60", .ammo = R"("nail")"}, "ammo"},
        {ItemText{.weapon = "", .stack = "60", .ammo = "{}"}, "missing member caliber"},
        {ItemText{.weapon = "", .stack = "60", .ammo = R"({"caliber": ""})"}, "ammo.caliber is 1 to 32 bytes"},
        {ItemText{.weapon = "", .stack = "60", .ammo = R"({"caliber": )" + Quoted(std::string(33, 'c')) + "}"}, "ammo.caliber is 1 to 32 bytes"},
        {ItemText{.weapon = "", .ammo = ammo}, "ammo without stack"},
        {ItemText{.stack = "1"}, "weapon with stack"},
        // How it lies on the ground (inventory-i2 declaration 4.2): required, a positive box and nothing else (its colour is
        // the look's).
        {ItemText{.ground = ""}, "missing member ground"},
        {ItemText{.ground = R"({"size": [0.5, 0, 0.2]})"}, "ground.size is not three positive numbers"},
        {ItemText{.ground = R"({"size": [0.5, 0.1]})"}, "ground.size"},
        {ItemText{.ground = R"({"size": [0.5, 0.1, 0.2], "color": [0.5, 0.5, 0.5]})"}, "color"},
        {ItemText{.ground = R"({"size": [0.5, 0.1, 0.2], "mass": 1})"}, "mass"},
        // The slots inside it (inventory-i4-data declaration 4.1): a list of slots as a character's, not empty, not on a
        // stack.
        {ItemText{.weapon = "", .container = R"({"name": "pack_1", "kind": "pack"})"}, "container is not an array"},
        {ItemText{.weapon = "", .container = "[]"}, "container names no slot"},
        {ItemText{.weapon = "", .container = R"(["pack_1"])"}, "container[0]"},
        {ItemText{.weapon = "", .container = R"([{"name": "pack_1"}])"}, "missing member kind"},
        {ItemText{.weapon = "", .container = R"([{"kind": "pack"}])"}, "missing member name"},
        {ItemText{.weapon = "", .container = R"([{"name": "pack_1", "kind": "pack"}, {"kind": "pack"}])"}, "missing member name in container[1]"},
        {ItemText{.weapon = "", .container = R"([{"name": "pack_1", "kind": "pack", "size": 2}])"}, "size"},
        {ItemText{.weapon = "", .container = R"([{"name": "pack_1", "kind": "pack", "wield": true}])"}, "container[0] takes no 'wield'"},
        {ItemText{.weapon = "", .container = R"([{"name": "pack_1", "kind": "pack", "wear": true}])"}, "container[0] takes no 'wear'"},
        {ItemText{.weapon = "", .container = R"([{"name": "", "kind": "pack"}])"}, "container[0].name is 1 to 32 bytes"},
        {ItemText{.weapon = "", .container = R"([{"name": "pack_1", "kind": ""}])"}, "container[0].kind is 1 to 32 bytes"},
        {ItemText{.weapon = "", .container = R"([{"name": ")" + std::string(33, 'n') + R"(", "kind": "pack"}])"},
         "container[0].name is 1 to 32 bytes"},
        {ItemText{.weapon = "", .container = R"([{"name": "pack_1", "kind": ")" + std::string(33, 'k') + R"("}])"},
         "container[0].kind is 1 to 32 bytes"},
        {ItemText{.weapon = "", .container = R"([{"name": "pack_1", "kind": "pack"}, {"name": "pack_1", "kind": "pocket"}])"},
         "container: two are named 'pack_1'"},
        {ItemText{.weapon = "", .stack = "60", .container = R"([{"name": "pack_1", "kind": "pack"}])"}, "container with stack"},
    };
    for (const auto& pair : refused) {
        const auto& item = pair.first;
        const std::string& named = pair.second;
        const std::string text = Text(item);
        CAPTURE(text);
        std::string error;
        CHECK_FALSE_MESSAGE(ParseItem(text, error).has_value(), "[pvp-item-refused] " << text);
        CHECK_MESSAGE(error.find(named) != std::string::npos, "[pvp-item-refused] " << error << " names " << named);
    }
    // Which of a list lacks it, to the end of what is said.
    std::string error;
    CHECK_FALSE(ParseItem(Text(ItemText{.weapon = "", .container = R"([{"kind": "pack"}])"}), error).has_value());
    CHECK_MESSAGE(error == "missing member name in container[0]", "[pvp-item-refused] " << error);
    // What an item may be: an id of 64 bytes, kinds of 32, a stack of one without ammo, several kinds, nothing but slots.
    CHECK_MESSAGE(ParseItem(Text(ItemText{.id = Quoted(std::string(64, 'i'))}), error).has_value(), "[pvp-item-id-longest] " << error);
    CHECK_MESSAGE(ParseItem(Text(ItemText{.slots = "[" + Quoted(std::string(32, 'k')) + "]"}), error).has_value(), "[pvp-item-kind-longest] " << error);
    const auto single = ParseItem(Text(ItemText{.weapon = "", .stack = "1"}), error);
    REQUIRE_MESSAGE(single.has_value(), error);
    CHECK_MESSAGE(single->stack == std::optional<std::uint32_t>{1}, "[pvp-item-stack-least] a stack without ammo");
    CHECK(!single->ammoCaliber.has_value());
    const auto both = ParseItem(Text(ItemText{.slots = R"(["primary", "secondary"])"}), error);
    REQUIRE_MESSAGE(both.has_value(), error);
    CHECK_MESSAGE(both->slots == (std::vector<std::string>{"primary", "secondary"}), "[pvp-item-slots-read] in order");
    const auto plain = ParseItem(Text(ItemText{.weapon = ""}), error);
    REQUIRE_MESSAGE(plain.has_value(), error);
    CHECK(!plain->weaponPath.has_value());
    CHECK(!plain->stack.has_value());
    CHECK_MESSAGE(plain->container.empty(), "[pvp-item-container-read] without container, not a container");
    // The longest line and texts read; a description reads as written.
    CHECK_MESSAGE(ParseItem(Text(ItemText{.name = Line(std::string(96, 'l'), std::string(128, 't'))}), error).has_value(), "[pvp-item-name-longest] " << error);
    // The line ids the editor makes of the longest item id.
    const std::string longestId(64, 'i');
    const auto made = ParseItem(Text(ItemText{.id = Quoted(longestId), .name = Line("item." + longestId + ".name", "n"),
                                              .description = Line("item." + longestId + ".description", "d")}), error);
    CHECK_MESSAGE(made.has_value(), "[pvp-item-line-of-longest-id] " << error);
    const auto described = ParseItem(Text(ItemText{.description = Line("item.nailer_v2.description", std::string(1024, 't'))}), error);
    REQUIRE_MESSAGE(described.has_value(), "[pvp-item-description-read] " << error);
    CHECK_MESSAGE(described->description == (ItemLine{"item.nailer_v2.description", std::string(1024, 't')}), "[pvp-item-description-read]");
    // A container: its slots in order, each name and kind of up to 32 bytes; an item may go in a container's slot and
    // be one (the kinds alone say what nests).
    const std::string longest(32, 'n');
    const auto container = ParseItem(Text(ItemText{.slots = R"(["backpack", "pack"])", .weapon = "",
                                                   .container = R"([{"name": "pack_1", "kind": "pack"}, {"name": ")" + longest + R"(", "kind": ")" + longest + R"("}])"}),
                                     error);
    REQUIRE_MESSAGE(container.has_value(), error);
    CHECK_MESSAGE(container->container == (std::vector<EquipmentSlot>{{"pack_1", "pack"}, {longest, longest}}), "[pvp-item-container-read]");
    // A member no item file has (a misspelt one) is refused by both readers: each reads its part of the one schema.
    {
        std::string misspelt = Text(ItemText{});
        misspelt.insert(1, R"("lok": {"color": [1, 1, 1]}, )");
        CHECK_FALSE_MESSAGE(ParseItem(misspelt, error).has_value(), "[pvp-item-unknown-member] " << misspelt);
        CHECK_MESSAGE(error.find("lok") != std::string::npos, "[pvp-item-unknown-member] " << error);
        CHECK_FALSE_MESSAGE(ParseItemLook(misspelt, error).has_value(), "[pvp-item-unknown-member] the look's reader");
        CHECK_MESSAGE(error.find("lok") != std::string::npos, "[pvp-item-unknown-member] " << error);
    }
    // The look is not the definition's (focus-card declaration 3.1): the same file with another look or none reads the
    // same definition.
    const auto looked = ParseItem(Text(ItemText{.look = R"({"color": [0, 0.25, 1]})"}), error);
    REQUIRE_MESSAGE(looked.has_value(), error);
    CHECK_MESSAGE(*looked == *ParseItem(Text(ItemText{}), error), "[pvp-item-look-apart] the definition does not hold the look");
}

TEST_CASE("PvP items: an item file's look reads its id and colour, mid grey without; what it may not say is refused") {
    std::string error;
    // The colour is optional (required-assets review G9): without it (or without look), mid grey; with it, as written.
    const auto grey = ParseItemLook(Text(ItemText{}), error);
    REQUIRE_MESSAGE(grey.has_value(), error);
    CHECK_MESSAGE(grey->id == "nailer_v2", "[pvp-item-look-read] whose look");
    CHECK_MESSAGE((grey->color.x == 0.5F && grey->color.y == 0.5F && grey->color.z == 0.5F), "[pvp-item-look-color-default]");
    const auto bare = ParseItemLook(Text(ItemText{.look = "{}"}), error);
    REQUIRE_MESSAGE(bare.has_value(), error);
    CHECK_MESSAGE((bare->color.x == 0.5F && bare->color.y == 0.5F && bare->color.z == 0.5F), "[pvp-item-look-color-default] an empty look");
    const auto coloured = ParseItemLook(Text(ItemText{.look = R"({"color": [0, 0.25, 1]})"}), error);
    REQUIRE_MESSAGE(coloured.has_value(), error);
    CHECK_MESSAGE((coloured->color.x == 0.0F && coloured->color.y == 0.25F && coloured->color.z == 1.0F), "[pvp-item-look-color-read]");
    CHECK_MESSAGE(coloured->id == "nailer_v2", "[pvp-item-look-read]");
    const std::vector<std::pair<ItemText, std::string>> refused = {
        {ItemText{.version = "3"}, "unsupported version"},
        {ItemText{.id = R"("")"}, "id is 1 to 64 bytes"},
        {ItemText{.look = R"("grey")"}, "look"},
        {ItemText{.look = R"({"color": [0.5, 1.5, 0.5]})"}, "a look.color channel is not 0 to 1"},
        {ItemText{.look = R"({"color": [-0.1, 0.5, 0.5]})"}, "a look.color channel is not 0 to 1"},
        {ItemText{.look = R"({"color": [0.5, 0.5]})"}, "look.color"},
        {ItemText{.look = R"({"color": [0.5, 0.5, 0.5], "icon": ""})"}, "icon"},
    };
    for (const auto& [item, named] : refused) {
        const std::string text = Text(item);
        CAPTURE(text);
        CHECK_FALSE_MESSAGE(ParseItemLook(text, error).has_value(), "[pvp-item-look-refused] " << text);
        CHECK_MESSAGE(error.find(named) != std::string::npos, "[pvp-item-look-refused] " << error << " names " << named);
    }
}

TEST_CASE("PvP weapons and items: a file's every member reads to the bit as it did before its fields became a table") {
    // Recorded with the readers there were before (tools-data declaration K-4): not to be written again.
    std::string error;
    const auto weapon = ParseWeapon(R"({"version": 3, "rules": {"shot_damage": 12.5, "maximum_shot_damage": 4294967.295, "shot_range": 0.1,
        "noise_metres": 0.1, "cooldown_seconds": 0.16666666666666666, "hide_seconds": 1e-300, "draw_seconds": 0.833, "automatic": true,
        "magazine": {"capacity": 4294967295, "reload_seconds": 1.7000000000000002, "caliber": "nail_9"}},
        "third_person": {"hold": "pistol", "rules": "a.b", "shot_seconds": 0.1666667}, "viewmodel": "viewmodel/v.json", "world": "world/c.json"})", error);
    REQUIRE_MESSAGE(weapon.has_value(), error);
    CHECK_MESSAGE(weapon->rules == (WeaponRules{12'500U, 4'294'967'295U, std::bit_cast<float>(0x3dcccccdU), std::bit_cast<float>(0x3dcccccdU), std::bit_cast<double>(0x3fc5555555555555ULL),
                                                std::bit_cast<double>(0x01a56e1fc2f8f359ULL), std::bit_cast<double>(0x3feaa7ef9db22d0eULL), true,
                                                MagazineRules{4'294'967'295U, std::bit_cast<double>(0x3ffb333333333334ULL), "nail_9"}}),
                  "[pvp-read-kept] the weapon's rules");
    CHECK_MESSAGE(weapon->thirdPerson == (ThirdPersonHold{"pistol", "a.b", std::bit_cast<double>(0x3fc555559cea86f2ULL)}), "[pvp-read-kept] its hold");
    CHECK_MESSAGE((weapon->viewmodel == "viewmodel/v.json" && weapon->world == "world/c.json"), "[pvp-read-kept] its models");

    const std::string named = R"({"version": 5, "id": "a_1", "name": {"line": "item.a.name", "text": "釘 A"}, "slots": ["b", "a", "b"], )";
    const std::string shaped = R"("ground": {"size": [0.1, 1e-30, 3]}, "look": {"color": [0, 0.1, 1]}})";
    ItemDefinition kept;
    kept.id = "a_1";
    kept.name = {"item.a.name", "釘 A"};
    kept.slots = {"b", "a", "b"};
    kept.ground.size = {std::bit_cast<float>(0x3dcccccdU), std::bit_cast<float>(0x0da24260U), 3.0F};
    ItemDefinition gun = kept;
    gun.description = ItemLine{"d", "t"};
    gun.weaponPath = "x/w.json";
    CHECK_MESSAGE(ParseItem(named + R"("description": {"line": "d", "text": "t"}, "weapon": "x/w.json", )" + shaped, error) == gun, "[pvp-read-kept] a gun " << error);
    ItemDefinition box = kept;
    box.stack = 4'294'967'295U;
    box.ammoCaliber = "nail_9";
    CHECK_MESSAGE(ParseItem(named + R"("stack": 4294967295, "ammo": {"caliber": "nail_9"}, )" + shaped, error) == box, "[pvp-read-kept] a box " << error);
    ItemDefinition pack = kept;
    pack.container = {{"p2", "K"}, {"p1", "k"}};
    const std::string packed = named + R"("container": [{"name": "p2", "kind": "K"}, {"kind": "k", "name": "p1"}], )" + shaped;
    CHECK_MESSAGE(ParseItem(packed, error) == pack, "[pvp-read-kept] a pack " << error);
    CHECK_MESSAGE(ParseItemLook(packed, error) == (ItemLook{"a_1", {0.0F, std::bit_cast<float>(0x3dcccccdU), 1.0F}}), "[pvp-read-kept] its look " << error);
}

TEST_CASE("PvP weapons and items: a member the game has no use for is passed by where it always was, and changes nothing read") {
    std::string error;
    const auto weapon = [&error](const std::string& root, const std::string& rules, const std::string& magazine) {
        return ParseWeapon(R"({"version": 3, )" + root + R"("rules": {)" + rules + R"("shot_damage": 1, "maximum_shot_damage": 2,
            "shot_range": 3, "noise_metres": 0, "cooldown_seconds": 4, "hide_seconds": 5, "draw_seconds": 6, "automatic": false, "magazine": {)" + magazine +
                               R"("capacity": 7, "reload_seconds": 8, "caliber": "c"}}, "viewmodel": "v"})", error);
    };
    const auto plain = weapon("", "", "");
    REQUIRE_MESSAGE(plain.has_value(), error);
    const std::string other = R"("note": {"by": [1, null]}, )";
    CHECK_MESSAGE(weapon(other, "", "") == plain, "[pvp-other-member] the weapon's " << error);
    CHECK_MESSAGE(weapon("", other, "") == plain, "[pvp-other-member] the rules' " << error);
    CHECK_MESSAGE(weapon("", "", other) == plain, "[pvp-other-member] the magazine's " << error);

    const auto item = [&error](const std::string& has) {
        return ParseItem(R"({"version": 5, "id": "a", "name": {"line": "l", "text": "t"}, "slots": ["s"], )" + has + R"("ground": {"size": [1, 1, 1]}})", error);
    };
    const auto box = item(R"("stack": 6, "ammo": {"caliber": "c"}, )");
    REQUIRE_MESSAGE(box.has_value(), error);
    CHECK_MESSAGE(item(R"("stack": 6, "ammo": {)" + other + R"("caliber": "c"}, )") == box, "[pvp-other-member] the ammunition's " << error);
    const auto pack = item(R"("container": [{"name": "n", "kind": "k"}], )");
    REQUIRE_MESSAGE(pack.has_value(), error);
    CHECK_MESSAGE(item(R"("container": [{"name": "n", "wield": false, "kind": "k", "wear": false}], )") == pack, "[pvp-other-member] a slot in no hand " << error);
}

TEST_CASE("PvP items: how an item is taken, and its picture: read as written; each thing the file may not say is refused") {
    std::string error;
    const auto item = [](const std::string& has, const std::string& look = "") {
        return R"({"version": 5, "id": "a", "name": {"line": "l", "text": "t"}, "slots": ["s"], )" + has + R"(, "ground": {"size": [1, 1, 1]})" + look + "}";
    };
    const auto taken = [&](const std::string& take) { return item(R"("stack": 5, "use": {"take": )" + take + "}"); };
    const auto all = ParseItem(taken(R"({"seconds": 3, "walk": 500, "hp": 20, "gives": [{"effect": "x", "seconds": 1.5}, {"effect": "y"}], "cures": ["z", "x"]})"), error);
    REQUIRE_MESSAGE(all.has_value(), error);
    CHECK_MESSAGE((all->take == ItemTake{.seconds = 3.0, .walk = 500, .hp = 20, .gives = {{{"x", {}}, 1.5}, {{"y", {}}, std::nullopt}}, .cures = {{"z", {}}, {"x", {}}}}), "[pvp-use-read]");
    for (const char* one : {R"("hp": 1)", R"("gives": [{"effect": "x"}])", R"("cures": ["x"])"}) {
        CHECK_MESSAGE(ParseItem(taken(R"({"seconds": 86400, "walk": 0, )" + std::string(one) + "}"), error).has_value(), "[pvp-use-read] one of the three: " << error);
    }
    const auto unused = ParseItem(item(R"("stack": 5)"), error);
    REQUIRE_MESSAGE(unused.has_value(), error);
    CHECK_MESSAGE(!unused->take.has_value(), "[pvp-use-read] none said");

    const std::string plain = R"("seconds": 3, "walk": 500, "hp": 20)";
    const std::vector<std::pair<std::string, std::string>> refused = {
        {taken(R"({"seconds": 3, "walk": 500})"), "it does nothing"},
        {taken(R"({"seconds": 0, "walk": 500, "hp": 20})"), "use.take.seconds"},
        {taken(R"({"seconds": 86401, "walk": 500, "hp": 20})"), "use.take.seconds"},
        {taken(R"({"walk": 500, "hp": 20})"), "seconds"},
        {taken(R"({"seconds": 3, "hp": 20})"), "walk"},
        {taken(R"({"seconds": 3, "walk": 1001, "hp": 20})"), "use.take.walk"},
        {taken(R"({"seconds": 3, "walk": -1, "hp": 20})"), "use.take.walk"},
        {taken(R"({"seconds": 3, "walk": 500, "hp": 0})"), "use.take.hp"},
        {taken(R"({"seconds": 3, "walk": 500, "hp": -5})"), "use.take.hp"},
        {taken("{" + plain + R"(, "gives": []})"), "use.take.gives"},
        {taken("{" + plain + R"(, "cures": []})"), "use.take.cures"},
        {taken("{" + plain + R"(, "gives": [{"seconds": 1}]})"), "effect"},
        {taken("{" + plain + R"(, "gives": [{"effect": "x", "seconds": 0}]})"), "seconds"},
        {taken("{" + plain + R"(, "gives": [{"effect": "x"}, {"effect": "y"}, {"effect": "x"}]})"), "gives the effect 'x' twice"},
        {taken("{" + plain + R"(, "cures": [1]})"), "use.take.cures"},
        {item(R"("stack": 5, "use": {})"), "take"},
        {item(R"("use": {"take": {)" + plain + "}}"), "use without stack"},
        {item(R"("stack": 5, "ammo": {"caliber": "c"}, "use": {"take": {)" + plain + "}}"), "use with ammo"},
        {item(R"("weapon": "w.json", "use": {"take": {)" + plain + "}}"), "use"},
        {item(R"("weapon": "w.json", "stack": 5, "use": {"take": {)" + plain + "}}"), "stack"},
        {item(R"("container": [{"name": "n", "kind": "k"}], "use": {"take": {)" + plain + "}}"), "use without stack"},
        {item(R"("container": [{"name": "n", "kind": "k"}], "stack": 5, "use": {"take": {)" + plain + "}}"), "stack"},
        {taken("{" + plain + R"(, "speed": 1})"), "speed"},
        {item(R"("stack": 5, "use": {"throw": {}, "take": {)" + plain + "}}"), "throw"},
    };
    for (const auto& [text, what] : refused) {
        CHECK_MESSAGE(!ParseItem(text, error).has_value(), "[pvp-use-refused-file] " << text);
        CHECK_MESSAGE(error.find(what) != std::string::npos, "[pvp-use-refused-file] " << text << ": " << error);
    }

    const auto look = ParseItemLook(item(R"("stack": 5)", R"(, "look": {"icon": "game.icon.a"})"), error);
    REQUIRE_MESSAGE(look.has_value(), error);
    CHECK_MESSAGE((*look == ItemLook{"a", ItemLook{}.color, "game.icon.a"}), "[pvp-item-icon]");
    CHECK_FALSE_MESSAGE((*look == ItemLook{"a", ItemLook{}.color, "game.icon.b"}), "[pvp-item-icon] another picture is another look");
    CHECK_MESSAGE(ParseItemLook(item(R"("stack": 5)"), error)->icon.empty(), "[pvp-item-icon] none");
    CHECK_FALSE_MESSAGE(ParseItemLook(item(R"("stack": 5)", R"(, "look": {"icon": ""})"), error).has_value(), "[pvp-item-icon] an empty one");
}

TEST_CASE("PvP items: a line id with two texts among the items' names and descriptions is found") {
    const auto item = [](const std::string& id, const ItemLine& name, const std::optional<ItemLine>& description = std::nullopt) {
        ItemDefinition definition;
        definition.id = id;
        definition.name = name;
        definition.description = description;
        return definition;
    };
    // The member of the item that says a line another way than one before it; empty: none does.
    const auto twice = [](const std::vector<ItemDefinition>& items) {
        LineTexts lines;
        for (const ItemDefinition& one : items) {
            if (const auto wrong = lines.Add(one)) return one.id + " " + wrong->member;
        }
        return std::string();
    };
    CHECK_MESSAGE(twice({item("a", {"item.a.name", "A"}), item("b", {"item.b.name", "B"})}).empty(), "[pvp-item-line-once]");
    CHECK_MESSAGE(twice({item("a", {"shared", "S"}), item("b", {"shared", "S"})}).empty(), "[pvp-item-line-once] one text in two places");
    CHECK_MESSAGE(twice({item("a", {"shared", "S"}), item("b", {"shared", "T"})}) == "b name.line", "[pvp-item-line-twice] two names");
    CHECK_MESSAGE(twice({item("a", {"item.a.name", "A"}), item("b", {"item.b.name", "B"}, ItemLine{"item.a.name", "X"})}) == "b description.line",
                  "[pvp-item-line-twice] a name and a description");
    CHECK_MESSAGE(twice({item("a", {"item.a", "A"}, ItemLine{"item.a", "B"})}) == "a description.line", "[pvp-item-line-twice] an item's own two");
}

TEST_CASE("PvP death rules: the shipped rules respawn after three seconds; each thing the file may not say is refused") {
    std::string error;
    const auto shipped = ParseDeathRules(ReadShipped("rules/death_rules.json"), error);
    REQUIRE_MESSAGE(shipped.has_value(), error);
    CHECK_MESSAGE(shipped->afterSeconds == 3.0, "[pvp-death-read]");
    const auto other = ParseDeathRules(R"({"version": 3, "after_death": {"respawn": {"seconds": 0.25, "refill_magazines": false}}, "items": {"on_death": "corpse"}})", error);
    REQUIRE_MESSAGE(other.has_value(), error);
    CHECK_MESSAGE(other->afterSeconds == 0.25, "[pvp-death-read]");
    CHECK_MESSAGE(other->after == AfterDeath::Respawn, "[pvp-extract-death-read]");
    CHECK_MESSAGE((shipped->refillMagazines && !other->refillMagazines), "[pvp-res-refill-read]");
    const auto end = ParseDeathRules(R"({"version": 3, "after_death": {"end": {"seconds": 2}}, "items": {"on_death": "corpse"}})", error);
    REQUIRE_MESSAGE(end.has_value(), error);
    CHECK_MESSAGE(end->after == AfterDeath::End, "[pvp-extract-death-read] the round ends");
    CHECK_MESSAGE(end->afterSeconds == 2.0, "[pvp-extract-death-read]");
    CHECK_MESSAGE(!end->refillMagazines, "[pvp-res-refill-read] no respawn: nothing is filled");
    const std::string items = R"({"on_death": "keep"})";
    const auto death = [&items](const std::string& after, const std::string& version = "3") {
        return R"({"version": )" + version + R"(, "after_death": )" + after + R"(, "items": )" + items + "}";
    };
    const std::vector<std::pair<std::string, std::string>> refused = {
        {death(R"({"respawn": {"seconds": 3}})", "1"), "unsupported version"},
        {death(R"({"respawn": {"seconds": 3}})", "2"), "unsupported version"},
        {R"({"version": 3, "items": )" + items + "}", "missing member after_death"},
        {death("3"), "after_death"},
        {death("[]"), "after_death"},
        {death("{}"), "after_death names 0 ways, not one"},
        {death(R"({"respawn": {"seconds": 3}, "settle": {}})"), "after_death names"},
        {death(R"({"settle": {}})"), "after_death names a way the game does not know: 'settle'"},
        {death(R"({"respawn": 3})"), "after_death.respawn"},
        {death(R"({"respawn": {"seconds": 3}, "end": {"seconds": 3}})"), "after_death names 2 ways, not one"},
        {death(R"({"end": {"seconds": 0}})"), "after_death.end.seconds is not a finite positive number"},
        {death(R"({"respawn": {"refill_magazines": true}})"), "missing member seconds"},
        {death(R"({"respawn": {"seconds": 0, "refill_magazines": true}})"), "after_death.respawn.seconds is not a finite positive number"},
        {death(R"({"respawn": {"seconds": -3, "refill_magazines": true}})"), "after_death.respawn.seconds is not a finite positive number"},
        {death(R"({"respawn": {"seconds": "3", "refill_magazines": true}})"), "after_death.respawn.seconds"},
        // What a respawn does with the magazines is said, and a round that ends does none of it.
        {death(R"({"respawn": {"seconds": 3}})"), "missing member refill_magazines"},
        {death(R"({"respawn": {"seconds": 3, "refill_magazines": 1}})"), "after_death.respawn.refill_magazines"},
        {death(R"({"respawn": {"seconds": 3, "refill_magazines": true, "heal": 1}})"), "after_death.respawn takes no 'heal'"},
        {death(R"({"end": {"seconds": 3, "refill_magazines": false}})"), "after_death.end takes no 'refill_magazines'"},
    };
    for (const auto& pair : refused) {
        const auto& text = pair.first;
        const std::string& named = pair.second;
        CAPTURE(text);
        CHECK_FALSE_MESSAGE(ParseDeathRules(text, error).has_value(), "[pvp-death-refused] " << text);
        CHECK_MESSAGE(error.find(named) != std::string::npos, "[pvp-death-refused] " << error << " names " << named);
    }
}

// ---- Where a dead player's items go (inventory-i4-death declaration 4.1): items.on_death, required, one of two words
// (a player that leaves by itself dies by the same rule: there is no on_departure, revision 6).
TEST_CASE("PvP death rules: items: the shipped values, each word read, and each thing items may not say is refused") {
    std::string error;
    // The field and the safehouse keep the items at a death; the training ground leaves a corpse.
    const auto shipped = ParseDeathRules(ReadShipped("rules/death_rules.json"), error);
    REQUIRE_MESSAGE(shipped.has_value(), error);
    CHECK_MESSAGE(shipped->onDeath == ItemsOnDeath::Keep, "[pvp-i4death-items-shipped] death_rules.json on_death");
    const auto training = ParseDeathRules(ReadShipped("rules/death_training.json"), error);
    REQUIRE_MESSAGE(training.has_value(), error);
    CHECK(training->afterSeconds == 3.0);
    CHECK_MESSAGE(training->onDeath == ItemsOnDeath::Corpse, "[pvp-i4death-items-shipped] death_training.json on_death");
    const auto rules = [](const std::string& items, const std::string& more = "") {
        return R"({"version": 3, "after_death": {"respawn": {"seconds": 3, "refill_magazines": true}}, "items": )" + items + more + "}";
    };
    const auto read = [&](const std::string& onDeath) {
        std::string why;
        const auto parsed = ParseDeathRules(rules(R"({"on_death": ")" + onDeath + R"("})"), why);
        REQUIRE_MESSAGE(parsed.has_value(), why);
        return *parsed;
    };
    CHECK_MESSAGE(read("keep").onDeath == ItemsOnDeath::Keep, "[pvp-i4death-items-read]");
    CHECK_MESSAGE(read("corpse").onDeath == ItemsOnDeath::Corpse, "[pvp-i4death-items-read]");
    const std::vector<std::pair<std::string, std::string>> refused = {
        {R"({"version": 3, "after_death": {"respawn": {"seconds": 3, "refill_magazines": true}}})", "missing member items"},
        {rules("[]"), "items"},
        {rules("{}"), "missing member on_death"},
        {rules(R"({"on_death": "drop"})"), "items.on_death is neither 'keep' nor 'corpse': 'drop'"},
        {rules(R"({"on_death": true})"), "items.on_death"},
        {rules(R"({"on_death": "keep", "on_departure": "corpse"})"), "on_departure"},
        {rules(R"({"on_death": "keep", "on_settle": "remove"})"), "on_settle"},
        {rules(R"({"on_death": "keep"})", R"(, "corpse_seconds": 60)"), "corpse_seconds"},
    };
    for (const auto& pair : refused) {
        const auto& text = pair.first;
        const std::string& named = pair.second;
        CAPTURE(text);
        CHECK_FALSE_MESSAGE(ParseDeathRules(text, error).has_value(), "[pvp-i4death-items-refused] " << text);
        CHECK_MESSAGE(error.find(named) != std::string::npos, "[pvp-i4death-items-refused] " << error << " names " << named);
    }
}

TEST_CASE("PvP search rules: the shipped rules reveal an item each half second in slot order; each thing the file may not say is refused") {
    std::string error;
    const auto shipped = ParseSearchRules(ReadShipped("rules/search_rules.json"), error);
    REQUIRE_MESSAGE(shipped.has_value(), error);
    CHECK_MESSAGE(shipped->seconds == 0.5, "[pvp-i4s-rules-read]");
    CHECK(shipped->order == SearchOrder::Slots);
    const auto other = ParseSearchRules(R"({"version": 1, "seconds": 2, "order": "slots"})", error);
    REQUIRE_MESSAGE(other.has_value(), error);
    CHECK_MESSAGE(other->seconds == 2.0, "[pvp-i4s-rules-read]");
    const std::vector<std::pair<std::string, std::string>> refused = {
        {R"({"version": 2, "seconds": 0.5, "order": "slots"})", "unsupported version"},
        {R"({"seconds": 0.5, "order": "slots"})", "version"},
        {R"({"version": 1, "order": "slots"})", "missing member seconds"},
        {R"({"version": 1, "seconds": 0.5})", "missing member order"},
        {R"({"version": 1, "seconds": 0, "order": "slots"})", "seconds is not a finite positive number"},
        {R"({"version": 1, "seconds": -1, "order": "slots"})", "seconds is not a finite positive number"},
        {R"({"version": 1, "seconds": "0.5", "order": "slots"})", "seconds"},
        {R"({"version": 1, "seconds": 0.5, "order": "random"})", "order: 'random' is no order the game knows"},
        {R"({"version": 1, "seconds": 0.5, "order": 1})", "order"},
        {R"({"version": 1, "seconds": 0.5, "order": "slots", "each": 1})", "each"},
        {"[]", "the search rules"},
    };
    for (const auto& pair : refused) {
        const auto& text = pair.first;
        const std::string& named = pair.second;
        CAPTURE(text);
        CHECK_FALSE_MESSAGE(ParseSearchRules(text, error).has_value(), "[pvp-i4s-rules-refused] " << text);
        CHECK_MESSAGE(error.find(named) != std::string::npos, "[pvp-i4s-rules-refused] " << error << " names " << named);
    }
}

// ---- Where the third person's weapon hangs (weapon-switch declaration 3.2 H1)

TEST_CASE("PvP grips: the character names its sockets; each weapon's world file its grip on one; what they may not say is refused") {
    std::string error;
    const auto presentation = object_fps_pvp::sim::ParsePresentation(ReadShipped("characters/player/presentation.json"), error);
    REQUIRE_MESSAGE(presentation.has_value(), error);
    CHECK_MESSAGE(presentation->sockets == (std::vector<std::pair<std::string, std::string>>{{"hand_r", "hand_r"}}), "[ws-sockets-read]");
    for (const char* path : {"weapons/nailer_v2/world/character.json", "weapons/patchwood_ak/world/character.json"}) {
        CAPTURE(path);
        const auto held = object_fps_pvp::sim::ParseHeldWeapon(ReadShipped(path), error);
        REQUIRE_MESSAGE(held.has_value(), error);
        CHECK_MESSAGE(held->grip.socket == "hand_r", "[ws-grip-read]");
        CHECK(held->grip.scale > 0.0F);
    }
    const auto nailer = object_fps_pvp::sim::ParseHeldWeapon(ReadShipped("weapons/nailer_v2/world/character.json"), error);
    REQUIRE(nailer.has_value());
    CHECK(nailer->model == "object_fps_pvp.model.weapon.nailer_v2.world");
    // The socket list: twice one name, a node that is not a name.
    const std::string shipped = ReadShipped("characters/player/presentation.json");
    const auto withSockets = [&](const std::string& sockets) {
        const std::size_t at = shipped.find("\"sockets\"");
        REQUIRE(at != std::string::npos);
        const std::size_t end = shipped.find('}', at);
        return shipped.substr(0, at) + "\"sockets\": " + sockets + shipped.substr(end + 1);
    };
    CHECK_FALSE_MESSAGE(object_fps_pvp::sim::ParsePresentation(withSockets(R"({"hand_r": "hand_r", "hand_r": "hand_l"})"), error).has_value(),
                        "[ws-sockets-refused] twice");
    CHECK_FALSE_MESSAGE(object_fps_pvp::sim::ParsePresentation(withSockets(R"({"hand_r": 3})"), error).has_value(), "[ws-sockets-refused] a number");
    CHECK_MESSAGE(error.find("hand_r") != std::string::npos, error);
    const auto two = object_fps_pvp::sim::ParsePresentation(withSockets(R"({"hand_r": "hand_r", "back": "spine_03"})"), error);
    REQUIRE_MESSAGE(two.has_value(), error);
    CHECK_MESSAGE(two->sockets.size() == 2U, "[ws-sockets-read] in the file's order");
    CHECK(two->sockets[1].first == "back");
    // The grip.
    const std::vector<std::pair<std::string, std::string>> refused = {
        {R"({"version": 3, "model_asset_id": "m", "grip": {"socket": "hand_r", "translation": [0,0,0], "rotation_xyzw": [0,0,0,1], "scale": 1}})", "unsupported version"},
        {R"({"version": 1, "model_asset_id": "m"})", "missing member grip"},
        {R"({"version": 1, "model_asset_id": "m", "grip": {"translation": [0,0,0], "rotation_xyzw": [0,0,0,1], "scale": 1}})", "missing member socket"},
        {R"({"version": 1, "model_asset_id": "m", "grip": {"socket": "hand_r", "translation": [0,0], "rotation_xyzw": [0,0,0,1], "scale": 1}})", "the grip translation is three numbers"},
        {R"({"version": 1, "model_asset_id": "m", "grip": {"socket": "hand_r", "translation": [0,0,0], "rotation_xyzw": [0,0,1], "scale": 1}})", "the grip rotation is four numbers"},
        {R"({"version": 1, "model_asset_id": "m", "grip": {"socket": "hand_r", "translation": [0,0,0], "rotation_xyzw": [0,0,0,1], "scale": 0}})", "scale is not a finite positive number"},
        {R"({"version": 1, "grip": {"socket": "hand_r", "translation": [0,0,0], "rotation_xyzw": [0,0,0,1], "scale": 1}})", "missing member model_asset_id"},
        {R"({"version": 1, "model_asset_id": "m", "grip": {"socket": "hand_r", "rotation_xyzw": [0,0,0,1], "scale": 1}})", "missing member translation"},
        {R"({"version": 2, "model_asset_id": "m", "grip": {"translation": [0,0]}})", "the grip translation is three numbers"},
        {R"({"version": 2, "model_asset_id": "m", "grip": {"rotation_xyzw": [0,0,1]}})", "the grip rotation is four numbers"},
        {R"({"version": 2})", "missing member model_asset_id"},
    };
    for (const auto& [text, named] : refused) {
        CAPTURE(text);
        CHECK_FALSE_MESSAGE(object_fps_pvp::sim::ParseHeldWeapon(text, error).has_value(), "[ws-grip-refused]");
        CHECK_MESSAGE(error.find(named) != std::string::npos, "[ws-grip-refused] " << error << " names " << named);
    }
}

TEST_CASE("PvP grips: a version 2 world file holds the weapon by its own node, and writes an adjustment only when there is one") {
    namespace sim = object_fps_pvp::sim;
    std::string error;
    const auto bare = sim::ParseHeldWeapon(R"({"version": 2, "model_asset_id": "m"})", error);
    REQUIRE_MESSAGE(bare.has_value(), error);
    CHECK_MESSAGE(bare->byGripNode, "[rs-grip-read]");
    CHECK_MESSAGE(bare->grip.socket == "weapon_r", "[rs-grip-read] the character's own node, no name in the file");
    const auto at = [](const sim::WeaponGrip& grip) { return std::vector<float>{grip.translation.x, grip.translation.y, grip.translation.z, grip.rotation[3], grip.scale}; };
    CHECK_MESSAGE((at(bare->grip) == std::vector<float>{0, 0, 0, 1, 1}), "[rs-grip-read] nothing moved");
    const auto moved = sim::ParseHeldWeapon(R"({"version": 2, "model_asset_id": "m", "grip": {"translation": [1, 2, 3]}})", error);
    REQUIRE_MESSAGE(moved.has_value(), error);
    CHECK_MESSAGE((at(moved->grip) == std::vector<float>{1, 2, 3, 1, 1}), "[rs-grip-read] one without the other");
    const auto old = sim::ParseHeldWeapon(ReadShipped("weapons/nailer_v2/world/character.json"), error);
    REQUIRE_MESSAGE(old.has_value(), error);
    CHECK_MESSAGE(!old->byGripNode, "[rs-old-grip] version 1 is placed by its numbers, though its model has the node");
}

TEST_CASE("PvP weapons: a melee weapon reads: no magazine, held unarmed, nothing in the third person's hand") {
    std::string error;
    const auto fists = ParseWeapon(Text(WeaponText{.shotRange = "1.5", .noiseMetres = "0", .magazine = "", .thirdPerson = R"({"hold": "unarmed", "shot_seconds": 0.5})", .world = ""}), error);
    REQUIRE_MESSAGE(fists.has_value(), error);
    CHECK_MESSAGE(!fists->rules.magazine.has_value(), "[pvp-fists-read] no magazine: a punch takes no rounds");
    CHECK_MESSAGE(fists->rules.shotRange == 1.5F, "[pvp-fists-read]");
    CHECK_MESSAGE(fists->rules.noiseMetres == 0.0F, "[pvp-fists-read] nobody hears a punch");
    CHECK_MESSAGE(fists->thirdPerson == (ThirdPersonHold{"unarmed", std::nullopt, 0.5}), "[pvp-fists-third-person]");
    CHECK_MESSAGE(!fists->world.has_value(), "[pvp-fists-read] nothing drawn in the third person's hand");
}
