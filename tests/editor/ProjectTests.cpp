// Opening a game by its folder, finding its build and asking its program (InspectProbe.cpp stands for it).
#include "editor/foundation/GameProgram.hpp"
#include "editor/foundation/Project.hpp"

#include "TestSupport.hpp"

#include "engine/json/Writer.hpp"

#include <atomic>
#include <chrono>
#include <memory>
#include <thread>

using namespace editor;
using namespace editor_tests;
namespace fs = std::filesystem;
namespace Json = GYO::Engine::Json;

namespace {

// bake.json of a build whose inspect is that file (none when empty).
void WriteBake(const fs::path& build, const std::string& inspect) {
    std::string text;
    Json::Writer writer(text);
    writer.BeginObject();
    writer.Key("version");
    writer.Int(1);
    if (!inspect.empty()) {
        writer.Key("programs");
        writer.BeginObject();
        writer.Key("inspect");
        writer.String(inspect);
        writer.EndObject();
    }
    writer.EndObject();
    REQUIRE(writer.Finish().has_value());
    WriteFile(build / "content/object_fps_pvp/bake.json", text);
}

GameBuild ProbeBuild() {
    GameBuild build;
    build.programs["inspect"] = GYO_EDITOR_INSPECT_PROBE;
    return build;
}

const CheckRequest kRequest{"/repo/assets/object_fps_pvp", {{"scenes/kiriyu_extraction_250m.json", "/work/candidate.json"}}};

} // namespace

TEST_CASE("a game opens from its content files: maps, lists, the player's size") {
    const auto root = MakeProject("project-open");
    const Project project = Need(OpenProject(ProjectFolder(root)));
    CHECK(project.problems.empty());
    CHECK(project.PathOf("scenes/town.json") == Utf8(ContentFolder(root) / "scenes/town.json"));
    REQUIRE(project.maps.size() == 2);
    CHECK(project.maps[0].id == "town");
    CHECK(project.maps[0].scene == "scenes/town.json");
    CHECK_FALSE(project.maps[1].scene.has_value());
    CHECK(project.lists.at("loot_tables") == std::vector<std::string>{"crate", "rare"});
    CHECK(project.lists.at("timelines") == std::vector<std::string>{"sample.leave"});
    REQUIRE(project.player.has_value());
    CHECK(project.player->radius == 0.35);
}

TEST_CASE("what cannot be read is said, and the rest of the game opens") {
    const auto root = MakeProject("project-broken");
    const auto content = ContentFolder(root);
    WriteFile(content / "loot/crate.json", "{");
    WriteFile(content / "maps/bare.json", R"({"id": "bare", "map": "sample.map.bare", "scene": 5})");
    WriteFile(content / "asset_catalog.json", "{");
    fs::remove(content / "characters/player/character.json");
    const Project project = Need(OpenProject(ProjectFolder(root)));
    CHECK(project.maps.size() == 1);
    // Not an empty list: nothing is said about references to it.
    CHECK_FALSE(project.lists.contains("loot_tables"));
    CHECK(project.lists.contains("merchants"));
    CHECK_FALSE(project.player.has_value());
    CHECK_FALSE(project.lists.contains("timelines"));
    std::vector<std::string> said;
    for (const Problem& problem : project.problems) {
        said.push_back(std::get<Phrase>(problem.message).word);
        CHECK(Words::Foundation().Has(said.back()));
    }
    CHECK(said == std::vector<std::string>{"project.map", "project.catalog", "project.list", "project.player"});

    const auto none = OpenProject(Utf8(root));
    REQUIRE_FALSE(none.has_value());
    CHECK(none.error().code == ErrorCode::NotAProject);
}

TEST_CASE("the build asked is the one whose inspect is newest") {
    const auto root = MakeProject("project-build");
    const auto builds = root / "build/target/_build";
    const std::string folder = ProjectFolder(root);
    CHECK(FindBuild(folder, "object_fps_pvp").error().code == ErrorCode::NotBuilt);
    WriteBake(builds / "unbuilt", Utf8(root / "gone"));
    WriteBake(builds / "older-format", "");
    CHECK(FindBuild(folder, "object_fps_pvp").error().code == ErrorCode::NotBuilt);
    const auto now = fs::file_time_type::clock::now();
    for (const auto& [name, age] : {std::pair{"a", 3}, std::pair{"b", 1}, std::pair{"c", 2}}) {
        WriteFile(root / name, "program");
        fs::last_write_time(root / name, now - std::chrono::hours(age));
        WriteBake(builds / name, Utf8(root / name));
    }
    const GameBuild build = Need(FindBuild(folder, "object_fps_pvp"));
    CHECK(build.directory == Utf8(builds / "b"));
}

TEST_CASE("the game is asked in the contract's words, and its answer read") {
    const auto folder = WorkFolder("check-ask");
    WriteFile(folder / "given_answer.json", ReadFile(kContract / "check_answer_problems.json"));
    const CheckAnswer answer = Need(CheckGame(ProbeBuild(), kRequest, Utf8(folder / "work")));
    CHECK(answer.Checked("scenes/kiriyu_extraction_250m.json"));
    REQUIRE(answer.problems.size() == 2);
    CHECK(answer.problems[0].object == 802);
    CHECK(answer.problems[0].member == "slots");
    CHECK(answer.problems[0].Message(Words::Foundation(), Language::English) == "Too few slots for what the loot table can give");
    // Without a sentence of the game's, the editor's.
    CHECK(answer.problems[1].Message(Words::Foundation(), Language::English) == "The game cannot read this");
    CHECK(fs::is_empty(folder / "work"));

    // The contract's example of a question, to the byte.
    CHECK(ReadFile(folder / "asked.json") == ReadFile(kContract / "check_request.json"));
}

TEST_CASE("an answer whose problem names its file wrongly is not taken for one with nothing to hold a save back") {
    const auto reads = [](const std::string& path) {
        return ParseCheckAnswer(R"({"schema": "gyo.check_answer", "version": 1, "checked": ["scenes/town.json"],
            "problems": [{"path": )" + path + R"(, "detail": "width is not positive"}]})").has_value();
    };
    CHECK(reads("\"scenes/town.json\""));
    CHECK_FALSE(reads("5"));
}

TEST_CASE("a program that gives no answer is a failure with what it said") {
    const auto folder = WorkFolder("check-fails");
    const std::string work = Utf8(folder / "work");
    const auto silent = CheckGame(ProbeBuild(), kRequest, work);
    REQUIRE_FALSE(silent.has_value());
    CHECK(silent.error().code == ErrorCode::ProgramFailed);
    WriteFile(folder / "given_answer.json", ReadFile(kContract / "check_answer_clean.json"));
    WriteFile(folder / "given_status", "1");
    const auto failed = CheckGame(ProbeBuild(), kRequest, work);
    REQUIRE_FALSE(failed.has_value());
    CHECK(failed.error().code == ErrorCode::ProgramFailed);
    CHECK(failed.error().detail.find("said by the probe") != std::string::npos);
    CHECK(CheckGame(GameBuild{}, kRequest, work).error().code == ErrorCode::NotBuilt);
    GameBuild gone;
    gone.programs["inspect"] = Utf8(folder / "gone");
    CHECK(CheckGame(gone, kRequest, work).error().code == ErrorCode::NotBuilt);
}

TEST_CASE("a check in the background is answered once, and past its limit no more") {
    using Clock = BackgroundCheck::Clock;
    const Clock::time_point start{};
    const auto open = std::make_shared<std::atomic<bool>>(false);
    const auto ask = [open]() -> Result<CheckAnswer> {
        while (!*open) std::this_thread::yield();
        return CheckAnswer{{"a"}, {}};
    };
    BackgroundCheck late(ask, start);
    CHECK_FALSE(late.Poll(start + BackgroundCheck::kLimit - std::chrono::milliseconds(1)).has_value());
    const auto timedOut = late.Poll(start + BackgroundCheck::kLimit);
    REQUIRE(timedOut.has_value());
    CHECK(timedOut->error().code == ErrorCode::TimedOut);
    *open = true;
    BackgroundCheck check(ask, start);
    std::optional<Result<CheckAnswer>> answer;
    while (!answer) answer = check.Poll(start);
    CHECK((*answer)->Checked("a"));
    CHECK_FALSE(check.Poll(start).has_value());
    CHECK_FALSE(late.Poll(start + BackgroundCheck::kLimit).has_value());
}
