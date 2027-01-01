// Playing from a place of a map (client/PlayRequest.hpp; tools-level-objects declaration 5, judgments K-7 and K-8): the
// request and the answer as the editor's own examples have them (tests/editor/contract), the leg a map is played in, and
// the save it is played with.
#include <doctest/doctest.h>

#include "SaveFolder.hpp"

#include "../world/WorldTestSupport.hpp"

#include "object_fps_pvp/client/PlayRequest.hpp"

#include "engine/json/Document.hpp"
#include "engine/json/Writer.hpp"

#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

namespace PC = object_fps_pvp::client;
namespace PW = object_fps_pvp::world;
namespace Json = GYO::Engine::Json;
using namespace object_fps_pvp::test;

namespace {

PW::ExpeditionContent Expedition(const std::string& id, const std::vector<std::size_t>& arenas) {
    PW::ExpeditionContent expedition;
    expedition.id = id;
    for (const std::size_t arena : arenas) expedition.legs.push_back({arena, 0});
    return expedition;
}

PC::PlayedLeg PlayedAt(const std::size_t expedition, const std::size_t leg) { return {expedition, leg}; }

} // namespace

TEST_CASE("client: play request: what is not one is refused, a member it does not know is passed over") {
    const auto read = [](const std::string& schema, const std::string& version, const std::string& rest) {
        std::string error;
        return PC::ParsePlayRequest(R"({"schema": ")" + schema + R"(", "version": )" + version + ", " + rest + "}", error).has_value();
    };
    const std::string rest = R"("map": "a", "at": [1, 2, 3], "yaw": 0, "answer": "/b")";
    CHECK(read("gyo.play_request", "1", rest));
    CHECK_MESSAGE(read("gyo.play_request", "1", rest + R"(, "page": "map")"), "[pvp-play-request] a member of a newer editor is passed over");
    CHECK_FALSE(read("gyo.play_answer", "1", rest));
    CHECK_FALSE(read("gyo.play_request", "2", rest));
    CHECK_FALSE(read("gyo.play_request", "1", R"("map": "", "at": [1, 2, 3], "yaw": 0, "answer": "/b")"));
    CHECK_FALSE(read("gyo.play_request", "1", R"("map": "a", "at": [1, 2, 3], "yaw": 0, "answer": "")"));
    std::string error;
    CHECK_FALSE(PC::ParsePlayRequest("{", error).has_value());
    CHECK_FALSE(error.empty());
}

TEST_CASE("client: play request: the time left is seconds more than none, and may be left out") {
    const auto read = [](const std::string& left) {
        std::string error;
        return PC::ParsePlayRequest(R"({"schema": "gyo.play_request", "version": 1, "map": "a", "at": [1, 2, 3], "yaw": 0, "answer": "/b")" + left + "}", error);
    };
    REQUIRE(read("").has_value());
    CHECK_FALSE(read("")->timeLeft.has_value());
    REQUIRE(read(R"(, "time_left": 0.5)").has_value());
    CHECK(read(R"(, "time_left": 0.5)")->timeLeft == 0.5);
    for (const char* bad : {"0", "-1", "\"20\"", "null"}) {
        CAPTURE(bad);
        CHECK_FALSE_MESSAGE(read(R"(, "time_left": )" + std::string(bad)).has_value(), "[pvp-play-time-left]");
    }
}

TEST_CASE("client: play stage: the leg's own; with time left, one that has a time limit") {
    auto content = *ShippedContent();
    const std::size_t raid = *content.FindStage("raid");
    const std::size_t field = Field();
    CHECK(PC::StageToPlay(content, field, std::nullopt) == field);
    CHECK_MESSAGE(PC::StageToPlay(content, field, 20.0) == raid, "[pvp-play-stage] the first that has one");
    CHECK(PC::StageToPlay(content, raid, 20.0) == raid);
    // Its own goes before the first.
    content.rules.stages.push_back(content.rules.stages[raid]);
    CHECK_MESSAGE(PC::StageToPlay(content, content.rules.stages.size() - 1, 20.0) == content.rules.stages.size() - 1, "[pvp-play-stage] its own");
    for (PW::StageContent& stage : content.rules.stages) stage.layer.tables.timeLimit.seconds.reset();
    CHECK_MESSAGE(PC::StageToPlay(content, raid, 20.0) == std::nullopt, "[pvp-play-stage] none has one");
    CHECK(PC::StageToPlay(content, raid, std::nullopt) == raid);
}

TEST_CASE("client: play leg: the first expedition that begins with the map, else the first that has it") {
    std::vector<object_fps_pvp::sim::ArenaContent> arenas(4);
    arenas[0].id = "home";
    arenas[1].id = "field";
    arenas[2].id = "far";
    arenas[3].id = "unused";
    const std::vector<PW::ExpeditionContent> expeditions{Expedition("round_trip", {0, 1, 2}), Expedition("other_trip", {0, 2}),
                                                         Expedition("field_only", {1}), Expedition("field_again", {1})};
    CHECK(PC::LegToPlay(expeditions, arenas, "home") == PlayedAt(0, 0));
    CHECK_MESSAGE(PC::LegToPlay(expeditions, arenas, "field") == PlayedAt(2, 0), "[pvp-play-leg] one that begins with it comes first");
    CHECK_MESSAGE(PC::LegToPlay(expeditions, arenas, "far") == PlayedAt(0, 2), "[pvp-play-leg] else the first that has it, at its leg");
    CHECK_FALSE(PC::LegToPlay(expeditions, arenas, "unused").has_value());
    CHECK_FALSE(PC::LegToPlay(expeditions, arenas, "no_such_map").has_value());

    // The shipped extraction map is a safehouse expedition's second leg too, which comes before its own.
    const auto& content = *ShippedContent();
    const auto played = PC::LegToPlay(content.expeditions, content.arenas, "kiriyu_extraction_250m");
    REQUIRE(played.has_value());
    CHECK(content.expeditions[played->expedition].id == "kiriyu_extraction_250m");
    CHECK(played->leg == 0);
}

TEST_CASE("client: play save: a profile beside the player's own, with what its save carries and nothing else of it; the own save stays as it is") {
    const SaveFolder place;
    const std::string ownPath = PC::SavePath(place.root.string() + "/mine");
    const auto ownBytes = [&] { return ContentFolder::ReadText(ownPath); };
    PC::PlayerSave save;
    save.body.items = {{"nailer_v2", "primary", 12, 0}, {"nail_ammo", "pocket_1", 0, 60}};
    save.stash = {{"nail_ammo", 0, 30}};
    save.record = {3, 5};
    PC::SaveEntry& entry = save.body.match.emplace();
    entry.request = 1;
    entry.match = 2;
    entry.user = 3;
    entry.where = PC::EntryAddress{"127.0.0.1:40000"};
    REQUIRE(PC::WriteSave(ownPath, save).has_value());
    const std::string before = ownBytes();
    REQUIRE_FALSE(before.empty());

    const auto made = PC::PrepareToolProfile(place.root.string(), "mine");
    REQUIRE(made.has_value());
    CHECK(made->problem.empty());
    const std::string toolPath = PC::SavePath(made->directory);
    CHECK_MESSAGE(toolPath != ownPath, "[pvp-play-save] played with another save than the player's");
    const auto placed = PC::ReadSave(toolPath);
    REQUIRE(placed.has_value());
    CHECK_MESSAGE(placed->body.items == save.body.items, "[pvp-play-save] what is carried is the own save's");
    CHECK_MESSAGE(!placed->body.match.has_value(), "[pvp-play-save] the game it may still be in is not taken along");
    CHECK(placed->stash.empty());
    CHECK(placed->record.games + placed->record.deaths == 0);
    CHECK_MESSAGE(ownBytes() == before, "[pvp-play-save] the own save is not written");

    // What the last such game left does not stay: no own save, and one that does not read, are empty hands.
    PC::PlayerSave left;
    left.body.items = {{"nail_ammo", "pocket_2", 0, 1}};
    left.record = {1, 1};
    REQUIRE(PC::WriteSave(toolPath, left).has_value());
    const PC::PlayerSave empty;
    const auto none = PC::PrepareToolProfile(place.root.string(), "nobody");
    REQUIRE(none.has_value());
    CHECK(none->problem.empty());
    CHECK(PC::ReadSave(toolPath).value() == empty);
    CHECK_FALSE(std::filesystem::exists(PC::SavePath(place.root.string() + "/nobody")));
    REQUIRE(PC::WriteSave(toolPath, left).has_value());
    std::ofstream(ownPath, std::ios::binary) << "{ not a save";
    const auto unread = PC::PrepareToolProfile(place.root.string(), "mine");
    REQUIRE(unread.has_value());
    CHECK_MESSAGE(PC::ReadSave(toolPath).value() == empty, "[pvp-play-save] a save that does not read is empty hands");
    CHECK_MESSAGE(!unread->problem.empty(), "[pvp-play-save] and is told");
    CHECK(ownBytes() == "{ not a save");
}

#ifdef PVP_EDITOR_CONTRACT  // the editor is in the tree

namespace {

std::string Example(const std::string& file) { return ContentFolder::ReadText(std::filesystem::path(PVP_EDITOR_CONTRACT) / file); }

Json::Document Parsed(const std::string& text) {
    auto document = Json::Parse(text);
    REQUIRE(document.has_value());
    return std::move(document).value();
}

std::string TextOf(const Json::ObjectView& object, const char* name) { return std::string(object.Find(name).value().AsString().value()); }

} // namespace

TEST_CASE("client: play request: the editor's examples read, or do not, as they say") {
    const Json::Document cases = Parsed(Example("cases.json"));
    std::size_t tried = 0;
    const auto list = cases.Root().AsObject().value().Find("cases").value().AsArray().value();
    for (const auto item : list) {
        const Json::ObjectView example = item.AsObject().value();
        if (TextOf(example, "format") != "gyo.play_request") continue;
        ++tried;
        const std::string file = TextOf(example, "file");
        std::string error;
        const bool reads = PC::ParsePlayRequest(Example(file), error).has_value();
        CHECK_MESSAGE(reads == example.Find("reads").value().AsBool().value(), "[pvp-play-request] " << file << ": " << error);
    }
    CHECK(tried >= 3);

    std::string error;
    const auto request = PC::ParsePlayRequest(Example("play_request.json"), error);
    REQUIRE_MESSAGE(request.has_value(), error);
    CHECK(request->map == "kiriyu_extraction_250m");
    CHECK(request->at.x == 128.5F);
    CHECK(request->at.y == 11.5F);
    CHECK(request->at.z == 204.0F);
    CHECK(request->yaw == 1.57F);
    CHECK(request->answer == "/work/play_answer.json");
    CHECK_FALSE(request->timeLeft.has_value());
    const auto nearEnd = PC::ParsePlayRequest(Example("play_request_time_left.json"), error);
    REQUIRE_MESSAGE(nearEnd.has_value(), error);
    CHECK(nearEnd->timeLeft == 20.0);
}

TEST_CASE("client: play request: from its file; one that is not there says so") {
    std::string error;
    const auto request = PC::ReadPlayRequest((std::filesystem::path(PVP_EDITOR_CONTRACT) / "play_request.json").generic_string(), error);
    REQUIRE_MESSAGE(request.has_value(), error);
    CHECK(request->map == "kiriyu_extraction_250m");
    CHECK_FALSE(PC::ReadPlayRequest((std::filesystem::path(PVP_EDITOR_CONTRACT) / "no_such_request.json").generic_string(), error).has_value());
    CHECK_MESSAGE(error == "it is not there", "[pvp-play-request] " << error);
}

TEST_CASE("client: play answer: it is what the editor's examples are") {
    // Numbers a float holds exactly, so the text is the same number for number.
    const auto same = [](const std::string& file, const PC::PlayAnswer& answer) {
        const Json::Document written = Parsed(PC::PlayAnswerText(answer));
        const Json::Document example = Parsed(Example(file));
        std::string ours;
        std::string theirs;
        Json::Writer oursWriter(ours);
        Json::Writer theirsWriter(theirs);
        Json::WriteValue(oursWriter, written.Root());
        Json::WriteValue(theirsWriter, example.Root());
        REQUIRE(oursWriter.Finish().has_value());
        REQUIRE(theirsWriter.Finish().has_value());
        CHECK_MESSAGE(ours == theirs, "[pvp-play-answer] " << file);
    };
    same("play_answer.json", {"kiriyu_extraction_250m", {128.5F, 11.5F, 204.0F}, false});
    same("play_answer_moved.json", {"kiriyu_extraction_250m", {25.25F, 11.5F, 219.75F}, true});
}

#endif
