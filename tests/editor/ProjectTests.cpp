// Opening a game by its folder, finding its build and asking its program (InspectProbe.cpp stands for it).
#include "editor/foundation/JsonRead.hpp"
#include "editor/foundation/Background.hpp"
#include "editor/foundation/GameProgram.hpp"
#include "editor/foundation/Project.hpp"
#include "editor/foundation/Settings.hpp"
#include "editor/foundation/Watch.hpp"

#include "TestSupport.hpp"

#include "engine/json/Writer.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <future>
#include <memory>
#include <string>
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

const std::string kContent = "/repo/assets/object_fps_pvp";
const Candidate kCandidate{"scenes/kiriyu_extraction_250m.json", "{\"objects\": []}\n"};

} // namespace

TEST_CASE("a build says by which command its content is brought up to date") {
    const auto build = WorkFolder("project-command");
    const auto commandOf = [&](const std::string& written) {
        WriteFile(build / "content/object_fps_pvp/bake.json", R"({"version": 1, "command": )" + written + "}");
        return ReadBuild(Utf8(build), "object_fps_pvp");
    };
    CHECK(Need(commandOf(R"(["cmake", "--build", "a folder"])")).command == std::vector<std::string>{"cmake", "--build", "a folder"});
    CHECK_FALSE(commandOf(R"("cmake")").has_value());
    CHECK_FALSE(commandOf(R"(["cmake", 1])").has_value());
}

TEST_CASE("a build says where the private animations it carries are, and the game is told") {
    const auto folder = WorkFolder("project-private");
    const auto told = [&](const std::string& member) {
        WriteFile(folder / "content/object_fps_pvp/bake.json", R"({"version": 1)" + member + "}");
        return ReadBuild(Utf8(folder), "object_fps_pvp");
    };
    CHECK_FALSE(Need(told("")).privateAssets.has_value());
    CHECK(Need(told(R"(, "private_assets": "/a pack/object_fps_pvp")")).privateAssets == "/a pack/object_fps_pvp");
    CHECK_FALSE(told(R"(, "private_assets": true)").has_value());
    CHECK_FALSE(told(R"(, "private_assets": "")").has_value());

    // As the contract's example, to the byte.
    const CheckRequest request{kContent, {{kCandidate.path, "/work/candidate.json"}}, "/repo/assets/private/object_fps_pvp"};
    CHECK(WriteCheckRequest(request) == ReadFile(kContract / "check_request_private.json"));
    WriteFile(folder / "given_answer.json", ReadFile(kContract / "check_answer_clean.json"));
    GameBuild build = ProbeBuild();
    const auto asked = [&] {
        REQUIRE(CheckGame(build, kContent, {}, Utf8(folder / "work")).has_value());
        std::string question;
        for (const auto& one : fs::directory_iterator(folder / "asked")) question = ReadFile(one.path());
        fs::remove_all(folder / "asked");
        return question;
    };
    CHECK(asked().find("private_assets") == std::string::npos);
    build.privateAssets = "/a pack/object_fps_pvp";
    CHECK(asked().find(R"("private_assets": "/a pack/object_fps_pvp")") != std::string::npos);
}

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

TEST_CASE("a list of some kinds of assets has those registered as one of them, a list of a type all of it") {
    const auto root = MakeProject("project-kinds");
    const auto after = [](const fs::path& file, const std::string& what, const std::string& added) {
        std::string text = ReadFile(file);
        REQUIRE(text.find(what) != std::string::npos);
        WriteFile(file, text.insert(text.find(what) + what.size(), added));
    };
    const auto description = root / "games/object_fps_pvp/editor/description.json";
    const std::string lists = R"("doors": {"label": {"ja": "扉", "en": "Doors"}, "catalog_type": "sound", "asset_kind": ["door", "gate"]},
                                 "sounds": {"label": {"ja": "音", "en": "Sounds"}, "catalog_type": "sound"}, )";
    const std::string kind = R"(, "label": {"ja": "音", "en": "Sound"}, "holds": "sound", "path": "audio/{file}", "id": )";
    after(description, "{", R"("assets": {"kinds": [{"name": "door")" + kind + R"("sample.door.{name}"}, {"name": "gate")" + kind +
                                R"("sample.gate.{name}"}, {"name": "wind")" + kind + R"("sample.wind.{name}"}]}, )");
    after(description, "\"lists\": {", lists);
    after(ContentFolder(root) / "asset_catalog.json", "\"assets\": [",
          R"({"id": "sample.door.open", "type": "sound", "path": "audio/open.wav"}, {"id": "sample.wind.low", "type": "sound", "path": "audio/low.wav"},
             {"id": "sample.gate.open", "type": "sound", "path": "audio/gate.wav"}, {"id": "sample.door.far", "type": "sound", "path": "far.wav"},
             {"id": "sample.door.text", "type": "text", "path": "audio/text.txt"}, )");
    const Project project = Need(OpenProject(ProjectFolder(root)));
    CHECK(project.lists.at("doors") == std::vector<std::string>{"sample.door.open", "sample.gate.open"});
    CHECK(project.lists.at("sounds") == std::vector<std::string>{"sample.door.open", "sample.wind.low", "sample.gate.open", "sample.door.far"});
}

TEST_CASE("from a folder inside a game the game is found, the nearest one above") {
    const auto root = MakeProject("project-above");
    const std::string game = ProjectFolder(root);
    const auto found = ProjectAbove(game + "/editor/deeper/than/that");
    REQUIRE(found.has_value());
    CHECK(found->folder == Need(OpenProject(game)).folder);
    // The folder itself is not above it.
    CHECK_FALSE(ProjectAbove(game).has_value());
    // One that is a game but does not read is not passed over for another above it.
    WriteFile(root / "games/object_fps_pvp/inner/editor/description.json", "{}");
    CHECK_FALSE(ProjectAbove(game + "/inner/editor").has_value());
}

TEST_CASE("above a drive there is nothing, not the folder one is in") {
    // Only where paths begin with a drive.
    const auto root = MakeProject("project-drive");
    if (!root.has_root_name()) return;
    const auto before = std::filesystem::current_path();
    std::filesystem::current_path(root / "games/object_fps_pvp");
    const auto found = ProjectAbove(root.root_name().string() + "/no-such-folder");
    std::filesystem::current_path(before);
    CHECK_FALSE(found.has_value());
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

TEST_CASE("the player has a size when the file gives both of its numbers") {
    const auto root = MakeProject("project-player");
    for (const char* const file : {R"({"body": 5})", R"({"body": {"height": 1.8}})", R"({"body": {"radius": 0.35}})"}) {
        CAPTURE(file);
        WriteFile(ContentFolder(root) / "characters/player/character.json", file);
        const Project project = Need(OpenProject(ProjectFolder(root)));
        CHECK_FALSE(project.player.has_value());
        CHECK(project.problems.size() == 1);
    }
}

TEST_CASE("the build asked is the one whose inspect is newest") {
    const auto root = MakeProject("project-build");
    const auto builds = root / "build/target/_build";
    const std::string folder = ProjectFolder(root);
    WriteBake(builds / "unbuilt", Utf8(root / "gone"));
    WriteBake(builds / "older-format", "");
    WriteFile(builds / "broken/content/object_fps_pvp/bake.json", "{");
    const auto none = FindBuild(folder, "object_fps_pvp");
    REQUIRE_FALSE(none.has_value());
    CHECK(none.error().code == ErrorCode::NotBuilt);
    CHECK(none.error().detail.find("broken") != std::string::npos);
    const auto now = fs::file_time_type::clock::now();
    for (const auto& [name, age] : {std::pair{"a", 3}, std::pair{"b", 1}, std::pair{"c", 2}}) {
        WriteFile(root / name, "program");
        fs::last_write_time(root / name, now - std::chrono::hours(age));
        WriteBake(builds / name, Utf8(root / name));
    }
    const GameBuild build = Need(FindBuild(folder, "object_fps_pvp"));
    CHECK(build.directory == Utf8(builds / "b"));
    // A checkout inside this one, not built: the other's program would answer for another version of the game.
    // A linked worktree's .git is a file, a clone's a folder.
    WriteFile(root / "inner/worktree/.git", "gitdir: elsewhere\n");
    fs::create_directories(root / "inner/clone/.git");
    for (const std::string checkout : {"worktree", "clone"}) {
        CAPTURE(checkout);
        const auto inner = root / "inner" / checkout / "games/object_fps_pvp";
        CHECK_FALSE(FindBuild(Utf8(inner), "object_fps_pvp").has_value());
    }
}

TEST_CASE("a build that is unpacked anywhere says where its programs are from its bake.json") {
    const auto root = WorkFolder("relative-programs");
    WriteBake(root / "pack", "../../../bin/inspect.exe");
    CHECK(Need(ReadBuild(Utf8(root / "pack"), "object_fps_pvp")).Inspect() == Utf8(root / "bin/inspect.exe"));
    WriteBake(root / "pack", Utf8(root / "elsewhere/inspect"));
    CHECK(Need(ReadBuild(Utf8(root / "pack"), "object_fps_pvp")).Inspect() == Utf8(root / "elsewhere/inspect"));
    WriteBake(root / "pack", "..\\inspect.exe");
    CHECK_FALSE(ReadBuild(Utf8(root / "pack"), "object_fps_pvp").has_value());
    // As tools/pack_editor.py puts it: found from the game's folder.
    WriteBake(root / "bin/build/target/_build/pack", "../../../../../../inspect.exe");
    WriteFile(root / "bin/inspect.exe", "program");
    CHECK(Need(FindBuild(Utf8(root / "bin/games/object_fps_pvp"), "object_fps_pvp")).Inspect() == Utf8(root / "bin/inspect.exe"));
}

TEST_CASE("a build chosen by hand is asked though another is newer, and none is asked in its place") {
    const auto root = MakeProject("project-chosen-build");
    const auto builds = root / "build/target/_build";
    WriteFile(root / "program", "program");
    WriteFile(root / "chosen", "program");
    WriteBake(builds / "newest", Utf8(root / "program"));
    WriteBake(root / "elsewhere", Utf8(root / "chosen"));
    WriteBake(root / "silent", "");
    const Project project = Need(OpenProject(ProjectFolder(root)));
    const Workspace workspace(Utf8(root / "user"), "object_fps_pvp", project.folder, Utf8(ContentFolder(root)));
    CHECK(Need(BuildToAsk(project, workspace)).directory == Utf8(builds / "newest"));
    LastView view;
    view.build = Utf8(root / "elsewhere");
    REQUIRE(WriteLastView(workspace, view).has_value());
    CHECK(Need(BuildToAsk(project, workspace)).directory == view.build);
    fs::remove(root / "chosen");
    const auto gone = BuildToAsk(project, workspace);
    REQUIRE_FALSE(gone.has_value());
    CHECK(gone.error().code == ErrorCode::NotBuilt);
    CHECK_FALSE(ReadBuildToAsk(Utf8(root / "silent"), "object_fps_pvp").has_value());
}

TEST_CASE("the game's program writes its description, and nothing of it stays") {
    const auto folder = WorkFolder("describe");
    const std::string work = Utf8(folder / "work");
    CHECK(DescribeGame(ProbeBuild(), work).error().code == ErrorCode::ProgramFailed);
    WriteFile(folder / "given_description.json", "as it is\n");
    CHECK(Need(DescribeGame(ProbeBuild(), work)) == "as it is\n");
    CHECK(fs::is_empty(folder / "work"));
}

TEST_CASE("a watch tells once of a file that changed, came or went, and looks once a second") {
    using std::chrono::milliseconds;
    const auto folder = WorkFolder("watch");
    WriteFile(folder / "a", "1");
    WriteFile(folder / "gone", "1");
    Watch watch({See(Utf8(folder / "a")), See(Utf8(folder / "gone")), See(Utf8(folder / "new"))});
    Watch::Clock::time_point now{};
    const auto looks = [&](const milliseconds later = Watch::kEvery) { return watch.Look(now += later); };
    CHECK_FALSE(looks());
    WriteFile(folder / "a", "22");
    CHECK_FALSE(looks(Watch::kEvery - milliseconds(1)));
    CHECK(looks(milliseconds(1)));
    CHECK_FALSE(looks());
    fs::last_write_time(folder / "a", fs::file_time_type::clock::now() - std::chrono::hours(1)); // of the same size
    CHECK(looks());
    WriteFile(folder / "new", "1");
    CHECK(looks());
    fs::remove(folder / "gone");
    CHECK(looks());
    CHECK_FALSE(looks());
}

TEST_CASE("what a project is read from: its description, the maps, the lists and the catalogs") {
    const auto root = MakeProject("project-sources");
    std::vector<SeenFile> sources;
    REQUIRE(OpenProject(ProjectFolder(root), &sources).has_value());
    std::vector<std::string> files;
    for (const SeenFile& source : sources) files.push_back(source.path);
    std::ranges::sort(files);
    std::vector<std::string> wanted{DescriptionPath(ProjectFolder(root))};
    for (const char* const file : {"maps/arenas.json", "maps/town.json", "maps/bare.json", "loot/loot.json", "loot/crate.json", "loot/sub/rare.json",
                                   "merchants/merchants.json", "merchants/a.json", "content.json", "asset_catalog.json", "characters/player/character.json"}) {
        wanted.push_back(Utf8(ContentFolder(root) / file));
    }
    std::ranges::sort(wanted);
    CHECK(files == wanted);
    // Written after it was read, and before anybody watches.
    WriteFile(ContentFolder(root) / "loot/crate.json", R"({"id": "another"})");
    CHECK(Watch(sources).Look({}));
}

TEST_CASE("the game is asked in the contract's words, and its answer read") {
    const auto folder = WorkFolder("check-ask");
    WriteFile(folder / "given_answer.json", ReadFile(kContract / "check_answer_problems.json"));
    const CheckAnswer answer = Need(CheckGame(ProbeBuild(), kContent, {kCandidate}, Utf8(folder / "work")));
    CHECK(answer.Checked("scenes/kiriyu_extraction_250m.json"));
    REQUIRE(answer.problems.size() == 2);
    CHECK(answer.problems[0].object == 802);
    CHECK(answer.problems[0].member == "slots");
    CHECK(answer.problems[0].Message(Words::Foundation(), Language::English) == "Too few slots for what the loot table can give");
    // Without a sentence of the game's, the editor's.
    CHECK(answer.problems[1].Message(Words::Foundation(), Language::English) == "The game cannot read this");
    CHECK(fs::is_empty(folder / "work"));

    REQUIRE(AskedAbout(folder).size() == 1);
    CHECK(ReadFile(AskedAbout(folder).front()) == kCandidate.text);

    // Several at once, each for its own path, and none: what is on the disk.
    const auto asked = [&](const std::string& name, const std::vector<Candidate>& candidates) {
        const auto given = WorkFolder(name);
        WriteFile(given / "given_answer.json", ReadFile(kContract / "check_answer_clean.json"));
        REQUIRE(CheckGame(ProbeBuild(), kContent, candidates, Utf8(given / "work")).has_value());
        CHECK(fs::is_empty(given / "work"));
        std::string paths;
        for (const auto& one : fs::directory_iterator(given / "asked_paths")) paths += ReadFile(one.path());
        for (const fs::path& text : AskedAbout(given)) paths += ReadFile(text);
        return paths;
    };
    CHECK(asked("check-several", {{"loot/a.json", "1"}, {"loot/loot.json", "2"}}) == "loot/a.json\nloot/loot.json\n12");
    CHECK(asked("check-none", {}).empty());

    // The contract's example of a question, to the byte.
    CHECK(WriteCheckRequest({kContent, {{kCandidate.path, "/work/candidate.json"}}}) == ReadFile(kContract / "check_request.json"));
}

TEST_CASE("a question asked while another waits has files of its own: both are answered") {
    const auto all = WorkFolder("check-two");
    // Often, as what goes wrong between the two is a matter of when; until it does, as each may then wait to the end.
    bool isAnswered = true;
    for (int round = 0; round < 20 && isAnswered; ++round) {
        CAPTURE(round);
        const auto folder = all / std::to_string(round);
        WriteFile(folder / "given_answer.json", ReadFile(kContract / "check_answer_problems.json"));
        WriteFile(folder / "given_wait", "");
        const auto ask = [&](const std::string& text) {
            return std::async(std::launch::async, [&folder, text] {
                const auto answer = CheckGame(ProbeBuild(), kContent, {Candidate{kCandidate.path, text}}, Utf8(folder / "work"));
                return answer ? std::string() : GYO::Engine::Base::Describe(answer.error());
            });
        };
        auto first = ask("1");
        auto second = ask("2");
        const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(20);
        while (AskedAbout(folder).size() < 2 && std::chrono::steady_clock::now() < end) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        fs::remove(folder / "given_wait");
        const std::string wrong = first.get() + second.get();
        CHECK(wrong == "");
        std::string asked;
        for (const fs::path& one : AskedAbout(folder)) asked += ReadFile(one);
        CHECK((asked == "12" || asked == "21"));
        isAnswered = wrong.empty() && asked.size() == 2;
    }
}

TEST_CASE("an answer whose problem names its file wrongly is not taken for one with nothing to hold a save back") {
    const auto reads = [](const std::string& path) {
        return ParseCheckAnswer(R"({"schema": "gyo.check_answer", "version": 1, "checked": ["scenes/town.json"],
            "problems": [{"path": )" + path + R"(, "detail": "width is not positive"}]})").has_value();
    };
    CHECK(reads("\"scenes/town.json\""));
    CHECK_FALSE(reads("5"));
    CHECK_FALSE(reads("\"scenes/../scenes/town.json\""));
    CHECK_FALSE(reads("\"scenes/town.json\", \"message\": 5"));
    CHECK_FALSE(ParseCheckAnswer(R"({"schema": "gyo.check_answer", "version": 1, "checked": ["scenes/town.json"],
        "problems": [{"object": 802, "detail": "width is not positive"}]})").has_value());
}

TEST_CASE("what the game only warns of is no problem of the file, and is said in its words or the editor's") {
    const CheckAnswer answer = Need(ParseCheckAnswer(ReadFile(kContract / "check_answer_warnings.json")));
    CHECK(answer.problems.empty());
    REQUIRE(answer.warnings.size() == 1);
    CHECK(answer.warnings[0].severity == Severity::Warning);
    CHECK(answer.warnings[0].object == 703);
    CHECK(answer.warnings[0].member == "route.points[1].at");
    CHECK(answer.warnings[0].Message(Words::Foundation(), Language::English) == "It cannot walk from point 1 to 2");
    CHECK(Need(ParseCheckAnswer(ReadFile(kContract / "check_answer_clean.json"))).warnings.empty());

    const auto warned = [](const std::string& warnings) {
        return ParseCheckAnswer(R"({"schema": "gyo.check_answer", "version": 1, "checked": [], "problems": [], "warnings": )" + warnings + "}");
    };
    const CheckAnswer silent = Need(warned(R"([{"path": "scenes/town.json", "object": 5, "detail": "x"}])"));
    CHECK(silent.warnings.at(0).Message(Words::Foundation(), Language::English) == "The game reads this, but it may not do what you meant");
    CHECK_FALSE(warned("5").has_value());
    CHECK_FALSE(warned(R"([{"path": "../town.json", "detail": "x"}])").has_value());
}

TEST_CASE("what the game did not read to its end, or had no reason to read, is in its answer") {
    const auto answered = [](const std::string& more) {
        return ParseCheckAnswer(R"({"schema": "gyo.check_answer", "version": 1, "checked": [], "problems": [])" + more + "}");
    };
    const CheckAnswer answer = Need(answered(R"(, "unread": [{"path": "loot/crate.json", "because": "items/a.json"},
        {"path": "scenes/inn.json", "object": 201, "because": "items/a.json"}], "unlisted": ["loot/new.json"])"));
    REQUIRE(answer.unread.size() == 2);
    CHECK(answer.unread[0].path == "loot/crate.json");
    CHECK_FALSE(answer.unread[0].object.has_value());
    CHECK(answer.unread[0].because == "items/a.json");
    CHECK(answer.unread[1].object == 201);
    CHECK(answer.unlisted == std::vector<std::string>{"loot/new.json"});
    CHECK(Need(answered("")).unlisted.empty()); // a game from before them
    for (const std::string more : {R"("unread": [{"path": "loot/crate.json"}])", R"("unread": [{"because": "items/a.json"}])", R"("unread": [5])",
                                   R"("unread": {})", R"("unread": [{"path": "a.json", "because": "b.json", "object": "x"}])",
                                   R"("unlisted": [5])", R"("unlisted": ["../a.json"])", R"("unlisted": "a.json")"}) {
        CAPTURE(more);
        CHECK_FALSE(answered(", " + more).has_value());
    }
    const auto cases = Need(GYO::Engine::Json::Parse(ReadFile(kContract / "data/cases.json")));
    for (const auto value : *cases.Root().AsObject()->Find("answers")->AsArray()) {
        const auto one = *value.AsObject();
        CAPTURE(std::string(*one.Find("why")->AsString()));
        CHECK(ParseCheckAnswer(detail::TextOf(*one.Find("text"))).has_value() == *one.Find("reads")->AsBool());
    }
}

TEST_CASE("a program that gives no answer is a failure with what it said") {
    const auto folder = WorkFolder("check-fails");
    const std::string work = Utf8(folder / "work");
    const auto silent = CheckGame(ProbeBuild(), kContent, {kCandidate}, work);
    REQUIRE_FALSE(silent.has_value());
    CHECK(silent.error().code == ErrorCode::ProgramFailed);
    WriteFile(folder / "given_answer.json", ReadFile(kContract / "check_answer_clean.json"));
    WriteFile(folder / "given_status", "1");
    const auto failed = CheckGame(ProbeBuild(), kContent, {kCandidate}, work);
    REQUIRE_FALSE(failed.has_value());
    CHECK(failed.error().code == ErrorCode::ProgramFailed);
    CHECK(failed.error().detail.find("said by the probe") != std::string::npos);
    CHECK(CheckGame(GameBuild{}, kContent, {kCandidate}, work).error().code == ErrorCode::NotBuilt);
    GameBuild gone;
    gone.programs["inspect"] = Utf8(folder / "gone");
    CHECK(CheckGame(gone, kContent, {kCandidate}, work).error().code == ErrorCode::NotBuilt);
}

TEST_CASE("what questions left behind is taken away after an hour") {
    const fs::path work = MakeProject("project-work") / "work";
    CleanWork(Utf8(work), std::chrono::system_clock::now()); // there is none yet
    WriteFile(work / "old.json", "{}");
    WriteFile(work / "new.json", "{}");
    fs::last_write_time(work / "old.json", fs::file_time_type::clock::now() - std::chrono::hours(2));
    CleanWork(Utf8(work), std::chrono::system_clock::now());
    CHECK_FALSE(fs::exists(work / "old.json"));
    CHECK(fs::exists(work / "new.json"));
}

TEST_CASE("a check in the background is answered once, and past its limit no more") {
    using Check = Background<CheckAnswer>;
    const Check::Clock::time_point start{};
    const auto open = std::make_shared<std::atomic<bool>>(false);
    const auto ask = [open]() -> Result<CheckAnswer> {
        while (!*open) std::this_thread::yield();
        return CheckAnswer{{"a"}, {}};
    };
    Check late(ask, kCheckLimit, start);
    CHECK_FALSE(late.Poll(start + kCheckLimit - std::chrono::milliseconds(1)).has_value());
    const auto timedOut = late.Poll(start + kCheckLimit);
    REQUIRE(timedOut.has_value());
    CHECK(timedOut->error().code == ErrorCode::TimedOut);
    CHECK(late.Running());
    *open = true;
    while (late.Running()) std::this_thread::yield();
    CHECK_FALSE(late.Poll(start + kCheckLimit).has_value());
    Check check(ask, kCheckLimit, start);
    std::optional<Result<CheckAnswer>> answer;
    while (!answer) answer = check.Poll(start);
    CHECK((*answer)->Checked("a"));
    CHECK_FALSE(check.Poll(start).has_value());
}
