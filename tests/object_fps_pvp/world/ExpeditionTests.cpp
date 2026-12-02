// The game's expeditions (world/Expeditions.hpp; safehouse research #414, section 6.4.4; safehouse phase 1 declaration,
// E1): what a room chooses as its map, read from the content; the shipped ones; the first leg a room of a mode plays.
#include <doctest/doctest.h>

#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/Expeditions.hpp"

#include <filesystem>
#include <string>
#include <vector>

using namespace object_fps_pvp::test;

namespace {

// An expedition file's text.
std::string ExpeditionText(const std::string& id, const std::string& legs = R"([{"arena": "pvp_training_v1", "mode": "room"}])",
                           const std::string& afterLast = R"("leave")") {
    return R"({"version": 1, "id": ")" + id + R"(", "name": "N", "legs": )" + legs + R"(, "after_last": )" + afterLast + "}";
}

} // namespace

TEST_CASE("world: expeditions: a list and its files read: the legs in order, each an arena with a mode or the room's") {
    std::string error;
    const auto list = PW::ParseExpeditionList(R"({"version": 1, "expeditions": ["a.json", "b.json"]})", error);
    REQUIRE_MESSAGE(list.has_value(), error);
    CHECK(*list == std::vector<std::string>{"a.json", "b.json"});
    const auto file = PW::ParseExpedition(
        R"({"version": 1, "id": "trip", "name": "旅", "legs": [{"arena": "home", "mode": "safe"}, {"arena": "far", "mode": "room"}], "after_last": "first"})",
        error);
    REQUIRE_MESSAGE(file.has_value(), error);
    CHECK(file->id == "trip");
    CHECK(file->name == "旅");
    REQUIRE(file->legs.size() == 2);
    CHECK(file->legs[0].arena == "home");
    CHECK(file->legs[0].mode == "safe");
    CHECK(file->legs[1].arena == "far");
    CHECK(file->legs[1].mode == PW::kRoomMode);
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
    refused(R"({"version": 2, "id": "a", "name": "N", "legs": [{"arena": "x", "mode": "room"}], "after_last": "leave"})", "unsupported expedition version");
    refused(R"({"version": 1, "name": "N", "legs": [{"arena": "x", "mode": "room"}], "after_last": "leave"})", "missing member id");
    refused(ExpeditionText(""), "id is 1 to 64 characters");
    refused(ExpeditionText(std::string(65, 'a')), "id is 1 to 64 characters");
    refused(R"({"version": 1, "id": "a", "legs": [{"arena": "x", "mode": "room"}], "after_last": "leave"})", "missing member name");
    refused(ExpeditionText("a", R"({"arena": "x", "mode": "room"})"), "legs is not an array");
    refused(ExpeditionText("a", "[]"), "legs is empty");
    refused(ExpeditionText("a", R"([{"mode": "room"}])"), "missing member arena");
    refused(ExpeditionText("a", R"([{"arena": "x"}])"), "missing member mode");
    refused(ExpeditionText("a", R"([{"arena": "", "mode": "room"}])"), "leg 0 names no arena");
    refused(ExpeditionText("a", R"([{"arena": "x", "mode": "room"}, {"arena": "y", "mode": ""}])"), "leg 1 names no mode");
    refused(ExpeditionText("a", R"([{"arena": "x", "mode": "room"}])", R"("next")"), "after_last is not \"first\" or \"leave\": next");
    refused(R"({"version": 1, "id": "a", "name": "N", "legs": [{"arena": "x", "mode": "room"}]})", "missing member after_last");
}

TEST_CASE("world: expeditions: a leg names an installed arena, and an installed mode that plays it or the room's") {
    const PW::GameContent& content = *ShippedContent();
    const auto sandbox = content.FindMode("sandbox");
    const auto corners = content.FindArena("pvp_corners_v1");
    const auto training = content.FindArena("pvp_training_v1");
    REQUIRE((sandbox && corners && training));
    const auto resolve = [&](const std::string& text, std::string& error) {
        const auto file = PW::ParseExpedition(text, error);
        REQUIRE_MESSAGE(file.has_value(), error);
        return PW::ResolveExpedition(*file, content.arenas, content.modes, error);
    };
    std::string error;
    const auto good = resolve(ExpeditionText("trip", R"([{"arena": "pvp_training_v1", "mode": "sandbox"}, {"arena": "pvp_corners_v1", "mode": "room"}])",
                                             R"("first")"),
                              error);
    REQUIRE_MESSAGE(good.has_value(), error);
    CHECK(good->id == "trip");
    REQUIRE(good->legs.size() == 2);
    CHECK(good->legs[0].arena == *training);
    CHECK(good->legs[0].mode == sandbox);
    CHECK(good->legs[1].arena == *corners);
    CHECK_FALSE(good->legs[1].mode.has_value());
    CHECK(good->afterLast == PW::AfterLast::First);
    const auto refused = [&](const std::string& legs, const std::string& expected) {
        std::string why;
        CHECK_FALSE_MESSAGE(resolve(ExpeditionText("a", legs), why).has_value(), "refused: " << expected);
        CHECK_MESSAGE(why.find(expected) != std::string::npos, "[pvp-exp-resolve] " << why);
    };
    refused(R"([{"arena": "no_such_arena", "mode": "room"}])", "leg 0: no installed arena has the id 'no_such_arena'");
    refused(R"([{"arena": "pvp_training_v1", "mode": "room"}, {"arena": "pvp_training_v1", "mode": "no_such_mode"}])",
            "leg 1: no installed mode has the id 'no_such_mode'");
    refused(R"([{"arena": "pvp_corners_v1", "mode": "sandbox"}])", "leg 0: mode 'sandbox' does not play arena 'pvp_corners_v1'");
}

TEST_CASE("world: expeditions: content with two expeditions of one id, an expedition that does not resolve, or none a room can choose, does not load") {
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
        folder.Write("expeditions/a.json", ExpeditionText("a", R"([{"arena": "pvp_corners_v1", "mode": "room"}])"));
        refused(folder, "a.json: leg 0: no installed arena has the id 'pvp_corners_v1'");
    }
    {
        ContentFolder folder;
        folder.Write("expeditions/expeditions.json", R"({"version": 1, "expeditions": ["missing.json"]})");
        refused(folder, "missing.json");
    }
    {
        // Mode b plays only the training, the one expedition is the room's mode on the corners: a room of b has no
        // map, a room of a has (b is played only in a leg of its own: content that loads).
        ContentFolder folder;
        folder.Arenas({{"pvp_arena.json", ContentFolder::ReadText(std::filesystem::path(PVP_CONTENT_ROOT) / "maps" / "pvp_arena.json")},
                       {"pvp_corners.json", ContentFolder::ReadText(std::filesystem::path(PVP_CONTENT_ROOT) / "maps" / "pvp_corners.json")}});
        folder.Write("modes/modes.json", R"({"version": 1, "modes": ["a.json", "b.json"]})");
        folder.Write("modes/b.json", ModeText("b", kShippedRules, "{}", R"(["pvp_training_v1"])"));
        folder.Write("expeditions/expeditions.json", R"({"version": 1, "expeditions": ["c.json"]})");
        folder.Write("expeditions/c.json", ExpeditionText("c", R"([{"arena": "pvp_corners_v1", "mode": "room"}])"));
        std::string error;
        const auto loaded = PW::LoadGameContent(folder.root.string(), error);
        REQUIRE_MESSAGE(loaded.has_value(), "[pvp-exp-leg-only-mode] " << error);
        CHECK_FALSE(loaded->Offers(1, 0));
        // No mode at all: a only plays the training too.
        folder.Write("modes/a.json", ModeText("a", kShippedRules, "{}", R"(["pvp_training_v1"])"));
        refused(folder, "no expedition is offered to a room of any installed mode");
    }
    {
        ContentFolder folder;
        std::string error;
        const auto loaded = PW::LoadGameContent(folder.root.string(), error);
        REQUIRE_MESSAGE(loaded.has_value(), error);
        CHECK(loaded->expeditions.size() == 1);
    }
}

TEST_CASE("world: expeditions: the shipped ones are the arenas, one leg each in the room's mode, in their order, then leave") {
    const PW::GameContent& content = *ShippedContent();
    REQUIRE_MESSAGE(content.expeditions.size() == content.arenas.size(), "[pvp-exp-shipped]");
    for (std::size_t i = 0; i < content.expeditions.size(); ++i) {
        const PW::ExpeditionContent& expedition = content.expeditions[i];
        CHECK_MESSAGE(expedition.id == content.arenas[i].id, "[pvp-exp-shipped] " << expedition.id);
        REQUIRE(expedition.legs.size() == 1);
        CHECK(expedition.legs[0].arena == i);
        CHECK_FALSE(expedition.legs[0].mode.has_value());
        CHECK(expedition.afterLast == PW::AfterLast::Leave);
        CHECK(content.FindExpedition(expedition.id) == std::optional<std::size_t>{i});
    }
    CHECK_FALSE(content.FindExpedition("no_such_trip").has_value());
}

TEST_CASE("world: expeditions: a leg plays its own mode or the room's; a room is offered what its mode plays") {
    auto content = std::make_shared<PW::GameContent>(*ShippedContent());
    const auto core = content->FindMode("core_pvp");
    const auto sandbox = content->FindMode("sandbox");
    const auto training = content->FindArena("pvp_training_v1");
    const auto corners = content->FindArena("pvp_corners_v1");
    REQUIRE((core && sandbox && training && corners));
    // The room's mode on the corners; the sandbox's own training, then the room's mode on the corners.
    content->expeditions = {PW::ExpeditionContent{"trip", "旅", {{*corners, std::nullopt}}, PW::AfterLast::Leave},
                            PW::ExpeditionContent{"fixed", "固定", {{*training, *sandbox}, {*corners, std::nullopt}}, PW::AfterLast::First}};
    const auto first = content->Leg(0, 0, *core);
    CHECK(first.arena == *corners);
    CHECK_MESSAGE(first.mode == *core, "[pvp-exp-leg] the room's leg plays the room's mode");
    CHECK_MESSAGE(content->Leg(0, 0, *sandbox).mode == *sandbox, "[pvp-exp-leg] the room's leg plays the room's mode");
    const auto own = content->Leg(1, 0, *core);
    CHECK(own.arena == *training);
    CHECK_MESSAGE(own.mode == *sandbox, "[pvp-exp-leg] a leg of its own mode plays it, whatever the room's");
    const auto second = content->Leg(1, 1, *sandbox);
    CHECK(second.arena == *corners);
    CHECK_MESSAGE(second.mode == *sandbox, "[pvp-exp-leg]");
    CHECK_MESSAGE(content->Offers(*core, 0), "[pvp-exp-offers]");
    CHECK_FALSE_MESSAGE(content->Offers(*sandbox, 0), "[pvp-exp-offers] the sandbox does not play the corners");
    CHECK_MESSAGE(content->Offers(*core, 1), "[pvp-exp-offers]");
    CHECK_FALSE_MESSAGE(content->Offers(*sandbox, 1), "[pvp-exp-offers] its second leg is the room's, on the corners");
}
