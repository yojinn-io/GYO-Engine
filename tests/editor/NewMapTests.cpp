// Opening a new map: what is written, what is left wherever that stops, and what is refused (declaration, N-2 to N-5);
// and making its ground from a file of Goxel's (N-3, N-8 to N-13).
#include "editor/level/Level.hpp"
#include "editor/level/MapCommands.hpp"
#include "editor/level/NewMap.hpp"
#include "editor/level/Spawns.hpp"
#include "editor/level/TerrainImport.hpp"

#include "engine/asset/Catalog.hpp"

#include "voxel_map_editor/Grid.hpp"

#include "GoxExample.hpp"
#include "NewMapExample.hpp"
#include "TownMap.hpp"

#include <algorithm>
#include <cmath>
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

std::string WordsOf(const Problems& problems) {
    std::string words;
    for (const Problem& one : problems) {
        const Phrase* const own = std::get_if<Phrase>(&one.message);
        words += (words.empty() ? "" : " ") + (own != nullptr && !own->word.empty() ? own->word : one.detail);
    }
    return words;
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
    // Of inn, from such a file. layers: none are those that are shown, or that were chosen the last time.
    [[nodiscard]] MapPlan Terrain(const std::string& gox, const std::vector<std::size_t>& layers = {}, const PendingSave::Ask& ask = Taken) const {
        const std::string file = Utf8(root / "made.gox");
        WriteFile(root / "made.gox", gox);
        const TerrainRequest asked{"inn", file, layers.empty() ? Need(ReadLayers(Read(), "inn", file)).Used() : layers, {}};
        return Need(PlanTerrain(Read(), Kept(), asked, ask));
    }
    [[nodiscard]] std::vector<FileStep> TerrainSteps(const std::string& gox) const {
        const MapPlan plan = Terrain(gox);
        REQUIRE_MESSAGE(plan.change.has_value(), WordsOf(plan.problems));
        return Need(StepsOf(*plan.change, Read(), Kept()));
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
    CHECK(town.Removal("inn", {}, leads("tripe/far.json", "no map inn")).change.has_value());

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
    CHECK(staysWith({{trip, R"({"id": "inn", "name": "宿", "legs": ["inn"]})"}}));
    REQUIRE(town.Kept().Keep(KeptKind::Draft, trip, {further, {}}).has_value());
    CHECK(staysWith({}));
    // One that is in no list is what is left of a removal that stopped: it goes, whatever is in it.
    WriteFile(town.content / kTrips, R"({"version": 1, "trips": []})");
    const MapPlan rest = town.Removal();
    REQUIRE(rest.change.has_value());
    CHECK(std::ranges::find(rest.change->gone, trip) != rest.change->gone.end());
    WriteFile(town.content / kTrips, before.at(kTrips));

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

namespace {

// 12 m by 8 m of ground whose top is at 1 m, which begins away from 0, and a wall over its middle.
const std::string kYard = Gox({{"Ground", {{{-6, 0, 10}, {18, 2, 26}}}}, {"Walls", {{{2, 2, 10}, {10, 8, 26}, 0x803020}}}});

std::vector<std::string> WordsOf(const std::vector<Phrase>& phrases) {
    std::vector<std::string> words;
    for (const Phrase& one : phrases) words.push_back(one.word);
    return words;
}

// What the map is made of is what the game loads, no more is registered or there, and one can start wherever it says.
void CheckWhole(const Town& town) {
    const auto project = std::make_shared<const Project>(town.Read());
    const Level level = Need(Level::Open(project, town.Kept(), "inn"));
    CHECK_MESSAGE(level.Check().empty(), WordsOf(level.Check()));
    const auto& spawns = level.Map().spawns;
    REQUIRE(spawns.size() == 4);
    for (std::size_t one = 0; one < spawns.size(); ++one) {
        for (std::size_t other = one + 1; other < spawns.size(); ++other) {
            CHECK(std::hypot(spawns[one].at[0] - spawns[other].at[0], spawns[one].at[2] - spawns[other].at[2]) >= 2 * project->player->radius);
        }
    }
    std::vector<std::string> registered;
    for (const auto& catalog : Need(GYO::Engine::Asset::ReadContent(project->content)).catalogs) {
        for (const auto& entry : catalog.assets) {
            if (entry.path.starts_with("maps/inn/")) registered.push_back(entry.path.substr(9));
        }
    }
    std::ranges::sort(registered);
    CHECK(registered == FilesUnder(Utf8(town.content / "maps/inn")));
    for (const std::string& path : registered) CHECK_MESSAGE((path == "map.json" || town.Text("maps/inn/map.json").find(path) != std::string::npos), path);
}

voxel_map_editor::GridDocument GridOf(const Town& town) { return Need(voxel_map_editor::ParseGrid(town.Text("maps-src/inn/terrain.voxel_grid.json"))); }

} // namespace

TEST_CASE("the first ground from a file begins at 0 and the map is as large as it; the next stays where it was and the map only grows") {
    const Town town("terrain-first");
    REQUIRE(Do(town.Steps(kInn)).has_value());
    CHECK(HasOwnTerrain(town.Read(), "inn"));
    CHECK_FALSE(IsImported(town.Read(), "inn"));
    const Files before = town.All();
    const auto flat = GridOf(town); // 20 m by 12 m of whole cells
    CHECK(flat.blocks.front().shape == 0);
    CHECK(flat.At({39, -1, 23}).block != 0);
    CHECK((flat.At({40, -1, 23}).block == 0 && flat.At({39, -1, 24}).block == 0));
    const MapPlan plan = town.Terrain(kYard);
    REQUIRE(plan.change.has_value());
    CHECK(town.All() == before);
    CHECK(WordsOf(plan.change->notes) == std::vector<std::string>{"terrain.spawns_moved"});
    CHECK(plan.change->notes.front().values.front().second == "4");
    // Registered by another while it was worked out.
    const std::string note = R"({"id": "sample.note", "type": "text", "path": "note.txt"}, )";
    std::string catalog = town.Text("asset_catalog.json");
    WriteFile(town.content / "asset_catalog.json", catalog.insert(catalog.find('[') + 1, note));
    REQUIRE(Do(Need(StepsOf(*plan.change, town.Read(), town.Kept()))).has_value());
    CheckWhole(town);
    CHECK(town.Read().PathOfId("sample.note") == "note.txt");
    CHECK(IsImported(town.Read(), "inn"));
    CHECK(ReadFile(ImportedFile(town.Read(), "inn")) == kYard);
    const auto sizeOf = [&] { return std::pair{town.Read().maps.back().width, town.Read().maps.back().depth}; };
    CHECK(sizeOf() == std::pair<std::optional<double>, std::optional<double>>{12.0, 8.0});
    const auto first = GridOf(town);
    CHECK(first.origin == voxel_map_editor::Vec3i{6, 0, -10});

    // More of it to the west and the east, and none in the north: what is on it stands where it stood.
    const MapPlan next = town.Terrain(Gox({{"Ground", {{{-10, 0, 14}, {24, 2, 26}}}}, {"Walls", {{{2, 2, 14}, {10, 8, 26}, 0x803020}}}}));
    REQUIRE(next.change.has_value());
    CHECK(WordsOf(next.change->notes) == std::vector<std::string>{"terrain.outside"});
    REQUIRE(Do(Need(StepsOf(*next.change, town.Read(), town.Kept()))).has_value());
    CheckWhole(town);
    CHECK(GridOf(town).origin == first.origin);
    CHECK(sizeOf() == std::pair<std::optional<double>, std::optional<double>>{15.0, 8.0});
    // To both sides of where it began more than there may be.
    CHECK(WordsOf(town.Terrain(Gox({{"Ground", {{{-300, 0, 14}, {-299, 2, 26}}, {{0, 0, 14}, {204, 2, 26}}}}})).problems) == "terrain.too_large");

    // The same again changes nothing.
    const Files after = town.All();
    REQUIRE(Do(town.TerrainSteps(town.Text("maps-src/inn/terrain.gox"))).has_value());
    CHECK(town.All() == after);
}

TEST_CASE("wherever a ground from a file stops, every map opens, and once more, also with another file, makes it as if it had never stopped") {
    const std::string other = Gox({{"Ground", {{{-6, 0, 10}, {34, 2, 26}}}}, {"Walls", {{{4, 2, 10}, {8, 8, 26}, 0x803020}}}});
    // With surfaces to walk on, which are of the ground before.
    const auto opened = [](const std::string& name, const bool isImported) {
        Town town(name);
        REQUIRE(Do(town.Steps(kInn)).has_value());
        if (isImported) REQUIRE(Do(town.TerrainSteps(kYard)).has_value());
        std::string map = town.Text("maps/inn.json");
        WriteFile(town.content / "maps/inn.json", map.insert(map.find('{') + 1, R"("nav": {"medium": "sample.nav.inn"},)"));
        WriteFile(town.content / "maps/inn/nav/medium/nav.json", "{}");
        std::string catalog = town.Text("asset_catalog.json");
        WriteFile(town.content / "asset_catalog.json", catalog.insert(catalog.find('[') + 1, R"({"id": "sample.nav.inn", "type": "text", "path": "maps/inn/nav/medium/nav.json"}, )"));
        return town;
    };
    for (const bool isImported : {false, true}) {
        CAPTURE(isImported);
        const Files whole = [&] {
            const Town town = opened("terrain-whole", isImported);
            const MapPlan plan = town.Terrain(other);
            REQUIRE(plan.change.has_value());
            CHECK(std::ranges::count(plan.change->notes, "terrain.no_surfaces", &Phrase::word) == 1);
            REQUIRE(Do(Need(StepsOf(*plan.change, town.Read(), town.Kept()))).has_value());
            CheckWhole(town);
            CHECK(town.Text("maps/inn.json").find("nav") == std::string::npos);
            return town.All();
        }();
        const std::size_t count = opened("terrain-count", isImported).TerrainSteps(other).size();
        for (const std::string& started : {other, Gox({{"Ground", {{{-6, 0, 10}, {30, 3, 26}}}}, {"Walls", {}}})}) {
            for (std::size_t done = 0; done < count; ++done) {
                CAPTURE(done);
                const Town town = opened("terrain-stopped", isImported);
                const auto steps = town.TerrainSteps(started);
                if (done >= steps.size()) break;
                REQUIRE(Do(std::span(steps).first(done)).has_value());
                const auto project = std::make_shared<const Project>(town.Read());
                for (const char* const map : {"town", "inn"}) CHECK_MESSAGE(Level::Open(project, town.Kept(), map).has_value(), map);
                REQUIRE(Do(town.TerrainSteps(other)).has_value());
                // Who was moved for the one that stopped may stand elsewhere by now, and stands.
                if (started == other) CHECK(town.All() == whole);
                else CheckWhole(town);
            }
        }
    }
}

TEST_CASE("a layer is used as it was the last time, or else when it is shown; others than those are asked about") {
    const Town town("terrain-layers");
    REQUIRE(Do(town.Steps(kInn)).has_value());
    const std::vector<GoxLayer> made{{"Rock", {{{0, 0, 0}, {24, 2, 16}}}}, {"Rock", {{{0, 2, 0}, {2, 4, 16}, 0x102030}}, false}, {"Notes", {{{4, 2, 0}, {6, 4, 16}, 0x405060}}}, {"Copy", {}, true, true}};
    const auto used = [&](const std::vector<GoxLayer>& layers) {
        WriteFile(town.root / "made.gox", Gox(layers));
        const TerrainLayers read = Need(ReadLayers(town.Read(), "inn", Utf8(town.root / "made.gox")));
        std::string text = read.isOther ? "other " : "";
        for (const TerrainLayer& one : read.all) text += one.isUsed ? '1' : '0';
        return text;
    };
    CHECK(used(made) == "1010");
    const MapPlan plan = town.Terrain(Gox(made), {0, 1});
    REQUIRE(plan.change.has_value());
    REQUIRE(Do(Need(StepsOf(*plan.change, town.Read(), town.Kept()))).has_value());
    const auto grid = GridOf(town);
    CHECK(grid.At({0, 3, 0}).block != 0);
    CHECK(grid.At({4, 3, 0}).block == 0);
    CHECK(town.Text("maps-src/inn/import.json").find("made.gox") == std::string::npos); // where it was is nobody else's

    CHECK(used(made) == "1100");
    std::vector<GoxLayer> next = made;
    next[2].isShown = false;
    CHECK(used(next) == "1100");
    next[1].name = "Walls";
    CHECK(used(next) == "other 1000");
    next[1].name = "Rock";
    next.pop_back();
    CHECK(used(next) == "other 100");
    WriteFile(town.content / "maps-src/inn/import.json", "{");
    CHECK(used(made) == "other 1010");
    CHECK(IsImported(town.Read(), "inn"));
}

TEST_CASE("one starts on the ground that is nearest: under a roof and not on it, beside the wall that is there now, and not in another") {
    constexpr float kEnd = 10;
    const auto box = [](const float x, const float y, const float z, const float toX, const float toY, const float toZ) {
        return GYO::Engine::Math::Aabb{{x, y, z}, {toX, toY, toZ}};
    };
    const PlayerSize player{.height = 1.8, .radius = 0.3};
    const auto moved = [&](std::vector<GYO::Engine::Math::Aabb> boxes, const std::vector<Three>& from) {
        const Solid walls(std::move(boxes), std::nullopt);
        const Grounds grounds{.walls = walls, .width = kEnd, .depth = kEnd, .killHeight = -5, .player = player};
        const auto found = OnGround(grounds, from);
        if (found) {
            for (const Three& one : *found) CHECK(WhyNoStart(grounds, one) == nullptr);
        }
        return found;
    };
    const auto ground = box(0, -1, 0, kEnd, 0, kEnd);
    // The ground is a metre higher.
    CHECK(moved({box(0, 0, 0, kEnd, 1, kEnd)}, {{2, 0, 2}, {4, 1, 4}}) == std::vector<Three>{{2, 1, 2}, {4, 1, 4}});
    // The floor of a house is; its roof is at 3.
    CHECK(moved({ground, box(2, 0, 2, 8, 0.5F, 8), box(2, 3, 2, 8, 3.5F, 8)}, {{5, 0, 5}}) == std::vector<Three>{{5, 0.5, 5}});
    // A wall over both: each on its side of the other.
    const auto beside = moved({ground, box(4, 0, 0, 6, 9, kEnd)}, {{4.5, 0, 5}, {4.5, 0, 5}});
    REQUIRE(beside.has_value());
    CHECK((*beside)[0][0] == doctest::Approx(3.5));
    CHECK(std::hypot((*beside)[0][0] - (*beside)[1][0], (*beside)[0][2] - (*beside)[1][2]) >= 0.6);
    // Walls are looked up by parts of 4 m: one that ends just before the next, and one that is only in the last.
    CHECK(moved({ground, box(3, 0, 0, 3.702F, 9, kEnd)}, {{4, 0, 5}}) == std::vector<Three>{{4.25, 0, 5}});
    CHECK(moved({ground, box(8.5F, 0, 0, 9.5F, 9, kEnd)}, {{9, 0, 5}}) == std::vector<Three>{{8, 0, 5}});
    // Out of the map, and where one dies.
    CHECK(moved({ground}, {{-3, 0, 5}, {13, 0, 5}, {5, 0, 13}}) == std::vector<Three>{{0.3, 0, 5}, {9.7, 0, 5}, {5, 0, 9.7}});
    CHECK_FALSE(moved({box(0, -7, 0, kEnd, -6, kEnd)}, {{5, 0, 5}}).has_value());
    CHECK_FALSE(moved({box(5, 0, 5, 5.5F, 1, 5.5F)}, {{1, 0, 1}, {2, 0, 2}, {3, 0, 3}}).has_value()); // no room for three
}

TEST_CASE("where the game would not let one start is said also when it is by a millimetre; to touch a wall is no fault") {
    const Solid walls({{{0, -1, 0}, {10, 0, 10}}, {{5, 0, 0}, {6, 9, 10}}}, std::nullopt);
    const Grounds grounds{.walls = walls, .width = 10, .depth = 10, .killHeight = -5, .player = {.height = 1.8, .radius = 0.3}};
    CHECK(WhyNoStart(grounds, {4.7, 0, 5}) == nullptr);
    CHECK(WhyNoStart(grounds, {4.701, 0, 5}) == std::string_view("spawn.in_wall"));
    CHECK(WhyNoStart(grounds, {2, -0.001, 5}) == std::string_view("spawn.in_wall"));
    for (const Three& off : {Three{0.2, 0, 5}, Three{9.8, 0, 5}, Three{2, 0, 0.2}, Three{2, 0, 9.8}}) CHECK(WhyNoStart(grounds, off) == std::string_view("spawn.off_map"));
}

TEST_CASE("each of those who cannot start where it says is said by its number") {
    const Town town("starts-wrong");
    REQUIRE(Do(town.Steps(kInn)).has_value());
    std::string map = town.Text("maps/inn.json");
    for (const std::string at : {"[9.0, 0.0, 5.0]", "[11.0, 0.0, 7.0]"}) map.replace(map.find(at), at.size(), "[-1, 0, 5]");
    WriteFile(town.content / "maps/inn.json", map);
    const Problems wrong = Need(Level::Open(std::make_shared<const Project>(town.Read()), town.Kept(), "inn")).Check();
    REQUIRE(wrong.size() == 2);
    CHECK(std::get<Phrase>(wrong.back().message).values.front().second == "2");
}

TEST_CASE("no ground is made of another map's, of no layers, of too many colours, too large or where nobody can stand; nor while one of its files is not saved") {
    const Town town("terrain-refused");
    REQUIRE(Do(town.Steps(kInn)).has_value());
    const Files before = town.All();
    const auto why = [&](const MapPlan& plan) {
        CHECK_FALSE(plan.change.has_value());
        return WordsOf(plan.problems);
    };
    CHECK(why(Need(PlanTerrain(town.Read(), town.Kept(), {"town", Utf8(town.root / "made.gox"), {0}, {}}, Taken))) == "terrain.not_from_here");
    CHECK(why(town.Terrain(Gox({{"Hidden", {{{0, 0, 0}, {24, 2, 16}}}, false}}))) == "terrain.no_layer");
    CHECK(why(town.Terrain(Gox({{"Nothing yet", {}}}))) == "terrain.no_layer");
    CHECK(why(Need(PlanTerrain(town.Read(), town.Kept(), {"inn", Utf8(town.root / "made.gox"), {0}, VersionOf("as it was")}, Taken))) == "terrain.other_file");
    CHECK(why(town.Terrain("no such file", {0})) == "terrain.not_read");
    std::vector<GoxBox> many;
    for (int at = 0; at < 257; ++at) many.push_back({{at % 24, 0, at / 24}, {at % 24 + 1, 1, at / 24 + 1}, static_cast<std::uint32_t>(at)});
    const MapPlan colours = town.Terrain(Gox({{"Many", many}}));
    CHECK(why(colours) == "terrain.colours");
    CHECK(std::get<Phrase>(colours.problems.front().message).values.front().second == "257");
    const MapPlan far = town.Terrain(Gox({{"Far", {{{0, 0, 0}, {24, 2, 16}}, {{501, 0, 0}, {502, 2, 16}}}}}));
    CHECK(why(far) == "terrain.too_large");
    CHECK(std::get<Phrase>(far.problems.front().message).values.front().second == "251.0");
    CHECK(town.Terrain(Gox({{"As far as may be", {{{0, 0, 0}, {24, 2, 16}}, {{499, 0, 0}, {500, 2, 16}}}}})).change.has_value());
    CHECK(why(town.Terrain(Gox({{"Post", {{{0, 0, 0}, {1, 9, 1}}}}}))) == "terrain.no_ground");
    const MapPlan games = town.Terrain(kYard, {}, [](const std::vector<Candidate>& candidates) {
        CheckAnswer answer = Need(Taken(candidates));
        answer.problems.push_back({.path = "maps/inn.json", .detail = "wrong"});
        return Result<CheckAnswer>(std::move(answer));
    });
    CHECK(games.isGames);
    CHECK(why(games) == "wrong");
    for (const char* const file : {"maps/inn.json", "scenes/inn.json"}) {
        REQUIRE(town.Kept().Keep(KeptKind::Draft, file, {"a draft", {}}).has_value());
        CHECK(why(town.Terrain(kYard)) == "maps.save_first");
        REQUIRE(town.Kept().Drop(KeptKind::Draft, file).has_value());
    }
    std::string beyond = before.at("maps/inn.json");
    WriteFile(town.content / "maps/inn.json", beyond.replace(beyond.find("[9.0,"), 5, "[1e7,"));
    CHECK_FALSE(PlanTerrain(town.Read(), town.Kept(), {"inn", Utf8(town.root / "made.gox"), {0}, {}}, Taken).has_value());
    WriteFile(town.content / "maps/inn.json", before.at("maps/inn.json"));
    // A file of it that changed while it was worked out.
    const MapPlan late = town.Terrain(kYard);
    REQUIRE(late.change.has_value());
    WriteFile(town.content / "maps/inn.json", town.Text("maps/inn.json") + "\n");
    CHECK(StepsOf(*late.change, town.Read(), town.Kept()).error().code == ErrorCode::ChangedOutside);
    WriteFile(town.content / "maps/inn.json", before.at("maps/inn.json"));
    CHECK(town.All() == before);
}

TEST_CASE("of ground that is low enough to die on one is told, also where the rest is higher") {
    const Town town("terrain-low");
    REQUIRE(Do(town.Steps(kInn)).has_value());
    std::string map = town.Text("maps/inn.json");
    WriteFile(town.content / "maps/inn.json", map.insert(map.find('{') + 1, R"("kill_height": 0.5,)"));
    for (const int top : {1, 2}) { // of the east, in cells of half a metre
        const MapPlan plan = town.Terrain(Gox({{"Ground", {{{0, 0, 0}, {24, 2, 16}}, {{24, 0, 0}, {28, top, 16}}}}}));
        REQUIRE(plan.change.has_value());
        CHECK(std::ranges::count(plan.change->notes, "terrain.too_low", &Phrase::word) == (top == 1 ? 1 : 0));
    }
}

TEST_CASE("the command line lists the layers of a file and makes the ground of those that are named, or of those of the last time") {
    const Town town("terrain-command");
    REQUIRE(Do(town.Steps(kInn)).has_value());
    WriteFile(town.root / "build/target/_build/core/content/object_fps_pvp/bake.json",
              std::string(R"({"version": 1, "programs": {"inspect": ")") + GYO_EDITOR_INSPECT_PROBE + "\"}}");
    AnswerInn(town.Kept().Folder(), "");
    std::ostringstream said;
    const std::string game = ProjectFolder(town.root);
    const std::string file = Utf8(town.root / "made.gox");
    const auto ends = [&](const std::string_view name, std::vector<std::string> more) {
        said.str("");
        more.insert(more.begin(), {std::string(name), game, "inn"});
        return RunMapCommand(more, Utf8(town.root / "user"), said, said);
    };
    WriteFile(town.root / "made.gox", Gox({{"Ground", {{{0, 0, 0}, {24, 2, 16}}}}, {"Draft of a tower", {{{0, 2, 0}, {2, 4, 16}}}, false}}));
    CHECK(ends(op::kTerrainLayers, {"--file", file}) == 0);
    CHECK(said.str().find("1  used      \"Ground\"  768 blocks") != std::string::npos);
    CHECK(said.str().find("2  not used  \"Draft of a tower\"  64 blocks, hidden in Goxel") != std::string::npos);
    CHECK(said.str().ends_with("hidden in Goxel\n")); // there is nothing else in it
    WriteFile(town.root / "drawn.gox", ReadFile(town.root / "made.gox") + "PREV" + std::string(8, '\0'));
    CHECK(ends(op::kTerrainLayers, {"--file", Utf8(town.root / "drawn.gox")}) == 0);
    CHECK(said.str().ends_with("hidden in Goxel\nThe file also has: PREV\n"));
    CHECK(ends(op::kImportTerrain, {file, "--layers", "3"}) == 4);
    CHECK(ends(op::kImportTerrain, {file, "--layers", "0"}) == 2); // they are numbered from 1
    CHECK(ends(op::kImportTerrain, {file, "--layers", "1", "--layers", "2"}) == 0);
    CHECK(said.str().find("were moved to the ground nearby") != std::string::npos);
    CHECK(ends(op::kTerrainLayers, {}) == 0);
    CHECK(said.str().find("2  used ") != std::string::npos);
    CHECK(ends(op::kImportTerrain, {file}) == 0);
    CHECK(GridOf(town).At({0, 3, 0}).block != 0);
    WriteFile(town.root / "made.gox", Gox({{"Other", {{{0, 0, 0}, {24, 2, 16}}}}}));
    CHECK(ends(op::kImportTerrain, {file}) == 4);
    CHECK(said.str().find("not those of the last time") != std::string::npos);
}
