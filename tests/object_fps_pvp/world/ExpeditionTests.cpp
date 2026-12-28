// The game's expeditions (world/Expeditions.hpp; safehouse research #414, section 6.4.4; safehouse phase 1 declaration,
// E1, T; map-is-map declaration 4): what a room chooses as its map, read from the content; the shipped ones. A leg is an
// arena and a stage: any team rule plays it.
#include <doctest/doctest.h>

#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/Expeditions.hpp"

#include <filesystem>
#include <string>
#include <vector>

using namespace object_fps_pvp::test;

namespace {

// An expedition file's text.
std::string ExpeditionText(const std::string& id, const std::string& legs = R"([{"arena": "pvp_training_v1", "stage": "training"}])",
                           const std::string& afterLast = R"("leave")", const std::string& afterFailure = R"("leave")") {
    return R"({"version": 4, "id": ")" + id + R"(", "name": "N", "legs": )" + legs + R"(, "after_last": )" + afterLast + R"(, "after_failure": )" +
           afterFailure + "}";
}

} // namespace

TEST_CASE("world: expeditions: a list and its files read: the legs in order, each an arena and a stage") {
    std::string error;
    const auto list = PW::ParseExpeditionList(R"({"version": 1, "expeditions": ["a.json", "b.json"]})", error);
    REQUIRE_MESSAGE(list.has_value(), error);
    CHECK(*list == std::vector<std::string>{"a.json", "b.json"});
    const auto file = PW::ParseExpedition(
        R"({"version": 4, "id": "trip", "name": "旅", "legs": [{"arena": "home", "stage": "safe"}, {"arena": "far", "stage": "wild"}], "after_last": "first", "after_failure": {"leg": 1}})", error);
    REQUIRE_MESSAGE(file.has_value(), error);
    CHECK(file->id == "trip");
    CHECK(file->name == "旅");
    REQUIRE(file->legs.size() == 2);
    CHECK(file->legs[0].arena == "home");
    CHECK_MESSAGE(file->legs[0].stage == "safe", "[pvp-stage-leg]");
    CHECK(file->legs[1].arena == "far");
    CHECK(file->legs[1].stage == "wild");
    CHECK_MESSAGE(file->afterLast == PW::AfterLast::First, "[pvp-exp-after-last]");
    CHECK_MESSAGE(file->afterFailure == std::optional<std::size_t>{1}, "[pvp-res-failure-read]");
    CHECK(PW::ParseExpedition(ExpeditionText("x"), error)->afterLast == PW::AfterLast::Leave);
    CHECK_MESSAGE(!PW::ParseExpedition(ExpeditionText("x"), error)->afterFailure.has_value(), "[pvp-res-failure-read] leave");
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
    // Version 3: a failure followed after_last; version 2: a leg was an arena alone; version 1: a leg had a mode.
    refused(R"({"version": 3, "id": "a", "name": "N", "legs": [{"arena": "x", "stage": "s"}], "after_last": "leave"})", "unsupported expedition version");
    refused(R"({"version": 2, "id": "a", "name": "N", "legs": [{"arena": "x"}], "after_last": "leave"})", "unsupported expedition version");
    refused(R"({"version": 1, "id": "a", "name": "N", "legs": [{"arena": "x"}], "after_last": "leave"})", "unsupported expedition version");
    refused(R"({"version": 4, "name": "N", "legs": [{"arena": "x", "stage": "s"}], "after_last": "leave"})", "missing member id");
    refused(ExpeditionText(""), "id is 1 to 64 characters");
    refused(ExpeditionText(std::string(65, 'a')), "id is 1 to 64 characters");
    refused(R"({"version": 4, "id": "a", "legs": [{"arena": "x", "stage": "s"}], "after_last": "leave"})", "missing member name");
    refused(ExpeditionText("a", R"({"arena": "x", "stage": "s"})"), "legs is not an array");
    refused(ExpeditionText("a", "[]"), "legs is empty");
    refused(ExpeditionText("a", R"([{"stage": "s"}])"), "missing member arena");
    refused(ExpeditionText("a", R"([{"arena": "x"}])"), "missing member stage");
    refused(ExpeditionText("a", R"([{"arena": "", "stage": "s"}])"), "leg 0 names no arena");
    refused(ExpeditionText("a", R"([{"arena": "x", "stage": "s"}, {"arena": "y", "stage": ""}])"), "leg 1 names no stage");
    // A leg names its stage, not a team rule (map-is-map declaration 4).
    refused(ExpeditionText("a", R"([{"arena": "x", "stage": "s", "mode": "room"}])"), "a leg takes no 'mode'");
    refused(ExpeditionText("a", R"([{"arena": "x", "stage": "s"}])", R"("next")"), "after_last is not \"first\" or \"leave\": next");
    refused(R"({"version": 4, "id": "a", "name": "N", "legs": [{"arena": "x", "stage": "s"}]})", "missing member after_last");
    refused(R"({"version": 4, "id": "a", "name": "N", "legs": [{"arena": "x", "stage": "s"}], "after_last": "leave"})", "missing member after_failure");
    const auto failureRefused = [&](const std::string& afterFailure, const std::string& expected) {
        refused(ExpeditionText("a", R"([{"arena": "x", "stage": "s"}, {"arena": "y", "stage": "s"}])", R"("leave")", afterFailure), expected);
    };
    failureRefused(R"("first")", "after_failure is not \"leave\" or a leg: first");
    failureRefused("0", "after_failure");
    failureRefused("{}", "missing member leg");
    failureRefused(R"({"leg": 2})", "after_failure.leg is 2, of 2 legs");
    failureRefused(R"({"leg": -1})", "after_failure.leg");
    failureRefused(R"({"leg": 0.5})", "after_failure.leg");
    failureRefused(R"({"leg": 0, "stage": "s"})", "after_failure takes no 'stage'");
}

TEST_CASE("world: expeditions: a leg names an installed arena and an installed stage") {
    const PW::GameContent& content = *ShippedContent();
    const auto corners = content.FindArena("pvp_corners_v1");
    const auto training = content.FindArena("pvp_training_v1");
    const auto field = content.FindStage("field");
    const auto trainingStage = content.FindStage("training");
    REQUIRE((corners && training && field && trainingStage));
    const auto resolve = [&](const std::string& text, std::string& error) {
        const auto file = PW::ParseExpedition(text, error);
        REQUIRE_MESSAGE(file.has_value(), error);
        return PW::ResolveExpedition(*file, content.arenas, content.rules.stages, error);
    };
    std::string error;
    const auto good = resolve(ExpeditionText("trip", R"([{"arena": "pvp_training_v1", "stage": "training"}, {"arena": "pvp_corners_v1", "stage": "field"}])",
                                             R"("first")", R"({"leg": 1})"),
                              error);
    REQUIRE_MESSAGE(good.has_value(), error);
    CHECK(good->id == "trip");
    REQUIRE(good->legs.size() == 2);
    CHECK(good->legs[0].arena == *training);
    CHECK_MESSAGE(good->legs[0].stage == *trainingStage, "[pvp-stage-leg]");
    CHECK(good->legs[1].arena == *corners);
    CHECK_MESSAGE(good->legs[1].stage == *field, "[pvp-stage-leg]");
    CHECK(good->afterLast == PW::AfterLast::First);
    CHECK_MESSAGE(good->afterFailure == std::optional<std::size_t>{1}, "[pvp-res-failure-read] resolved");
    std::string why;
    CHECK_FALSE(resolve(ExpeditionText("a", R"([{"arena": "pvp_training_v1", "stage": "field"}, {"arena": "no_such_arena", "stage": "field"}])"), why).has_value());
    CHECK_MESSAGE(why.find("leg 1: no installed arena has the id 'no_such_arena'") != std::string::npos, "[pvp-exp-resolve] " << why);
    CHECK_FALSE(resolve(ExpeditionText("a", R"([{"arena": "pvp_training_v1", "stage": "field"}, {"arena": "pvp_corners_v1", "stage": "no_such_stage"}])"), why)
                    .has_value());
    CHECK_MESSAGE(why.find("leg 1: no installed stage has the id 'no_such_stage'") != std::string::npos, "[pvp-stage-leg-resolve] " << why);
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
        folder.Write("expeditions/a.json", ExpeditionText("a", R"([{"arena": "pvp_corners_v1", "stage": "field"}])"));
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

TEST_CASE("world: expeditions: the shipped ones are the safehouse's, the first, then the other arenas in their order, one leg each, then leave; the training ground's on the training stage, the safehouse's on the safehouse stage, then the extraction map on the raid stage, then the safehouse again; last, the one that tests carrying") {
    const PW::GameContent& content = *ShippedContent();
    const auto training = content.FindStage("training");
    const auto field = content.FindStage("field");
    const auto safehouse = content.FindStage("safehouse");
    const auto raid = content.FindStage("raid");
    REQUIRE((training && field && safehouse && raid));
    const auto stageOf = [&](const std::string& id) {
        if (id == "pvp_training_v1") return *training;
        return id == "safehouse_team" ? *safehouse : *field;
    };
    REQUIRE_MESSAGE(content.expeditions.size() == content.arenas.size() + 1, "[pvp-exp-shipped]");
    // What a new player is offered, alone or making a room (pvp-extraction-loop declaration 2.4a).
    CHECK_MESSAGE(content.expeditions.front().id == "safehouse_team", "[pvp-default-map] " << content.expeditions.front().id);
    for (std::size_t i = 0; i < content.arenas.size(); ++i) {
        const PW::ExpeditionContent& expedition = content.expeditions[i];
        CAPTURE(expedition.id);
        // The safehouse's arena is the last one.
        const std::size_t arena = i == 0 ? content.arenas.size() - 1 : i - 1;
        CHECK_MESSAGE(expedition.id == content.arenas[arena].id, "[pvp-exp-shipped] " << expedition.id);
        REQUIRE(!expedition.legs.empty());
        CHECK(expedition.legs[0].arena == arena);
        // The training ground does not touch the save, nor does the safehouse (safehouse phase 1 declaration S1-b); every
        // other map is a field (map-is-map declaration 4).
        CHECK_MESSAGE(expedition.legs[0].stage == stageOf(expedition.id), "[pvp-stage-shipped] " << expedition.id);
        CHECK(content.FindExpedition(expedition.id) == std::optional<std::size_t>{i});
        if (expedition.id == "safehouse_team") continue;
        CHECK(expedition.legs.size() == 1);
        CHECK(expedition.afterLast == PW::AfterLast::Leave);
        CHECK_MESSAGE(!expedition.afterFailure.has_value(), "[pvp-res-failure-shipped] " << expedition.id);
    }
    // The safehouse's (pvp-extraction-loop declaration 2.2): out to the extraction map, on the raid stage, then the
    // safehouse again.
    const auto trip = content.FindExpedition("safehouse_team");
    const auto extraction = content.FindArena("kiriyu_extraction_250m");
    REQUIRE((trip && extraction));
    const PW::ExpeditionContent& legs = content.expeditions[*trip];
    REQUIRE_MESSAGE(legs.legs.size() == 2, "[pvp-legs-shipped]");
    CHECK_MESSAGE(legs.legs[1].arena == *extraction, "[pvp-legs-shipped]");
    CHECK_MESSAGE(legs.legs[1].stage == *raid, "[pvp-legs-shipped]");
    CHECK_MESSAGE(legs.afterLast == PW::AfterLast::First, "[pvp-legs-shipped]");
    CHECK_MESSAGE(legs.afterFailure == std::optional<std::size_t>{0}, "[pvp-res-failure-shipped] back to the safehouse");
    CHECK_FALSE(content.FindExpedition("no_such_trip").has_value());
}

// The one that tests going on with what one carries (pvp-save-next-leg declaration 6): the shipped safehouse's map on a
// stage of its own, data only, until the shipped safehouse carries too.
TEST_CASE("world: expeditions: the carrying safehouse: the safehouse's map with the save's items on, no harm there, what one does with them as anywhere; then the raid") {
    const PW::GameContent& content = *ShippedContent();
    const auto stage = content.FindStage("safehouse_carry");
    REQUIRE_MESSAGE(stage.has_value(), "[pvp-next-shipped]");
    REQUIRE(content.expeditions.back().id == "safehouse_carry");
    const PW::ExpeditionContent& trip = content.expeditions.back();
    REQUIRE_MESSAGE(trip.legs.size() == 2, "[pvp-next-shipped]");
    CHECK_MESSAGE((trip.legs[0].arena == content.FindArena("safehouse_team") && trip.legs[0].stage == *stage), "[pvp-next-shipped]");
    CHECK_MESSAGE((trip.legs[1].arena == content.FindArena("kiriyu_extraction_250m") && trip.legs[1].stage == content.FindStage("raid")), "[pvp-next-shipped]");
    CHECK_MESSAGE((trip.afterLast == PW::AfterLast::First && trip.afterFailure == std::optional<std::size_t>{0}), "[pvp-next-shipped]");
    for (const PW::WorldEnd end : {PW::WorldEnd::Match, PW::WorldEnd::Local}) {
        const PW::RuleTables tables = content.RulesOf(end, 0, *stage).tables;
        const PW::RuleTables safehouse = content.RulesOf(end, 0, *content.FindStage("safehouse")).tables;
        const PW::RuleTables raid = content.RulesOf(end, 0, *content.FindStage("raid")).tables;
        CHECK_MESSAGE(tables.entry.Takes(), "[pvp-next-shipped]");
        CHECK_MESSAGE((tables.harm == safehouse.harm && tables.death == safehouse.death), "[pvp-next-shipped] nobody is hurt");
        CHECK_MESSAGE((!PW::CountsInRecord(tables) && PW::CountsInRecord(raid)), "[pvp-next-shipped] the raid alone is in the record");
        CHECK_MESSAGE(tables.playerActions == raid.playerActions, "[pvp-next-shipped] guns fire, items are dropped and taken");
    }
}

// ---- E2-a: the leg after each leg (safehouse-phase2 declaration).

TEST_CASE("world: expeditions: the leg after each leg: the next in order; after the last, the first again or none") {
    const auto trip = [](const std::size_t legs, const PW::AfterLast after) {
        PW::ExpeditionContent expedition;
        expedition.id = "trip";
        expedition.legs.resize(legs);
        expedition.afterLast = after;
        return expedition;
    };
    using Next = std::optional<std::size_t>;
    CHECK_MESSAGE(PW::LegAfter(trip(1, PW::AfterLast::Leave), 0) == Next{}, "[pvp-legs-after] one leg, leave");
    CHECK_MESSAGE(PW::LegAfter(trip(1, PW::AfterLast::First), 0) == Next{0}, "[pvp-legs-after] one leg, first");
    CHECK_MESSAGE(PW::LegAfter(trip(2, PW::AfterLast::First), 0) == Next{1}, "[pvp-legs-after] two legs, first");
    CHECK_MESSAGE(PW::LegAfter(trip(2, PW::AfterLast::First), 1) == Next{0}, "[pvp-legs-after] two legs, first");
    CHECK_MESSAGE(PW::LegAfter(trip(3, PW::AfterLast::Leave), 0) == Next{1}, "[pvp-legs-after] three legs, leave");
    CHECK_MESSAGE(PW::LegAfter(trip(3, PW::AfterLast::Leave), 1) == Next{2}, "[pvp-legs-after] three legs, leave");
    CHECK_MESSAGE(PW::LegAfter(trip(3, PW::AfterLast::Leave), 2) == Next{}, "[pvp-legs-after] three legs, leave");
}
