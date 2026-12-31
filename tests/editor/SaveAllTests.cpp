// Several files into the game together, from the drafts to the last of them written (K-6, K-7, K-20).
#include "editor/data/Batch.hpp"
#include "editor/data/Documents.hpp"
#include "editor/data/SaveAll.hpp"

#include "RecordsExample.hpp"
#include "TestSupport.hpp"

#include <algorithm>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace editor;
using namespace editor::data;
using namespace editor_tests;

namespace {

using Said = std::vector<std::string>;

const std::string kCrate = "loot/crate.json";
const std::string kKit = "loot/kit.json";
const std::string kInn = "loot/inn.json";
const std::string kLoot = "loot/loot.json";
const std::string kNailer = "weapons/nailer/weapon.json";
const std::string kTape = "items/tape/item.json";
const std::string kSmith = "merchants/smith/merchant.json";
const std::string kTown = "scenes/town.json";

std::string Replaced(std::string text, const std::string& written, const std::string& instead) {
    const std::size_t at = text.find(written);
    REQUIRE(at != std::string::npos);
    return text.replace(at, written.size(), instead);
}

// The project, the editor's folder and a game that reads all of the data: it takes no table with more rounds in the
// nailer than go into it, and none that has another table after it in the index.
struct Game final {
    explicit Game(const std::string& name)
        : example(name), project(std::make_shared<const Project>(Need(OpenProject(Utf8(example.root))))),
          workspace(Utf8(example.root / "user"), "sample", Utf8(example.root), Utf8(example.root / "content")) {
        example.Write("asset_catalog.json", R"({"version": 1, "assets": [{"id": "example.loot.kit", "type": "text", "path": "loot/kit.json"}]})");
    }

    [[nodiscard]] std::string Text(const std::string& path) const { return ReadFile(example.root / "content" / path); }
    [[nodiscard]] bool Has(const std::string& path) const { return fs::exists(example.root / "content" / path); }

    [[nodiscard]] Problems Reads(const std::vector<Candidate>& candidates = {}) const {
        Records::Changes changes;
        for (const Candidate& one : candidates) changes.insert_or_assign(one.path, Need(FileContent::Read(one.text, one.path)));
        const Records all = Records::Read(project).With(changes);
        Problems problems = all.Wrong();
        std::ranges::copy(all.WrongInScene(kTown), std::back_inserter(problems));
        std::erase_if(problems, [](const Problem& one) { return one.severity != Severity::Error; });
        // Its number after that, however the file is laid out; none when it is not there.
        const auto after = [](std::string text, const std::string& before) -> std::optional<int> {
            std::erase_if(text, [](const char one) { return one == ' ' || one == '\n'; });
            const std::size_t at = text.find(before);
            return at == std::string::npos ? std::nullopt : std::optional(std::stoi(text.substr(at + before.size())));
        };
        const auto capacity = after(all.Find("weapons", "nailer/weapon.json", true)->content->Text(), "\"capacity\":");
        REQUIRE(capacity.has_value());
        for (const Entry& table : *all.Of("loot_tables")) {
            const auto rounds = table.content ? after(table.content->Text(), "\"rounds\":[2,") : std::nullopt;
            if (!rounds || *rounds <= *capacity) continue;
            problems.push_back({.path = table.path, .member = "pools[0].entries[0].rounds", .message = Phrase{"check.game", {}}, .detail = "too many"});
        }
        const std::vector<Entry>& tables = *all.Of("loot_tables");
        for (auto table = tables.begin(); table != tables.end(); ++table) {
            for (const std::string& named : all.NamedIn(table->path, {}, "")) {
                if (std::none_of(table, tables.end(), [&](const Entry& later) { return later.path == named; })) continue;
                problems.push_back({.path = table->path, .member = "pools", .message = Phrase{"check.game", {}}, .detail = "of a later table"});
            }
        }
        return problems;
    }

    void Keep(const std::string& path, const std::string& text) const {
        const auto version = Need(VersionOfFile(project->PathOf(path)));
        REQUIRE(workspace.Keep(KeptKind::Draft, path, {text, version}).has_value());
    }
    void KeepTables(const std::string& tables) const {
        Keep(kLoot, R"({"version": 1, "tables": [)" + tables + "]}");
    }
    [[nodiscard]] PendingSave::Ask Ask() const {
        return [this](const std::vector<Candidate>& candidates) {
            CheckAnswer answer{{}, Reads(candidates)};
            for (const Candidate& one : candidates) (project->description.IsAssetFile(one.path) ? answer.unlisted : answer.checked).push_back(one.path);
            return Result<CheckAnswer>(std::move(answer));
        };
    }
    // Nothing open: the drafts alone.
    std::map<std::string, SaveOutcome> Save() const { return End(Begin(Ask())); }
    [[nodiscard]] PendingSave Begin(const PendingSave::Ask& ask) const {
        return Need(PendingSave::Begin(project, workspace, {}, &PlanSave, ask, {}));
    }
    static std::map<std::string, SaveOutcome> End(PendingSave save) {
        std::optional<PendingSave::Outcomes> outcomes;
        while (!outcomes) outcomes = save.Poll({});
        std::map<std::string, SaveOutcome> ended;
        for (const auto& [path, outcome] : *outcomes) ended.emplace(path, Need(outcome));
        return ended;
    }
    [[nodiscard]] Said Drafts() const {
        Said paths;
        for (const SaveRequest& one : data::Drafts(Records::Read(project), workspace)) paths.push_back(one.contentPath);
        return paths;
    }
    [[nodiscard]] bool IsRegistered() const {
        const auto catalogs = GYO::Engine::Asset::ReadContent(project->content);
        REQUIRE(catalogs.has_value());
        const Problems missing = Unregistered(Records::Read(project), *catalogs);
        const bool hasNew = std::ranges::none_of(missing, [](const Problem& one) { return one.path == kInn || one.path == kTape; });
        // What is registered and not there keeps the game from being put together.
        return hasNew && std::ranges::all_of(catalogs->catalogs.front().assets, [&](const auto& asset) { return Has(asset.path); });
    }

    Example example;
    std::shared_ptr<const Project> project;
    Workspace workspace;
};

std::string Inn(const std::string& entry) {
    return R"({"version": 1, "id": "inn", "pools": [{"rolls": [1, 1], "entries": [{"weight": 1, )" + entry + "}]}]}";
}

// A new table, what refers to it, and two that have nothing to do with it.
void KeepInn(const Game& game) {
    game.KeepTables(R"("kit.json", "crate.json", "inn.json")");
    game.Keep(kInn, Inn(R"("item": "pack")"));
    game.Keep(kCrate, Replaced(game.Text(kCrate), "\"table\": \"kit\"", "\"table\": \"inn\""));
    game.Keep(kTown, Replaced(game.Text(kTown), "\"crate\"", "\"inn\""));
    game.Keep(kNailer, Replaced(game.Text(kNailer), "16.125", "20"));
    game.Keep(kSmith, Replaced(game.Text(kSmith), "鍛冶屋", "鍛冶"));
}

const std::vector<std::string> kInnFiles{kInn, kCrate, kTown, kNailer, kSmith};

// The first sound of a weapon's clips: two files that are not there yet, and the one that is to name them.
const std::string kHeld = "weapons/nailer/held/nailer_held.json";
const std::string kEvents = "weapons/nailer/held/events.json";
const std::string kSounds = "weapons/nailer/held/sounds.json";
void KeepSounds(const Game& game) {
    game.example.Write(kHeld, R"({"version": 1})");
    game.example.Write("asset_catalog.json", Replaced(game.Text("asset_catalog.json"), "[", R"([{"id": "example.held.nailer", "type": "text", "path": "weapons/nailer/held/nailer_held.json"}, )"));
    game.Keep(kHeld, R"({"version": 1, "events": "example.events.nailer", "event_sounds": "example.sounds.nailer"})");
    game.Keep(kEvents, R"({"version": 2, "clips": []})");
    game.Keep(kSounds, R"({"version": 2, "events": {}})");
}

} // namespace

TEST_CASE("whichever of them is wrong, the game reads what is written, and those that have nothing to do with it are in") {
    const std::map<std::string, std::string> broken{{kInn, Inn(R"("item": "gone")")},
                                                    {kCrate, R"({"version": 1, "id": "crate", "pools": []})"},
                                                    {kTown, R"({"version": 1, "objects": [{"id": 801, "set": "chests", "data": {"table": "gone"}}]})"},
                                                    {kNailer, "{"},
                                                    {kSmith, "[]"}};
    for (const std::string& wrong : kInnFiles) {
        CAPTURE(wrong);
        const Game game("all-one-wrong");
        KeepInn(game);
        game.Keep(wrong, broken.at(wrong));
        const auto outcomes = game.Save();
        CHECK(game.Reads().empty());
        CHECK(game.IsRegistered());
        CHECK(outcomes.at(wrong).state == SaveState::Draft);
        CHECK_FALSE(outcomes.at(wrong).problems.empty());
        const bool waits = wrong == kInn;
        for (const std::string& path : kInnFiles) {
            CAPTURE(path);
            const bool stays = path == wrong || (waits && (path == kCrate || path == kTown));
            CHECK((outcomes.at(path).state == SaveState::Draft) == stays);
            CHECK(std::ranges::count(game.Drafts(), path) == (stays ? 1 : 0));
            if (stays && path != wrong) CHECK(outcomes.at(path).why == Phrase{"save.draft_waits", {{"file", kInn}}});
        }
        CHECK((outcomes.at(kLoot).state == SaveState::Draft) == waits);
        CHECK(game.Has(kInn) == !waits);
    }
}

TEST_CASE("what an unchanged file does not go with stays a draft, and what was wrong before holds nothing back") {
    const Game game("all-outside");
    game.Keep(kNailer, Replaced(game.Text(kNailer), "\"capacity\": 10", "\"capacity\": 5"));
    game.Keep(kSmith, Replaced(game.Text(kSmith), "鍛冶屋", "鍛冶"));
    auto outcomes = game.Save();
    CHECK(outcomes.at(kNailer).why == Phrase{"save.draft_breaks", {{"path", kKit}}});
    CHECK(outcomes.at(kNailer).answer.has_value());
    CHECK(outcomes.at(kSmith).state == SaveState::Saved);
    CHECK(game.Reads().empty());
    // With the table changed as well both go.
    game.Keep(kKit, Replaced(game.Text(kKit), "[2, 10]", "[2, 5]"));
    outcomes = game.Save();
    CHECK(outcomes.size() == 2);
    CHECK(game.Reads().empty());
    CHECK(game.Drafts().empty());
    // The other way round in the game's files already.
    game.example.Change(kKit, "[2, 5]", "[2, 7]");
    REQUIRE(game.Reads().size() == 1);
    game.Keep(kSmith, Replaced(game.Text(kSmith), "鍛冶", "店"));
    game.Keep(kNailer, Replaced(game.Text(kNailer), "16.125", "20"));
    CHECK(game.Save().at(kSmith).state == SaveState::Saved);
    // What is wrong in it alone is not asked about without it.
    game.Keep(kKit, Replaced(game.Text(kKit), "[2, 7]", "[2, 60]"));
    Game::End(game.Begin([&](const auto& candidates) { CHECK_FALSE(candidates.empty()); return game.Ask()(candidates); }));
}

TEST_CASE("wherever it stops the next save, with nothing open, puts the rest in, or says that it cannot") {
    struct Case final {
        std::string name;
        std::function<void(const Game&)> keep;
        bool readsAlways;
    };
    const std::vector<Case> cases{
        {"new", KeepInn, true},
        {"two-kinds", [](const Game& game) {
             KeepInn(game);
             const std::string was = game.Text("items/items.json");
             REQUIRE(game.workspace.Keep(KeptKind::Draft, "items/items.json", {Replaced(was, "\"nails/item.json\"", "\"nails/item.json\", \"tape/item.json\""), VersionOf(was)}).has_value());
             game.Keep(kTape, Replaced(Replaced(game.Text("items/nails/item.json"), "\"nails\"", "\"tape\""), "item.nails.name", "item.tape.name"));
             game.Keep(kInn, Inn(R"("item": "tape", "count": [1, 2])"));
         }, true},
        {"instead", [](const Game& game) {
             KeepInn(game);
             game.KeepTables(R"("crate.json", "inn.json")");
             game.Keep(kTown, Replaced(game.Text(kTown), "\"kit\"", "\"inn\""));
         }, true},
        {"more-rounds", [](const Game& game) {
             game.Keep(kNailer, Replaced(game.Text(kNailer), "\"capacity\": 10", "\"capacity\": 40"));
             game.Keep(kKit, Replaced(game.Text(kKit), "[2, 10]", "[2, 40]"));
         }, true},
        {"fewer-rounds", [](const Game& game) {
             game.Keep(kNailer, Replaced(game.Text(kNailer), "\"capacity\": 10", "\"capacity\": 5"));
             game.Keep(kKit, Replaced(game.Text(kKit), "[2, 10]", "[2, 5]"));
         }, false},
        {"first-sound", KeepSounds, true},
    };
    for (const Case& one : cases) {
        CAPTURE(one.name);
        bool readAlways = true;
        for (std::size_t stop = 0, all = 1; stop <= all; ++stop) {
            CAPTURE(stop);
            const Game game("all-stop-" + one.name);
            one.keep(game);
            const std::string first = game.Text(kLoot);
            const SavePlan plan = PlanSave(game.project, game.workspace, {}, game.Ask());
            std::string last = first;
            for (const SavePlan::Write& write : plan.writes) last = write.path == kLoot ? *write.text : last;
            all = plan.writes.size();
            REQUIRE(all > 0);
            for (std::size_t at = 0; at < stop; ++at) {
                const SavePlan::Write& write = plan.writes[at];
                if (write.text) game.example.Write(write.path, *write.text);
                else fs::remove(game.example.root / "content" / write.path);
            }
            readAlways = readAlways && game.Reads().empty();
            CHECK(game.IsRegistered());
            const bool isBetween = game.Text(kLoot) != first && game.Text(kLoot) != last;
            const auto outcomes = game.Save();
            // An index that gets one and loses another is written twice: between the two it is no version anyone made.
            if (isBetween) {
                CHECK(outcomes.at(kLoot).state == SaveState::ChangedOutside);
                continue;
            }
            for (const auto& [path, outcome] : outcomes) {
                CAPTURE(path);
                CHECK(outcome.state == SaveState::Saved);
            }
            CHECK(game.Reads().empty());
            CHECK(game.Drafts().empty());
            if (stop == 0) CHECK(game.Has(kKit) == (one.name != "instead"));
        }
        CHECK(readAlways == one.readsAlways);
    }
}

TEST_CASE("what a weapon's clips sound by waits as drafts where the data is opened, and one of them that changed outside keeps the others") {
    const Game game("all-sounds");
    KeepSounds(game);
    static_cast<void>(Documents::Open(game.project, game.workspace));
    CHECK(game.Drafts().size() == 3);
    for (const auto& [path, outcome] : game.Save()) CHECK(outcome.state == SaveState::Saved);
    // One that is in the game goes alone.
    game.Keep(kEvents, R"({"version": 2, "clips": [1]})");
    CHECK(game.Save().at(kEvents).state == SaveState::Saved);
    CHECK(game.Text(kEvents).find("[1]") != std::string::npos);
    game.Keep(kEvents, R"({"version": 2, "clips": [2]})");
    game.Keep(kSounds, R"({"version": 2, "events": {}, "more": 1})");
    game.example.Write(kSounds, "{}");
    const auto outcomes = game.Save();
    CHECK(outcomes.at(kSounds).state == SaveState::ChangedOutside);
    CHECK(outcomes.at(kEvents).why == Phrase{"save.draft_waits", {{"file", kSounds}}});
    CHECK(game.Text(kSounds) == "{}");
    CHECK(game.Text(kEvents).find("[1]") != std::string::npos);
}

TEST_CASE("one that goes is taken out with its file, once nothing has it, and its draft with it") {
    const Game game("all-index");
    KeepInn(game);
    const FileVersion saved = game.Save().at(kLoot).base;
    CHECK(saved == Need(VersionOfFile(game.project->PathOf(kLoot))));
    CHECK(game.Text(kLoot).find(R"(["kit.json", "inn.json", "crate.json"])") != std::string::npos);
    game.Keep(kLoot, R"({"version": 1, "tables": ["inn.json", "crate.json"]})");
    game.Keep(kKit, "of no use to one that goes");
    CHECK(game.Save().at(kKit).state == SaveState::Draft);
    CHECK(Need(game.workspace.Read(KeptKind::Draft, kKit)).has_value());
    // Without a draft of its own as well: it is said of the file that is there.
    REQUIRE(game.workspace.Drop(KeptKind::Draft, kKit).has_value());
    CHECK(game.Save().at(kKit).base == Need(VersionOfFile(game.project->PathOf(kKit))));
    game.Keep(kKit, "of no use to one that goes");
    game.Keep(kTown, Replaced(game.Text(kTown), "\"kit\"", "\"inn\""));
    const auto after = game.Save();
    CHECK(after.at(kLoot).state == SaveState::Saved);
    CHECK(after.at(kKit).why.word == "save.removed");
    CHECK_FALSE(Need(game.workspace.Read(KeptKind::Draft, kKit)).has_value());
    CHECK(game.Text(kLoot).find(R"(["inn.json", "crate.json"])") != std::string::npos);
    CHECK_FALSE(game.Has(kKit));

    // A draft that is no index is not guessed at, nor does it hold a table back.
    game.Keep(kLoot, "{}");
    game.Keep(kCrate, game.Text(kCrate) + " ");
    const auto unread = game.Save();
    CHECK(unread.at(kLoot).why.word == "save.unread_draft");
    CHECK(unread.at(kCrate).state == SaveState::Saved);
}

TEST_CASE("what is wrong with an index itself is told of it, not what waits for it; what the save registers is not told of") {
    const Game game("all-index-wrong");
    KeepInn(game);
    const auto outcomes = Game::End(game.Begin([&](const std::vector<Candidate>& candidates) {
        auto answer = game.Ask()(candidates);
        if (std::ranges::find(candidates, kLoot, &Candidate::path) != candidates.end()) answer->problems.push_back({.path = kLoot, .member = "tables", .message = Phrase{"check.game", {}}, .detail = "too many"});
        return answer;
    }));
    CHECK(outcomes.at(kLoot).why.word == "save.draft_errors");
    CHECK(outcomes.at(kInn).why == Phrase{"save.draft_waits", {{"file", kLoot}}});
    CHECK_FALSE(game.Save().contains("asset_catalog.json"));
    CHECK(game.IsRegistered());
}

TEST_CASE("an index that changed outside is not written over, and nothing goes because of it") {
    const Game game("all-index-outside");
    KeepInn(game);
    game.example.Write("loot/theirs.json", Replaced(Inn(R"("item": "pack")"), "inn", "theirs"));
    game.example.Write(kLoot, R"({"version": 1, "tables": ["kit.json", "theirs.json", "crate.json"]})");
    const std::string theirs = game.Text(kLoot);
    const auto outcomes = game.Save();
    CHECK(outcomes.at(kLoot).state == SaveState::ChangedOutside);
    CHECK(outcomes.at(kInn).why == Phrase{"save.draft_waits", {{"file", kLoot}}});
    CHECK(outcomes.at(kNailer).state == SaveState::Saved);
    CHECK_FALSE(outcomes.contains("loot/theirs.json"));
    CHECK(game.Text(kLoot) == theirs);
    CHECK(game.Has("loot/theirs.json"));
    CHECK_FALSE(game.Has(kInn));
}

TEST_CASE("tables that change which has which are put in order, though nothing was done to their index") {
    const Game game("all-order");
    game.Keep(kCrate, Replaced(game.Text(kCrate), "\"table\": \"kit\"", "\"item\": \"pack\""));
    game.Keep(kKit, Replaced(game.Text(kKit), "\"item\": \"nails\", \"count\": [5, 50]", "\"table\": \"crate\""));
    const auto outcomes = game.Save();
    for (const auto& [path, outcome] : outcomes) CHECK(outcome.state == SaveState::Saved);
    CHECK(game.Text(kLoot).find(R"(["crate.json", "kit.json"])") != std::string::npos);
    // Whoever has it open would take the new order for a change from outside.
    REQUIRE(outcomes.contains(kLoot));
    CHECK(outcomes.at(kLoot).base == VersionOf(game.Text(kLoot)));
    // Its draft, when it cannot be read, is still told of.
    WriteFile(game.workspace.PathOf(KeptKind::Draft, kLoot), "of a later editor");
    game.Keep(kKit, Replaced(game.Text(kKit), "\"table\": \"crate\"", "\"item\": \"pack\""));
    game.Keep(kCrate, Replaced(game.Text(kCrate), "\"item\": \"pack\"", "\"table\": \"kit\""));
    const auto back = game.Save();
    CHECK(game.Text(kLoot).find(R"(["kit.json", "crate.json"])") != std::string::npos);
    CHECK(back.at(kLoot).why.word == "save.unread_draft");
    CHECK(back.at(kLoot).base == VersionOf(game.Text(kLoot)));
    fs::remove(game.workspace.PathOf(KeptKind::Draft, kLoot));
    game.example.Write(kLoot, R"({"version": 1})");
    CHECK(PlanSave(game.project, game.workspace, {{kKit, {game.Text(kKit) + " ", {}}}}, game.Ask()).files.at(kKit).state != SaveState::Saved);
}

TEST_CASE("an index that went in part goes on from there") {
    const Game game("all-index-part");
    game.example.Change(kTown, "\"kit\"", "\"crate\"");
    game.example.Change(kCrate, "\"table\": \"kit\"", "\"item\": \"pack\"");
    const std::string bar = Replaced(Inn(R"("item": "pack")"), "inn", "bar");
    game.KeepTables(R"("crate.json", "bar.json", "inn.json")"); // without the kit
    game.Keep("loot/bar.json", bar);
    game.Keep(kInn, Inn(R"("item": "gone")"));
    const auto outcomes = game.Save();
    CHECK(outcomes.at(kLoot).why == Phrase{"save.draft_waits", {{"file", kInn}}});
    CHECK(outcomes.at(kLoot).base == VersionOf(game.Text(kLoot)));
    CHECK(Need(game.workspace.Read(KeptKind::Draft, kLoot))->base == outcomes.at(kLoot).base);
    CHECK_FALSE(game.Has(kKit));
    game.Keep(kInn, Inn(R"("item": "pack")"));
    CHECK(game.Save().at(kLoot).state == SaveState::Saved);
    CHECK(game.Text(kLoot).find(R"(["crate.json", "bar.json", "inn.json"])") != std::string::npos);
    CHECK(game.Drafts().empty());
}

TEST_CASE("an index whose order was wrong goes on from what was written of it") {
    const Game game("all-order-part");
    game.example.Write(kLoot, R"({"version": 1, "tables": ["crate.json", "kit.json"]})");
    game.KeepTables(R"("crate.json", "kit.json", "inn.json")");
    game.Keep(kInn, Inn(R"("item": "gone")"));
    game.Keep(kCrate, Replaced(game.Text(kCrate), "\"table\": \"kit\"", "\"item\": \"pack\""));
    const auto outcomes = game.Save();
    CHECK(outcomes.at(kLoot).base == VersionOf(game.Text(kLoot)));
    game.Keep(kInn, Inn(R"("item": "pack")"));
    CHECK(game.Save().at(kLoot).state == SaveState::Saved);
    CHECK(game.Has(kInn));
}

TEST_CASE("when a catalog changes while the game is asked nothing is written, and every draft is told of") {
    const Game game("all-changing");
    KeepInn(game);
    const std::string town = game.Text(kTown);
    bool changed = false;
    const auto outcomes = Game::End(Need(PendingSave::Begin(game.project, game.workspace, {{kTown, {town, VersionOf(town)}, true}}, &PlanSave, [&](const std::vector<Candidate>& candidates) {
        if (!std::exchange(changed, true)) game.example.Change("asset_catalog.json", "\"assets\": [", "\"assets\": [{\"id\": \"their.crate\", \"type\": \"text\", \"path\": \"loot/crate.json\"}, ");
        return game.Ask()(candidates);
    }, {})));
    CHECK(outcomes.at(kInn).why.word == "save.draft_changing");
    CHECK(outcomes.at(kTown).state == SaveState::Saved);
    CHECK(outcomes.at(kTown).why.word == "save.others_no_answer");
    CHECK_FALSE(game.Has(kInn));
    CHECK(game.Text("asset_catalog.json").find("their.crate") != std::string::npos);
    CHECK(game.Save().at(kInn).state == SaveState::Saved);
}

TEST_CASE("without an answer everything stays a draft; one that cannot be read is told and left") {
    const Game game("all-unanswered");
    KeepInn(game);
    const std::string before = game.Text(kLoot);
    int asked = 0;
    // The first question is answered, the one about what was there before is not.
    const PendingSave::Ask ask = [&](const std::vector<Candidate>& candidates) -> Result<CheckAnswer> {
        ++asked;
        if (candidates.empty()) return GYO::Engine::Base::Err(Error::Make(ErrorCode::TimedOut, "none"));
        return CheckAnswer{{}, {{.path = kKit, .message = Phrase{"check.game", {}}}}};
    };
    const SavePlan plan = PlanSave(game.project, game.workspace, {}, ask);
    CHECK(asked == 2);
    CHECK(plan.writes.empty());
    for (const auto& [path, outcome] : plan.files) CHECK(outcome.state == SaveState::Draft);
    CHECK(plan.files.at(kInn).why.word == "save.draft_no_answer");

    CHECK(game.Text(kLoot) == before);
    WriteFile(game.workspace.PathOf(KeptKind::Draft, kSmith), "{");
    Problems unread;
    CHECK(data::Drafts(Records::Read(game.project), game.workspace, &unread).size() == 5);
    REQUIRE(unread.size() == 1);
    CHECK(unread.front().path == kSmith);
    CHECK(game.Save().at(kSmith).why.word == "save.unread_draft");
    CHECK(ReadFile(game.workspace.PathOf(KeptKind::Draft, kSmith)) == "{");
    // One that is open as the game's file has it: the draft of it is another's.
    game.Keep(kNailer, Replaced(game.Text(kNailer), "\"capacity\": 10", "\"capacity\": 9"));
    CHECK(PlanSave(game.project, game.workspace, {{kNailer, {}, true}}, game.Ask()).files.count(kNailer) == 0);
}
