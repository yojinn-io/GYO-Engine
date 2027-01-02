// Opening a new map: what is written, what is left wherever that stops, and what is refused (declaration, N-2 to N-5).
#include "editor/level/Level.hpp"
#include "editor/level/MapCommands.hpp"
#include "editor/level/NewMap.hpp"

#include "NewMapExample.hpp"
#include "TownMap.hpp"

#include <map>
#include <memory>
#include <span>
#include <sstream>

using namespace editor;
using namespace editor::level;
using namespace editor_tests;

namespace {

namespace fs = std::filesystem;

using Files = std::map<std::string, std::string>;

const NewMapRequest kInn{"inn", "宿", 20, 12};
const std::string kTrips = "trips/trips.json";

// The game takes everything.
Result<CheckAnswer> Taken(const std::vector<Candidate>& candidates) {
    CheckAnswer answer;
    for (const Candidate& one : candidates) answer.checked.push_back(one.path);
    return answer;
}

struct Town final {
    explicit Town(const std::string& name) : root(MakeTown(name)), content(ContentFolder(root)) { AddNewMap(root); }

    [[nodiscard]] Project Read() const { return Need(OpenProject(ProjectFolder(root))); }
    [[nodiscard]] Workspace Kept() const { return {Utf8(root / "user"), "object_fps_pvp", Read().folder, Utf8(content)}; }
    [[nodiscard]] MapPlan Plan(const NewMapRequest& asked, const PendingSave::Ask& ask = Taken) const { return Need(PlanNewMap(Read(), Kept(), asked, ask)); }
    [[nodiscard]] std::vector<FileStep> Steps(const NewMapRequest& asked) const {
        const MapPlan plan = Plan(asked);
        REQUIRE(plan.change.has_value());
        return Need(StepsOf(*plan.change, Read(), Kept()));
    }
    [[nodiscard]] MapPlan Removal(const std::string& id = "inn", const std::vector<Candidate>& open = {}, const PendingSave::Ask& ask = Taken) const {
        return Need(PlanRemoveMap(Read(), Kept(), id, open, ask));
    }
    [[nodiscard]] std::vector<FileStep> RemovalSteps(const std::vector<Candidate>& open = {}) const {
        const MapPlan plan = Removal("inn", open);
        REQUIRE(plan.change.has_value());
        return Need(StepsOf(*plan.change, Read(), Kept(), open));
    }
    // The game's, without what the editor keeps beside them.
    [[nodiscard]] Files All() const {
        Files files;
        for (const std::string& path : FilesUnder(Utf8(content))) {
            if (!path.starts_with("_editor/")) files[path] = ReadFile(content / path);
        }
        return files;
    }
    [[nodiscard]] std::string Text(const std::string& path) const { return ReadFile(content / path); }

    fs::path root;
    fs::path content;
};

} // namespace

TEST_CASE("a new map is flat ground with somewhere to start; it is in the game's lists and opens as any other, beside what others registered meanwhile") {
    const Town town("new-map");
    const Files before = town.All();
    const MapPlan plan = town.Plan({"inn", "{id}の宿", 20, 12});
    REQUIRE(plan.change.has_value());
    CHECK(town.All() == before); // it was only worked out
    WriteFile(town.content / "asset_catalog.json", R"({"version": 1, "assets": [{"id": "sample.map.town", "type": "voxel_map", "path": "maps/town/map.json"},
        {"id": "sample.note", "type": "text", "path": "note.txt"}]})");
    REQUIRE(Do(Need(StepsOf(*plan.change, town.Read(), town.Kept()))).has_value());

    const auto project = std::make_shared<const Project>(town.Read());
    const MapEntry map = project->maps.back();
    CHECK(map.width == 20.0);
    CHECK(map.depth == 12.0);
    const Level level = Need(Level::Open(project, town.Kept(), "inn")); // its ground too
    CHECK(level.Objects().Find(801) == nullptr);
    CHECK(town.Text(kTrips).find("inn.json") != std::string::npos);
    CHECK(town.Text("trips/inn.json").find("{id}の宿") != std::string::npos); // what was typed is no place
    const std::string arena = town.Text("maps/inn.json");
    for (const char* const spawn : {"[9.0, 0.0, 5.0]", "[11.0, 0.0, 7.0]", "[11.0, 0.0, 5.0]", "[9.0, 0.0, 7.0]"}) CHECK_MESSAGE(arena.find(spawn) != std::string::npos, arena);
    CHECK_MESSAGE(arena.find("0.785", arena.find("[9.0, 0.0, 5.0]")) < arena.find("[11.0, 0.0, 7.0]"), arena); // each looks at the middle
    // A part of the ground is registered by its file's name, which others in it change.
    const std::string part = FilesUnder(Utf8(town.content / "maps/inn/regions")).front();
    CHECK(project->PathOfId("sample.map.inn." + part.substr(0, part.size() - 5)) == "maps/inn/regions/" + part);
    CHECK(project->PathOfId("sample.note") == "note.txt");
    // Nothing else is another by now.
    for (const auto& [path, text] : before) {
        if (path != "maps/arenas.json" && path != kTrips && path != "asset_catalog.json") CHECK_MESSAGE(town.Text(path) == text, path);
    }
}

TEST_CASE("wherever opening one stops, the other maps are whole, and once more makes it as if it had never stopped") {
    const NewMapRequest again{"inn", "別の宿", 30, 16};
    const Files whole = [&] {
        const Town town("new-map-whole");
        REQUIRE(Do(town.Steps(again)).has_value());
        return town.All();
    }();
    const std::size_t count = Town("new-map-count").Steps(kInn).size();
    REQUIRE(count == 9); // the ground's three, the three files, a catalog and two lists
    for (std::size_t done = 0; done < count; ++done) {
        CAPTURE(done);
        const Town town("new-map-stopped");
        const auto steps = town.Steps(kInn);
        REQUIRE(Do(std::span(steps).first(done)).has_value());
        CHECK(Level::Open(std::make_shared<const Project>(town.Read()), town.Kept(), "town").has_value());
        // In both lists but the last the map is whole, and somebody may have worked on it.
        const bool isWhole = done + 1 == count;
        const std::string scene = isWhole ? town.Text("scenes/inn.json") + "\n" : "";
        if (isWhole) WriteFile(town.content / "scenes/inn.json", scene);
        if (done > 0) {
            REQUIRE(town.Kept().Keep(KeptKind::Draft, "scenes/inn.json", {"a draft of before", {}}).has_value());
        }

        const MapPlan plan = town.Plan(again);
        REQUIRE(plan.change.has_value());
        REQUIRE(Do(Need(StepsOf(*plan.change, town.Read(), town.Kept()))).has_value());
        const bool isDraftThere = Need(town.Kept().Read(KeptKind::Draft, "scenes/inn.json")).has_value();
        if (isWhole) {
            CHECK(plan.change->done.word == "new_map.finished");
            CHECK(town.Text("scenes/inn.json") == scene);
            CHECK(town.Read().maps.back().width == 20.0);
            CHECK(town.Text("trips/inn.json").find("別の宿") != std::string::npos);
            CHECK(town.Text(kTrips) == whole.at(kTrips));
            CHECK(isDraftThere);
        } else {
            CHECK(plan.change->done.word == (done > 0 ? "new_map.made_over" : "new_map.made"));
            CHECK(town.All() == whole);
            CHECK_FALSE(isDraftThere); // taken up, it would put what was there into this one
            CHECK(fs::exists(town.content / "_editor/removed_maps/inn/maps-src/inn/terrain.voxel_grid.json") == (done > 0));
        }
    }

    // So does making it over, when that stops.
    for (std::size_t done = 0;; ++done) {
        CAPTURE(done);
        const Town town("new-map-stopped-twice");
        const auto first = town.Steps(kInn);
        REQUIRE(Do(std::span(first).first(count - 2)).has_value());
        const auto second = town.Steps(again);
        if (done + 1 == second.size()) break; // whole, as above
        REQUIRE(Do(std::span(second).first(done)).has_value());
        REQUIRE(Do(town.Steps(again)).has_value());
        CHECK(town.All() == whole);
    }

    // A file that cannot be written stops it as well.
    const Town town("new-map-failed");
    const auto steps = town.Steps(kInn);
    WriteFile(town.content / "trips/inn.json/in_the_way", "");
    CHECK_FALSE(Do(steps).has_value());
    fs::remove_all(town.content / "trips/inn.json");
    REQUIRE(Do(town.Steps(again)).has_value());
    CHECK(town.All() == whole);
}

TEST_CASE("one that the game does not take, or did not get to, is not written; what was wrong elsewhere before is not its own") {
    const Town town("new-map-refused");
    const Files before = town.All();
    const auto saying = [&](const std::string& path, const std::string& unread) {
        return town.Plan(kInn, [=](const std::vector<Candidate>& candidates) {
            CheckAnswer answer = Need(Taken(candidates));
            std::erase(answer.checked, unread);
            answer.problems.push_back({.path = path, .detail = "wrong"});
            return Result<CheckAnswer>(std::move(answer));
        });
    };
    const MapPlan refused = saying("maps/inn.json", "");
    CHECK_FALSE(refused.change.has_value());
    CHECK(refused.isGames);
    REQUIRE(refused.problems.size() == 1);
    CHECK(refused.problems.front().detail == "wrong");
    const MapPlan stopped = saying("loot/crate.json", "maps/inn.json");
    CHECK_FALSE(stopped.change.has_value());
    REQUIRE(stopped.problems.size() == 2); // with what the game stopped at
    CHECK(std::get<Phrase>(stopped.problems.front().message).word == "maps.not_reached");
    CHECK(saying("loot/crate.json", "").change.has_value());
    CHECK(town.All() == before);

    // An id that became another file's while it was worked out, whichever it is.
    const MapPlan late = town.Plan(kInn);
    REQUIRE(late.change.has_value());
    REQUIRE(late.change->registrations.size() > 1);
    for (const auto& one : late.change->registrations) {
        WriteFile(town.content / "asset_catalog.json", R"({"version": 1, "assets": [{"id": "sample.map.town", "type": "voxel_map", "path": "maps/town/map.json"}, {"id": ")" + one.id + R"(", "type": ")" + one.type + R"(", "path": "maps/town.json"}]})");
        const auto steps = StepsOf(*late.change, town.Read(), town.Kept());
        CHECK_MESSAGE((!steps && steps.error().code == ErrorCode::ChangedOutside), one.id);
    }
}

TEST_CASE("an id that is taken, by a map, a file or a registration, and what is no id, no name or no size are refused before the game is asked") {
    const Town town("new-map-taken");
    WriteFile(town.content / "maps/quay.json", R"({"id": "quay_trial", "map": "sample.map.town"})");
    WriteFile(town.content / "maps/arenas.json", R"({"version": 1, "arenas": ["town.json", "quay.json"]})");
    WriteFile(town.content / "asset_catalog.json", R"({"version": 1, "assets": [{"id": "sample.map.town", "type": "voxel_map", "path": "maps/town/map.json"},
        {"id": "sample.arena.barn", "type": "text", "path": "maps/town.json"}]})");
    const Files before = town.All();
    const auto refused = [&](const NewMapRequest& asked) {
        const MapPlan plan = town.Plan(asked, [](const std::vector<Candidate>&) -> Result<CheckAnswer> {
            FAIL("the game was asked");
            return CheckAnswer{};
        });
        CHECK_FALSE(plan.change.has_value());
        REQUIRE(plan.problems.size() == 1);
        const std::string word = std::get<Phrase>(plan.problems.front().message).word;
        CHECK(AllWords().Has(word));
        return word;
    };
    // bare.json is in no list; "arenas" would be the list itself.
    for (const char* const id : {"town", "quay", "quay_trial", "bare", "barn", "arenas", "trips"}) CHECK_MESSAGE(refused({id, "宿"}) == "new_map.taken", id);
    for (const char* const id : {"", "Inn", "in-n", "../inn", "宿"}) CHECK_MESSAGE(refused({id, "宿"}) == "new_map.not_an_id", id);
    CHECK(refused({std::string(kMostIdBytes + 1, 'a'), "宿"}) == "new_map.not_an_id");
    for (const char* const id : {"con", "nul", "com1", "lpt9"}) CHECK_MESSAGE(refused({id, "宿"}) == "new_map.windows_own", id);
    CHECK(refused({"inn", ""}) == "new_map.no_name");
    CHECK(refused({"inn", "宿", kLeastSize - 1, kMostSize}) == "new_map.size");
    CHECK(refused({"inn", "宿", kLeastSize, kMostSize + 1}) == "new_map.size");
    REQUIRE(town.Kept().Keep(KeptKind::Draft, kTrips, {"{}", {}}).has_value());
    CHECK(refused(kInn) == "maps.save_first");
    CHECK(town.All() == before);
}

TEST_CASE("one that is removed leaves the game as it was, and nothing of it comes back with the next one of its id") {
    const Town town("remove-map");
    // Once, for the lists to be laid out as the editor does it.
    REQUIRE(Do(town.Steps(kInn)).has_value());
    REQUIRE(Do(town.RemovalSteps()).has_value());
    const Files before = town.All();
    REQUIRE(Do(town.Steps(kInn)).has_value());
    const Files fresh = town.All();
    CHECK(fresh != before);

    // What it may have by now: surfaces to walk on, and what was made in every place there is.
    WriteFile(town.content / "maps/inn/nav/medium/nav.json", "{}");
    WriteFile(town.content / "maps-src/inn.nav.json", "{}");
    WriteFile(town.content / "maps-src/nav_bodies.json", "{}");
    const std::string scene = "scenes/inn.json";
    REQUIRE(town.Kept().Keep(KeptKind::Draft, scene, {"a draft", {}}).has_value());
    REQUIRE(town.Kept().Keep(KeptKind::Backup, Workspace::OneMoreOf(scene), {"a backup", {}}).has_value());
    const MapPlan plan = town.Removal("inn", {{scene, "unsaved"}});
    REQUIRE(plan.change.has_value());
    // Made while the game was asked.
    REQUIRE(town.Kept().Keep(KeptKind::Draft, "maps/inn.json", {"a draft", {}}).has_value());
    REQUIRE(Do(Need(StepsOf(*plan.change, town.Read(), town.Kept(), std::vector<Candidate>{{scene, "unsaved, and more"}}))).has_value());

    Files after = town.All();
    CHECK(after.erase("maps-src/nav_bodies.json") == 1); // of every map
    CHECK(after == before);
    const fs::path removed = town.content / "_editor/removed_maps/inn-2";
    for (const char* const file : {"scenes/inn.json", "maps/inn.json", "trips/inn.json", "maps/inn/map.json", "maps/inn/nav/medium/nav.json", "maps-src/inn.nav.json",
                                   "maps-src/inn/terrain.voxel_grid.json", "_editor/drafts/scenes/inn.json", "_editor/drafts/maps/inn.json"}) {
        CHECK_MESSAGE(fs::exists(removed / file), file);
    }
    CHECK(ReadFile(removed / "_editor/unsaved" / scene) == "unsaved, and more");
    CHECK(FilesUnder(Utf8(removed / "_editor/backups")).size() == 1);
    CHECK(town.Kept().AllOf(KeptKind::Draft).empty());
    CHECK(town.Kept().AllOf(KeptKind::Backup).empty());

    const MapPlan next = town.Plan(kInn);
    REQUIRE(next.change.has_value());
    CHECK(next.change->done.word == "new_map.made");
    REQUIRE(Do(Need(StepsOf(*next.change, town.Read(), town.Kept()))).has_value());
    after = town.All();
    after.erase("maps-src/nav_bodies.json");
    CHECK(after == fresh);
}

TEST_CASE("wherever removing one stops, the other maps are whole; removing it again goes on from there, and so does a new one") {
    const auto made = [](const std::string& name) {
        const Town town(name);
        REQUIRE(Do(town.Steps(kInn)).has_value());
        WriteFile(town.content / "maps-src/inn/a.note", "");
        WriteFile(town.content / "maps-src/inn/z.note", "");
        return town;
    };
    const NewMapRequest again{"inn", "別の宿", 30, 16};
    Files whole;
    Files whenNew;
    std::size_t count = 0;
    {
        const Town town = made("remove-map-whole");
        const auto steps = town.RemovalSteps();
        count = steps.size();
        REQUIRE(Do(steps).has_value());
        whole = town.All();
        REQUIRE(Do(town.Steps(again)).has_value());
        whenNew = town.All();
    }
    for (std::size_t done = 0; done < count; ++done) {
        for (const bool isNew : {false, true}) {
            if (isNew && done < 2) continue; // still a map of the game
            CAPTURE(done);
            CAPTURE(isNew);
            const Town town = made("remove-map-stopped");
            const auto steps = town.RemovalSteps();
            REQUIRE(Do(std::span(steps).first(done)).has_value());
            CHECK(Level::Open(std::make_shared<const Project>(town.Read()), town.Kept(), "town").has_value());
            CHECK((town.Read().maps.back().id == "inn") == (done < 2));
            REQUIRE(Do(isNew ? town.Steps(again) : town.RemovalSteps()).has_value());
            CHECK(town.All() == (isNew ? whenNew : whole));
        }
    }
}

TEST_CASE("only a map that was opened here is removed, when nothing else leads to it; a way of its id over more maps stays") {
    const Town town("remove-map-not");
    REQUIRE(Do(town.Steps(kInn)).has_value());
    const Files before = town.All();
    const auto word = [](const MapPlan& plan) {
        CHECK_FALSE(plan.change.has_value());
        REQUIRE(plan.problems.size() == 1);
        return std::get<Phrase>(plan.problems.front().message).word;
    };
    for (const char* const id : {"town", "nowhere", "", "inn/../inn"}) CHECK_MESSAGE(word(town.Removal(id)) == "remove_map.not_from_here", id);

    // The game says so of a file that nobody asked about, and only with the map gone.
    const auto leads = [](const std::string& path, const std::string& unasked) {
        return [=](const std::vector<Candidate>& candidates) {
            CheckAnswer answer = Need(Taken(candidates));
            const std::string said = candidates.empty() ? unasked : "no map inn";
            if (!said.empty()) answer.problems.push_back({.path = path, .detail = said});
            return Result<CheckAnswer>(std::move(answer));
        };
    };
    // One of the trips that was wrong before may hide another that leads to it.
    for (const auto& [path, unasked] : std::vector<std::pair<std::string, std::string>>{{"trips/far.json", ""}, {"trips/far.json", "no map inn"}, {"notes/far.json", "worse"}}) {
        CAPTURE(unasked);
        const MapPlan refused = town.Removal("inn", {}, leads(path, unasked));
        CHECK_FALSE(refused.change.has_value());
        CHECK(refused.isGames);
        REQUIRE(refused.problems.size() == 1);
        CHECK(refused.problems.front().path == path);
    }
    CHECK(town.Removal("inn", {}, leads("notes/far.json", "no map inn")).change.has_value());

    const std::string trip = "trips/inn.json";
    const std::string further = R"({"id": "inn", "name": "宿", "legs": [{"map": "inn", "stage": "field"}, {"map": "town", "stage": "field"}]})";
    const auto staysWith = [&](const std::vector<Candidate>& open) {
        const MapPlan plan = town.Removal("inn", open);
        REQUIRE(plan.change.has_value());
        const auto& gone = plan.change->gone;
        const bool stays = std::ranges::find(gone, trip) == gone.end();
        CHECK(std::ranges::any_of(plan.change->unlisted, [](const SavePlan::Write& list) { return list.path == kTrips; }) != stays);
        CHECK(plan.change->done.word == (stays ? "remove_map.done_but" : "remove_map.done"));
        return stays;
    };
    CHECK_FALSE(staysWith({}));
    CHECK_FALSE(staysWith({{trip, R"({"id": "inn", "name": "別の宿", "legs": [{"map": "inn", "stage": "boss"}], "after": "leave"})"}}));
    CHECK(staysWith({{trip, further}}));
    CHECK(staysWith({{trip, R"({"id": "inn", "name": "宿", "legs": [{"map": "town", "stage": "field"}]})"}}));
    REQUIRE(town.Kept().Keep(KeptKind::Draft, trip, {further, {}}).has_value());
    CHECK(staysWith({}));

    REQUIRE(town.Kept().Keep(KeptKind::Draft, kTrips, {"{}", {}}).has_value());
    CHECK(word(town.Removal()) == "maps.save_first");
    CHECK(town.All() == before);
}

TEST_CASE("the command line opens one and removes it, or says why not, also by how it ends") {
    const Town town("new-map-command");
    std::ostringstream said;
    const auto ends = [&](const std::vector<std::string>& words) {
        said.str("");
        return RunMapCommand(words, Utf8(town.root / "user"), said, said);
    };
    const std::string name(op::kNewMap);
    const std::string game = ProjectFolder(town.root);
    CHECK(ends({name}) == 2);
    CHECK(MapCommandsHelp().find(name) != std::string::npos);
    CHECK(ends({name, game, "inn"}) == 2);
    CHECK(ends({name, game, "inn", "宿", "--width", "7"}) == 2);
    CHECK(ends({name, Utf8(town.root / "nowhere"), "inn", "宿"}) == 3);
    CHECK(ends({name, game, "town", "宿"}) == 4);
    CHECK(said.str().find("maps/town.json") != std::string::npos);
    CHECK(ends({name, game, "inn", "宿"}) == 4); // there is no build to ask
    WriteFile(town.root / "build/target/_build/core/content/object_fps_pvp/bake.json",
              std::string(R"({"version": 1, "programs": {"inspect": ")") + GYO_EDITOR_INSPECT_PROBE + "\"}}");
    AnswerInn(town.Kept().Folder(), R"({"path": "maps/inn.json", "detail": "too small"})");
    CHECK(ends({name, game, "inn", "宿"}) == 5);
    CHECK(said.str().find("too small") != std::string::npos);
    AnswerInn(town.Kept().Folder(), "");
    CHECK(ends({name, game, "inn", "宿", "--width", "8"}) == 0);
    CHECK(town.Read().maps.back().width == 8.0);
    CHECK(ends({std::string(op::kRemoveMap), game, "town"}) == 4);
    CHECK(ends({std::string(op::kRemoveMap), game, "inn"}) == 0);
    CHECK(town.Read().maps.size() == 2);
}
