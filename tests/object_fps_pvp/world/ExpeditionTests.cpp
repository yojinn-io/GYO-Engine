// The game's expeditions (world/Expeditions.hpp; safehouse research #414, section 6.4.4; safehouse phase 1 declaration,
// E1; map-is-map declaration 4): what a room chooses as its map, read from the content; the shipped ones. A leg is an
// arena: any team rule plays it.
#include <doctest/doctest.h>

#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/Expeditions.hpp"

#include <filesystem>
#include <string>
#include <vector>

using namespace object_fps_pvp::test;

namespace {

// An expedition file's text.
std::string ExpeditionText(const std::string& id, const std::string& legs = R"([{"arena": "pvp_training_v1"}])",
                           const std::string& afterLast = R"("leave")") {
    return R"({"version": 2, "id": ")" + id + R"(", "name": "N", "legs": )" + legs + R"(, "after_last": )" + afterLast + "}";
}

} // namespace

TEST_CASE("world: expeditions: a list and its files read: the legs in order, each an arena") {
    std::string error;
    const auto list = PW::ParseExpeditionList(R"({"version": 1, "expeditions": ["a.json", "b.json"]})", error);
    REQUIRE_MESSAGE(list.has_value(), error);
    CHECK(*list == std::vector<std::string>{"a.json", "b.json"});
    const auto file = PW::ParseExpedition(R"({"version": 2, "id": "trip", "name": "旅", "legs": [{"arena": "home"}, {"arena": "far"}], "after_last": "first"})", error);
    REQUIRE_MESSAGE(file.has_value(), error);
    CHECK(file->id == "trip");
    CHECK(file->name == "旅");
    REQUIRE(file->legs.size() == 2);
    CHECK(file->legs[0].arena == "home");
    CHECK(file->legs[1].arena == "far");
    CHECK_MESSAGE(file->afterLast == PW::AfterLast::First, "[pvp-exp-after-last]");
    CHECK(PW::ParseExpedition(ExpeditionText("x"), error)->afterLast == PW::AfterLast::Leave);
}

TEST_CASE("world: expeditions: a list or a file that says what the game does not take does not load, saying what") {
    const auto listRefused = [](const std::string& text, const std::string& expected) {
        std::string error;
        CHECK_FALSE_MESSAGE(PW::ParseExpeditionList(text, error).has_value(), "refused: " << expected);
        CHECK_MESSAGE(error.find(expected) != std::string::npos, error);
    };
    listRefused(R"({"version": 2, "expeditions": ["a.json"]})", "unsupported version");
    listRefused(R"({"version": 1, "expeditions": "a.json"})", "expeditions is not an array");
    listRefused(R"({"version": 1, "expeditions": ["../a.json"]})", "not a plain file name");
    listRefused(R"({"version": 1, "expeditions": []})", "names no expedition");
    const auto refused = [](const std::string& text, const std::string& expected) {
        std::string error;
        CHECK_FALSE_MESSAGE(PW::ParseExpedition(text, error).has_value(), "refused: " << expected);
        CHECK_MESSAGE(error.find(expected) != std::string::npos, "[pvp-exp-read] " << error);
    };
    refused(R"({"version": 3, "id": "a", "name": "N", "legs": [{"arena": "x"}], "after_last": "leave"})", "unsupported expedition version");
    // Version 1: a leg had a mode (map-is-map: a leg is its arena).
    refused(R"({"version": 1, "id": "a", "name": "N", "legs": [{"arena": "x"}], "after_last": "leave"})", "unsupported expedition version");
    refused(R"({"version": 2, "name": "N", "legs": [{"arena": "x"}], "after_last": "leave"})", "missing member id");
    refused(ExpeditionText(""), "id is 1 to 64 characters");
    refused(ExpeditionText(std::string(65, 'a')), "id is 1 to 64 characters");
    refused(R"({"version": 2, "id": "a", "legs": [{"arena": "x"}], "after_last": "leave"})", "missing member name");
    refused(ExpeditionText("a", R"({"arena": "x"})"), "legs is not an array");
    refused(ExpeditionText("a", "[]"), "legs is empty");
    refused(ExpeditionText("a", R"([{}])"), "missing member arena");
    refused(ExpeditionText("a", R"([{"arena": ""}])"), "leg 0 names no arena");
    // A leg is an arena: it names no rules (map-is-map declaration 4; the stage is #421 T's).
    refused(ExpeditionText("a", R"([{"arena": "x", "mode": "room"}])"), "a leg takes no 'mode'");
    refused(ExpeditionText("a", R"([{"arena": "x"}])", R"("next")"), "after_last is not \"first\" or \"leave\": next");
    refused(R"({"version": 2, "id": "a", "name": "N", "legs": [{"arena": "x"}]})", "missing member after_last");
}

TEST_CASE("world: expeditions: a leg names an installed arena") {
    const PW::GameContent& content = *ShippedContent();
    const auto corners = content.FindArena("pvp_corners_v1");
    const auto training = content.FindArena("pvp_training_v1");
    REQUIRE((corners && training));
    const auto resolve = [&](const std::string& text, std::string& error) {
        const auto file = PW::ParseExpedition(text, error);
        REQUIRE_MESSAGE(file.has_value(), error);
        return PW::ResolveExpedition(*file, content.arenas, error);
    };
    std::string error;
    const auto good = resolve(ExpeditionText("trip", R"([{"arena": "pvp_training_v1"}, {"arena": "pvp_corners_v1"}])", R"("first")"), error);
    REQUIRE_MESSAGE(good.has_value(), error);
    CHECK(good->id == "trip");
    REQUIRE(good->legs.size() == 2);
    CHECK(good->legs[0].arena == *training);
    CHECK(good->legs[1].arena == *corners);
    CHECK(good->afterLast == PW::AfterLast::First);
    std::string why;
    CHECK_FALSE(resolve(ExpeditionText("a", R"([{"arena": "pvp_training_v1"}, {"arena": "no_such_arena"}])"), why).has_value());
    CHECK_MESSAGE(why.find("leg 1: no installed arena has the id 'no_such_arena'") != std::string::npos, "[pvp-exp-resolve] " << why);
}

TEST_CASE("world: expeditions: content with two expeditions of one id, or an expedition that does not resolve, does not load") {
    const auto refused = [](const ContentFolder& folder, const std::string& expected) {
        std::string error;
        CHECK_FALSE_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), "refused: " << expected);
        CHECK_MESSAGE(error.find(expected) != std::string::npos, "[pvp-exp-content] " << error);
    };
    {
        ContentFolder folder;
        folder.Write("expeditions/expeditions.json", R"({"version": 1, "expeditions": ["a.json", "b.json"]})");
        folder.Write("expeditions/a.json", ExpeditionText("same"));
        folder.Write("expeditions/b.json", ExpeditionText("same"));
        refused(folder, "b.json: another installed expedition has the id 'same'");
    }
    {
        ContentFolder folder;
        folder.Write("expeditions/expeditions.json", R"({"version": 1, "expeditions": ["a.json"]})");
        folder.Write("expeditions/a.json", ExpeditionText("a", R"([{"arena": "pvp_corners_v1"}])"));
        refused(folder, "a.json: leg 0: no installed arena has the id 'pvp_corners_v1'");
    }
    {
        ContentFolder folder;
        folder.Write("expeditions/expeditions.json", R"({"version": 1, "expeditions": ["missing.json"]})");
        refused(folder, "missing.json");
    }
    {
        ContentFolder folder;
        std::string error;
        const auto loaded = PW::LoadGameContent(folder.root.string(), error);
        REQUIRE_MESSAGE(loaded.has_value(), error);
        CHECK(loaded->expeditions.size() == 1);
    }
}

TEST_CASE("world: expeditions: the shipped ones are the arenas, one leg each, in their order, then leave") {
    const PW::GameContent& content = *ShippedContent();
    REQUIRE_MESSAGE(content.expeditions.size() == content.arenas.size(), "[pvp-exp-shipped]");
    for (std::size_t i = 0; i < content.expeditions.size(); ++i) {
        const PW::ExpeditionContent& expedition = content.expeditions[i];
        CHECK_MESSAGE(expedition.id == content.arenas[i].id, "[pvp-exp-shipped] " << expedition.id);
        REQUIRE(expedition.legs.size() == 1);
        CHECK(expedition.legs[0].arena == i);
        CHECK(expedition.afterLast == PW::AfterLast::Leave);
        CHECK(content.FindExpedition(expedition.id) == std::optional<std::size_t>{i});
    }
    CHECK_FALSE(content.FindExpedition("no_such_trip").has_value());
}
