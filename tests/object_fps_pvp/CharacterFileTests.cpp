// What the files of the kinds of character say and what they refuse, without a World or a model: the list of the kinds
// (sim/CharacterList.hpp), the colors of a kind without a model (sim/BlockColors.hpp), and what a character.json must and
// must not have (character/CharacterDefinition.hpp).
#include <doctest/doctest.h>

#include "world/CharacterFileSupport.hpp"

#include "object_fps_pvp/character/CharacterDefinition.hpp"
#include "object_fps_pvp/sim/BlockColors.hpp"
#include "object_fps_pvp/sim/BodyParts.hpp"
#include "object_fps_pvp/sim/CharacterList.hpp"

#include <cstddef>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace {
using namespace object_fps_pvp::sim;
using namespace object_fps_pvp::test;
namespace Math = GYO::Engine::Math;

// A list of count characters, "c0" the first and the player.
std::string ListOf(const std::size_t count) {
    std::string names;
    for (std::size_t i = 0; i < count; ++i) names += (i == 0 ? "\"c" : ", \"c") + std::to_string(i) + "\"";
    return R"({"version": 1, "player": "c0", "characters": [)" + names + "]}";
}
bool Is(const Math::Vec3& color, const float red, const float green, const float blue) {
    return color.x == red && color.y == green && color.z == blue;
}
} // namespace

TEST_CASE("PvP characters: the list of the kinds and which of them the players play") {
    std::string error;
    const auto list = ParseCharacterList(R"({"version": 1, "player": "player", "characters": ["slime", "player", "bat"]})", error);
    REQUIRE_MESSAGE(list.has_value(), error);
    CHECK(list->names == std::vector<std::string>{"slime", "player", "bat"});
    CHECK_MESSAGE(list->player == 1, "[mb-list-player] the named one, not the first: " << static_cast<int>(list->player));
    // As many as a kind's number can tell apart, and no more.
    const auto most = ParseCharacterList(ListOf(kMaxCharacterKinds), error);
    REQUIRE_MESSAGE(most.has_value(), error);
    CHECK(most->names.size() == kMaxCharacterKinds);
    CHECK_FALSE_MESSAGE(ParseCharacterList(ListOf(kMaxCharacterKinds + 1), error).has_value(), "[mb-list-refused] too many");
    CHECK_MESSAGE(error == "characters does not have 1 to 255 names", error);
}

TEST_CASE("PvP characters: a list that is refused, and why") {
    const std::vector<std::pair<std::string, std::string>> refused{
        {R"({"version": 2, "player": "a", "characters": ["a"]})", "unsupported version"},
        {R"({"version": 1, "characters": ["a"]})", "missing member player"},
        {R"({"version": 1, "player": "a"})", "missing member characters"},
        {R"({"version": 1, "player": "a", "characters": "a"})", "characters is not an array"},
        {R"({"version": 1, "player": "a", "characters": []})", "characters does not have 1 to 255 names"},
        {R"({"version": 1, "player": "a", "characters": ["a", "b", "a"]})", "characters has 'a' twice"},
        {R"({"version": 1, "player": "c", "characters": ["a", "b"]})", "player names 'c', none of the characters"},
        {R"({"version": 1, "player": "a", "characters": ["a", "../b"]})", "a character is not a plain file name: ../b"},
        {R"({"version": 1, "player": "a", "characters": ["a", ""]})", "a character is not a plain file name: "},
        {R"({"version": 1, "player": "a", "characters": ["a"], "monsters": []})", "the character list takes no 'monsters'"},
    };
    for (const auto& [text, why] : refused) {
        CAPTURE(text);
        std::string error;
        CHECK_FALSE_MESSAGE(ParseCharacterList(text, error).has_value(), "[mb-list-refused] " << text);
        CHECK_MESSAGE(error == why, "[mb-list-refused] " << error);
    }
}

TEST_CASE("PvP characters: the colors of a kind without a model, one for each of its parts") {
    BodyParts parts;
    parts.list = {BodyPart{.name = "body"}, BodyPart{.name = "core"}};
    std::string error;
    // By the parts' order, not the file's.
    const auto colors = ParseBlockColors(R"({"blocks": {"core": [1, 0.5, 0], "body": [0.25, 0.25, 0.5]}})", parts, error);
    REQUIRE_MESSAGE(colors.has_value(), error);
    REQUIRE(colors->size() == 2);
    CHECK_MESSAGE(Is((*colors)[IndexOf(parts.Named("body"))], 0.25F, 0.25F, 0.5F), "[mb-blocks-order]");
    CHECK_MESSAGE(Is((*colors)[IndexOf(parts.Named("core"))], 1.0F, 0.5F, 0.0F), "[mb-blocks-order]");

    const std::vector<std::pair<std::string, std::string>> refused{
        {R"({})", "missing member blocks"},
        {R"({"blocks": {"body": [0, 0, 0]}})", "blocks has no color for the part 'core'"},
        {R"({"blocks": {"body": [0, 0, 0], "core": [0, 0, 0], "tail": [0, 0, 0]}})", "blocks: the character has no part 'tail'"},
        {R"({"blocks": {"body": [0, 0, 0], "core": [0, 1.5, 0]}})", "a blocks.core channel is not 0 to 1"},
        {R"({"blocks": {"body": [0, 0, -0.5], "core": [0, 0, 0]}})", "a blocks.body channel is not 0 to 1"},
        {R"({"blocks": {"body": [0, 0], "core": [0, 0, 0]}})", "blocks.body is three numbers"},
    };
    for (const auto& [text, why] : refused) {
        CAPTURE(text);
        CHECK_FALSE_MESSAGE(ParseBlockColors(text, parts, error).has_value(), "[mb-blocks-refused] " << text);
        CHECK_MESSAGE(error == why, "[mb-blocks-refused] " << error);
    }
}

namespace {
using Members = std::map<std::string, std::string>;
// A character.json: the members given with own's in place of them (an empty value: without the member).
std::string FileOf(Members members, const Members& own) {
    for (const auto& [name, value] : own) members[name] = value;
    std::string text;
    for (const auto& [name, value] : members) {
        if (!value.empty()) text += (text.empty() ? "\"" : ", \"") + name + "\": " + value;
    }
    return "{" + text + "}";
}
const std::string kBody = R"({"height": 1.8, "radius": 0.25, "eye_height": 1.6, "crouch_height": 1.2, "crouch_eye_height": 1.0})";
const std::string kCorpseName = R"({"line": "character.beast.corpse_name", "text": "獣の死体"})";
const std::string kHealth = R"({"maximum_hp": 100, "parts": [{"name": "body", "permille": 1000}]})";
// The players' kind, with a model; and one without, that does not move.
const Members kPlayers{{"version", CharacterVersion()}, {"body", kBody}, {"movement", R"({"mode": "walk", "movement_speed": 3})"}, {"health", kHealth},
                       {"equipment_slots", "[]"}, {"default_weapon", R"("fists/weapon.json")"}, {"model_asset_id", R"("m")"},
                       {"animation_profile_asset_id", R"("p")"}, {"bone_masks_asset_id", R"("b")"}};
const Members kBlocks{{"version", CharacterVersion()}, {"body", kBody}, {"health", kHealth}, {"remains_seconds", "0.5"}, {"blocks", R"({"body": [1, 1, 1]})"}};
} // namespace

TEST_CASE("PvP characters: what a character file of the players' kind and of another must have, and must not") {
    namespace C = object_fps_pvp::character;
    std::string error;
    const auto player = C::ParseCharacter(FileOf(kPlayers, {}), true, error);
    REQUIRE_MESSAGE(player.has_value(), error);
    CHECK(player->movementAbility == MovementAbility{.movementSpeed = 3.0F});
    CHECK_FALSE(player->remainsSeconds.has_value());
    CHECK(player->blocks.empty());
    CHECK(player->defaultWeapon == "fists/weapon.json");
    const auto blocks = C::ParseCharacter(FileOf(kBlocks, {}), false, error);
    REQUIRE_MESSAGE(blocks.has_value(), error);
    CHECK_MESSAGE(!blocks->movementAbility.has_value(), "[mb-character-still] no movement written: it does not move");
    CHECK_MESSAGE(blocks->remainsSeconds == 0.5, "[mb-character-remains] the least");
    CHECK_MESSAGE(blocks->corpseSlots == 0U, "[ml-corpse-slots] none written");
    CHECK_MESSAGE(!blocks->corpseName.has_value(), "[ml-corpse-name] a kind whose corpse holds nothing need not name it");
    for (const std::uint32_t slots : {1U, 24U}) {
        const auto left = C::ParseCharacter(FileOf(kBlocks, {{"corpse_slots", std::to_string(slots)}, {"corpse_name", kCorpseName}}), false, error);
        REQUIRE_MESSAGE(left.has_value(), error);
        CHECK_MESSAGE(left->corpseSlots == slots, "[ml-corpse-slots]");
        CHECK_MESSAGE((left->corpseName == ItemLine{"character.beast.corpse_name", "獣の死体"}), "[ml-corpse-name]");
    }
    CHECK_MESSAGE(!blocks->shownName.has_value(), "[boss-bar-name] a bar over the head says no name");
    const std::string kName = R"({"line": "character.beast.name", "text": "獣"})";
    const auto named = C::ParseCharacter(FileOf(kBlocks, {{"health_bar", R"("screen")"}, {"name", kName}}), false, error);
    REQUIRE_MESSAGE(named.has_value(), error);
    CHECK_MESSAGE((named->shownName == ItemLine{"character.beast.name", "獣"}), "[boss-bar-name]");
    CHECK(blocks->blocks.size() == 1);
    CHECK(blocks->equipmentSlots.empty());
    CHECK(blocks->defaultWeapon.empty());
    CHECK_MESSAGE(blocks->attacks.empty(), "[ms-character] none written: it deals none");
    const std::string kAttacks = R"([{"name": "slam", "damage": 25, "reach_metres": 1, "arc_degrees": 60,
        "windup_seconds": 0.8, "recovery_seconds": 0.6, "cooldown_seconds": 2}])";
    const auto armed = C::ParseCharacter(FileOf(kBlocks, {{"attacks", kAttacks}}), false, error);
    REQUIRE_MESSAGE(armed.has_value(), error);
    CHECK_MESSAGE((armed->attacks.size() == 1U && armed->attacks.front().name == "slam"), "[ms-character]");

    CHECK_MESSAGE(blocks->moods.empty(), "[mv-character] none written");
    const auto moody = C::ParseCharacter(FileOf(kBlocks, {{"moods", R"(["calm", "hunt"])"}}), false, error);
    REQUIRE_MESSAGE(moody.has_value(), error);
    CHECK_MESSAGE(moody->moods == (std::vector<std::string>{"calm", "hunt"}), "[mv-character]");

    struct Refused {
        bool player;
        Members own;
        std::string why;
    };
    const std::vector<Refused> refused{
        {true, {{"version", std::to_string(std::stoi(CharacterVersion()) - 1)}}, "unsupported version"},
        {true, {{"version", std::to_string(std::stoi(CharacterVersion()) + 1)}}, "unsupported version"},
        {true, {{"body", ""}}, "missing member body"},
        {true, {{"movement", ""}}, "missing member movement"},
        {false, {{"movement", "{}"}}, "missing member mode"},
        // What a movement must say depends on whose it is.
        {true, {{"movement", R"({"mode": "walk", "movement_speed": 3, "turn_degrees_per_second": 240})"}}, "turn_degrees_per_second of the players' character"},
        {false, {{"movement", R"({"mode": "walk", "movement_speed": 3})"}}, "missing member turn_degrees_per_second"},
        // A misspelt member is not the same as none.
        {false, {{"movment", R"({"mode": "walk"})"}}, "the character takes no 'movment'"},
        {true, {{"equipment_slots", ""}}, "missing member equipment_slots"},
        {true, {{"default_weapon", ""}}, "missing member default_weapon"},
        // A model is all of its members or none of them.
        {true, {{"model_asset_id", ""}}, "a model without its model_asset_id"},
        {true, {{"animation_profile_asset_id", ""}}, "a model without its animation_profile_asset_id"},
        {true, {{"bone_masks_asset_id", ""}}, "a model without its bone_masks_asset_id"},
        {true, {{"animation_binding", "{}"}}, "the character takes no 'animation_binding'"},
        {true, {{"blocks", R"({"body": [1, 1, 1]})"}}, "blocks with a model"},
        {true, {{"model_asset_id", ""}, {"animation_profile_asset_id", ""}, {"bone_masks_asset_id", ""}},
         "the players' character without a model"},
        {true, {{"remains_seconds", "3"}}, "remains_seconds of the players' character"},
        // Its hand is the players' weapon; what a kind's own attacks may not say is sim::ParseAttacks'.
        {true, {{"attacks", kAttacks}}, "attacks of the players' character"},
        {true, {{"sounds", "{}"}}, "sounds of the players' character"},
        {true, {{"health_bar", R"("overhead")"}}, "health_bar of the players' character"},
        // A bar on the screen says whose it is.
        {false, {{"health_bar", R"("screen")"}}, "missing member name"},
        {false, {{"name", R"({"line": "character.beast.name"})"}}, "missing member text in name"},
        {false, {{"attacks", "[]"}}, "attacks does not have 1 to 255 attacks"},
        {true, {{"moods", R"(["calm"])"}}, "moods of the players' character"},
        {false, {{"moods", "[]"}}, "moods does not have 1 to 255 names"},
        // A part an attack names is one of this character's.
        {false, {{"attacks", R"([{"name": "slam", "damage": 25, "reach_metres": 1, "arc_degrees": 60, "windup_seconds": 0.8, "recovery_seconds": 0.6,
            "cooldown_seconds": 2, "exposes": {"part": "core", "seconds": 0.5}}])"}}, "attack 'slam': exposes: the character has no part 'core'"},
        {false, {{"blocks", ""}}, "missing member blocks"},
        {false, {{"blocks", "{}"}}, "blocks has no color for the part 'body'"},
        {false, {{"remains_seconds", ""}}, "missing member remains_seconds"},
        {false, {{"remains_seconds", "0.49"}}, "remains_seconds is under 0.5"},
        // A corpse has one list of slots.
        {true, {{"corpse_slots", "6"}}, "corpse_slots with equipment_slots"},
        {false, {{"corpse_slots", "6"}, {"equipment_slots", R"([{"name": "maw", "kind": "weapon"}])"}}, "corpse_slots with equipment_slots"},
        {false, {{"corpse_slots", "0"}}, "corpse_slots is not 1 to 24"},
        {false, {{"corpse_slots", "25"}}, "corpse_slots is not 1 to 24"},
        // A corpse that can be searched has a name, whichever slots it has, written as an item's.
        {false, {{"corpse_slots", "6"}}, "missing member corpse_name"},
        {true, {{"equipment_slots", R"([{"name": "maw", "kind": "weapon"}])"}}, "missing member corpse_name"},
        {false, {{"equipment_slots", R"([{"name": "maw", "kind": "weapon"}])"}}, "missing member corpse_name"},
        {false, {{"corpse_name", R"({"line": "character.beast.corpse_name"})"}}, "missing member text in corpse_name"},
        {false, {{"corpse_name", R"({"line": "character.beast.corpse_name", "text": ""})"}}, "corpse_name.text"},
        {false, {{"corpse_name", R"({"line": "character.beast.corpse_name", "text": ")" + std::string(129, 't') + "\"}"}}, "corpse_name.text"},
        {false, {{"corpse_name", R"({"line": ")" + std::string(97, 'l') + R"(", "text": "t"})"}}, "corpse_name.line"},
    };
    for (const Refused& bad : refused) {
        const std::string text = FileOf(bad.player ? kPlayers : kBlocks, bad.own);
        CAPTURE(text);
        CHECK_FALSE_MESSAGE(C::ParseCharacter(text, bad.player, error).has_value(), "[mb-character-refused] " << bad.why);
        CHECK_MESSAGE(error.find(bad.why) != std::string::npos, "[mb-character-refused] " << error);
    }
    // The member to change, for the author's tools.
    object_fps_pvp::data::Refusal refusal;
    CHECK_FALSE(C::ParseCharacter(FileOf(kBlocks, {{"corpse_slots", "6"}}), false, refusal).has_value());
    CHECK_MESSAGE(refusal.member == "corpse_name", "[ml-corpse-name] " << refusal.member);
}
