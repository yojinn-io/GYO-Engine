// A map and the game's data open at once, saved by one save (K-21).
#include "editor/data/Operations.hpp"
#include "editor/data/SaveAll.hpp"
#include "editor/level/Level.hpp"

#include "RecordsExample.hpp"
#include "TownMap.hpp"

#include <array>
#include <atomic>
#include <memory>
#include <string>
#include <thread>
#include <vector>

using namespace editor;
using namespace editor_tests;

namespace {

const std::string kTown = "scenes/town.json";
const std::string kCrate = "loot/crate.json";
const std::string kInn = "loot/inn.json";

struct Both final {
    explicit Both(const std::string& name) : example(name) {}

    [[nodiscard]] Workspace Kept() const { return {Utf8(example.root / "user"), "example", Utf8(example.root)}; }
    [[nodiscard]] std::string Text(const std::string& path) const { return ReadFile(example.root / "content" / path); }

    void Turn(const int yaw) { REQUIRE(map.Set(801, "yaw", std::to_string(yaw)).has_value()); }
    void Roll(const int most) { REQUIRE(data.Set(kCrate, "pools[0].rolls", "[1, " + std::to_string(most) + "]").has_value()); }

    [[nodiscard]] Result<void> Begin(const bool isBuilt = true) {
        const auto parts = Parts();
        return save.Begin(parts, [isBuilt](const std::vector<Candidate>& candidates) {
            if (!isBuilt) return Result<CheckAnswer>(GYO::Engine::Base::Err(Error::Make(ErrorCode::NotBuilt, "no build")));
            CheckAnswer answer;
            for (const Candidate& one : candidates) answer.checked.push_back(one.path);
            return Result<CheckAnswer>(std::move(answer));
        }, {});
    }
    PendingSave::Outcomes End() {
        const auto parts = Parts();
        for (;;) {
            if (auto outcomes = save.Poll(parts, {})) return std::move(*outcomes);
            std::this_thread::yield();
        }
    }
    [[nodiscard]] std::array<Savable*, 2> Parts() { return {&map, &data}; }
    [[nodiscard]] bool IsAllInFile() const { return map.WhereKept() == KeptIn::File && data.Changed().empty() && data.Unkept().empty(); }

    Example example;
    // The catalog is there before anything is opened.
    std::shared_ptr<const Project> project = [this] {
        WriteTownMap(example.root / "content");
        example.Write("asset_catalog.json", R"({"version": 1, "assets": [{"id": "example.map.town", "type": "voxel_map", "path": "maps/town/map.json"}, )" +
                                                AssetsOfExample() + "]}");
        return std::make_shared<const Project>(Need(OpenProject(Utf8(example.root))));
    }();
    level::Level map = Need(level::Level::Open(project, Kept(), "town"));
    data::Documents data = data::Documents::Open(project, Kept());
    SharedSave save{project, Kept(), &data::PlanSave};
};

} // namespace

TEST_CASE("a map and the data are changed and saved in any order, as drafts too and while a save goes on, and both get into the game") {
    constexpr std::string_view kDoes = "mdsul"; // the map, the data, a save, one without a build, one that both are changed in
    int number = 0;
    for (const char first : kDoes) {
        for (const char second : kDoes) {
            for (const char third : kDoes) {
                const std::string story{first, second, third, 's'};
                CAPTURE(story);
                Both both("together");
                for (const char does : story) {
                    ++number;
                    if (does == 'm') both.Turn(number % 90 + 1);
                    if (does == 'd') both.Roll(number % 7 + 2);
                    if (does != 's' && does != 'u' && does != 'l') continue;
                    REQUIRE(both.Begin(does != 'u').has_value());
                    if (does == 'l') {
                        both.Turn(number % 90 + 2);
                        both.Roll(number % 7 + 3);
                    }
                    for (const auto& [path, outcome] : both.End()) {
                        CAPTURE(path);
                        REQUIRE(outcome.has_value());
                        CHECK(outcome->state != SaveState::ChangedOutside);
                    }
                    CHECK_FALSE(both.map.Saving());
                }
                CHECK(both.IsAllInFile());
                const auto map = Need(level::Level::Open(both.project, both.Kept(), "town"));
                CHECK(map.Objects().Find(801)->Text() == both.map.Objects().Find(801)->Text());
                const auto data = data::Documents::Open(both.project, both.Kept());
                CHECK(Need(data.Find("loot_tables", "crate")).content->Text() == Need(both.data.Find("loot_tables", "crate")).content->Text());
            }
        }
    }
}

TEST_CASE("a thing on the map that names a table made just now goes into the game with it") {
    Both both("together-new");
    REQUIRE(both.data.Copy(Need(both.data.Find("loot_tables", "crate")), "inn").has_value());
    REQUIRE(both.map.Set(801, "table", "\"inn\"").has_value());
    REQUIRE(both.Begin().has_value());
    for (const auto& [path, outcome] : both.End()) {
        CAPTURE(path);
        CHECK(Need(outcome).state == SaveState::Saved);
    }
    CHECK(both.IsAllInFile());
    CHECK(both.Text(kTown).find("inn") != std::string::npos);
    CHECK(both.Text("loot/loot.json").find("inn.json") != std::string::npos);
    CHECK(both.Text("asset_catalog.json").find("loot/inn.json") != std::string::npos);
}

TEST_CASE("a table a map here names since its last save may go, and that map stays out of the game; one it is saved with may not") {
    Both both("together-removed");
    const auto save = [&] {
        REQUIRE(both.Begin().has_value());
        return both.End();
    };
    REQUIRE(both.data.Copy(Need(both.data.Find("loot_tables", "crate")), "inn").has_value());
    save();
    // The map that names it is not saved yet: the table may go here, and that map is not right any more.
    REQUIRE(both.map.Set(801, "table", "\"inn\"").has_value());
    REQUIRE(both.data.Remove(Need(both.data.Find("loot_tables", "inn"))).has_value());
    const auto ended = save();
    CHECK(Need(ended.at(kTown)).state == SaveState::Draft);
    CHECK_FALSE(Need(ended.at(kTown)).problems.empty());
    CHECK(both.Text(kTown).find("inn") == std::string::npos);
    CHECK(both.Text("loot/loot.json").find("inn") == std::string::npos);
    REQUIRE(both.data.Undo("loot/loot.json"));
    save();
    CHECK(both.IsAllInFile());
    CHECK(both.Text(kTown).find("inn") != std::string::npos);
    CHECK_FALSE(both.data.Remove(Need(both.data.Find("loot_tables", "inn"))).has_value()); // it is saved, so it is known
    REQUIRE(both.data.Remove(Need(both.data.Find("loot_tables", "crate"))).has_value());   // and that it left this one
}

TEST_CASE("a table goes neither by undoing that it was made nor by removing it again once a saved map names it") {
    for (const bool isAgain : {false, true}) {
        CAPTURE(isAgain);
        Both both("together-named");
        const auto save = [&] {
            REQUIRE(both.Begin().has_value());
            return both.End();
        };
        REQUIRE(both.data.Copy(Need(both.data.Find("loot_tables", "crate")), "inn").has_value());
        save();
        if (isAgain) {
            REQUIRE(both.data.Remove(Need(both.data.Find("loot_tables", "inn"))).has_value());
            REQUIRE(both.data.Undo("loot/loot.json"));
        }
        REQUIRE(both.map.Set(801, "table", "\"inn\"").has_value());
        save();
        REQUIRE(both.IsAllInFile());
        const std::string list = both.Text("loot/loot.json");
        REQUIRE((isAgain ? both.data.Redo("loot/loot.json") : both.data.Undo("loot/loot.json")));
        const auto ended = save();
        // Every thing that is in the way is said, with the map it is in.
        const auto& stays = Need(ended.at(kInn));
        CHECK(stays.state == SaveState::Draft);
        REQUIRE(stays.problems.size() == 1);
        CHECK(stays.problems.front().path == kTown);
        CHECK(stays.problems.front().object == 801);
        CHECK(both.Text("loot/loot.json") == list);
        CHECK(fs::exists(both.example.root / "content" / kInn));
        CHECK(both.Text("asset_catalog.json").find(kInn) != std::string::npos);
    }
}

TEST_CASE("a save that cannot begin leaves both unsaved, and one that is asked for while another goes on changes nothing") {
    for (const std::string& path : {kTown, kCrate}) {
        CAPTURE(path);
        Both both("together-not-begun");
        both.Turn(10);
        both.Roll(9);
        const fs::path inTheWay = both.Kept().PathOf(KeptKind::Draft, path);
        fs::create_directories(inTheWay / "in the way");
        CHECK_FALSE(both.Begin().has_value());
        CHECK_FALSE(both.save.Going());
        CHECK_FALSE(both.map.Saving());
        CHECK(both.map.WhereKept() == KeptIn::Nowhere);
        CHECK(both.data.Unkept() == std::vector{kCrate});
        fs::remove_all(inTheWay);
        both.Turn(11); // the draft of the map that was written is no other's
        REQUIRE(both.Begin().has_value());
        const auto again = both.Begin();
        REQUIRE_FALSE(again.has_value());
        CHECK(again.error().code == ErrorCode::Busy);
        CHECK(both.map.Saving());
        CHECK(both.End().size() == 2);
        CHECK(both.IsAllInFile());
    }
}

TEST_CASE("a save of the map that ended before it wrote leaves the draft there the map's own") {
    Both both("together-not-written");
    both.Turn(10);
    REQUIRE(both.Begin(false).has_value());
    (void)both.End();
    both.Turn(11);
    REQUIRE(both.map.BeginSave().has_value());
    both.map.EndSave(nullptr);
    CHECK(both.map.BeginSave().has_value()); // and no other's, which would be asked about
}

TEST_CASE("an error the editor finds itself takes the place of the game's about the same thing, and of no other") {
    const auto at = [](const Severity severity, const std::string& path, const std::string& member) {
        return Problem{.severity = severity, .path = path, .member = member, .detail = {}};
    };
    const Problems games{at(Severity::Error, kCrate, "a"), at(Severity::Error, kCrate, "b"), at(Severity::Error, kInn, "a"), at(Severity::Error, kInn, "b")};
    const Problems all = Together({at(Severity::Error, kCrate, "a"), at(Severity::Warning, kInn, "b")}, games);
    REQUIRE(all.size() == 5);
    CHECK(all[2].member == "b");
    CHECK(all[2].path == kCrate);
    CHECK(all[3].path == kInn);
    CHECK(all[4].path == kInn);
}

TEST_CASE("one check at a time; one that hangs is no more waited for, and is known to go on") {
    GameCheck check;
    const auto goes = std::make_shared<std::atomic<bool>>(true);
    const auto hang = [goes](const std::vector<Candidate>&) {
        while (*goes) std::this_thread::yield();
        return Result<CheckAnswer>(CheckAnswer{});
    };
    const GameCheck::Clock::time_point begun{};
    REQUIRE(check.Begin(hang, {}, begun).has_value());
    CHECK_FALSE(check.Begin(hang, {}, begun).has_value());
    CHECK_FALSE(check.Poll(begun).has_value());
    CHECK_FALSE(check.Hangs());
    const auto answer = check.Poll(begun + kCheckLimit);
    REQUIRE(answer.has_value());
    CHECK_FALSE(answer->has_value());
    CHECK_FALSE(check.Going());
    CHECK(check.Hangs());
    *goes = false;
    while (check.Hangs()) std::this_thread::yield();
    CHECK_FALSE(check.Poll(begun).has_value());
}
