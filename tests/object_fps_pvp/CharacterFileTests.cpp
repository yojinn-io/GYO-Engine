// What the files of the kinds of character say and what they refuse, without a World or a model: the list of the kinds
// (sim/CharacterList.hpp) and the colors of a kind without a model (sim/BlockColors.hpp).
#include <doctest/doctest.h>

#include "object_fps_pvp/sim/BlockColors.hpp"
#include "object_fps_pvp/sim/BodyParts.hpp"
#include "object_fps_pvp/sim/CharacterList.hpp"

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace {
using namespace object_fps_pvp::sim;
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
