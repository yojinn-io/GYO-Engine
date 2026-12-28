// Several files into the game together, from the drafts to the last of them written (K-6, K-7, K-20).
#include "editor/data/Batch.hpp"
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
          workspace(Utf8(example.root / "user"), "sample", Utf8(example.root)) {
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
        const std::string was = R"({"version": 1, "tables": ["kit.json", "crate.json"]})";
        REQUIRE(workspace.Keep(KeptKind::Draft, kLoot, {R"({"version": 1, "tables": [)" + tables + "]}", VersionOf(was), was, Gone(tables)}).has_value());
    }
    // The tables that are not among them, as they are now.
    [[nodiscard]] std::map<std::string, std::uint64_t, std::less<>> Gone(const std::string& tables) const {
        std::map<std::string, std::uint64_t, std::less<>> gone;
        for (const std::string& path : {kKit, kCrate}) {
            const auto version = Need(VersionOfFile(project->PathOf(path)));
            if (version && tables.find(path.substr(5)) == std::string::npos) gone.emplace(path, *version);
        }
        return gone;
    }
    [[nodiscard]] PendingSave::Ask Ask() const {
        return [this](const std::vector<Candidate>& candidates) {
            CheckAnswer answer{{}, Reads(candidates)};
            for (const Candidate& one : candidates) answer.checked.push_back(one.path);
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
}

TEST_CASE("wherever it stops the next save, with nothing open, puts the rest in") {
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
             REQUIRE(game.workspace.Keep(KeptKind::Draft, "items/items.json", {Replaced(was, "\"nails/item.json\"", "\"nails/item.json\", \"tape/item.json\""), VersionOf(was), was}).has_value());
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
    };
    for (const Case& one : cases) {
        CAPTURE(one.name);
        bool readAlways = true;
        for (std::size_t stop = 0, all = 1; stop <= all; ++stop) {
            CAPTURE(stop);
            const Game game("all-stop-" + one.name);
            one.keep(game);
            const SavePlan plan = PlanSave(game.project, game.workspace, {}, game.Ask());
            all = plan.writes.size();
            REQUIRE(all > 0);
            for (std::size_t at = 0; at < stop; ++at) {
                const SavePlan::Write& write = plan.writes[at];
                if (write.text) game.example.Write(write.path, *write.text);
                else fs::remove(game.example.root / "content" / write.path);
            }
            readAlways = readAlways && game.Reads().empty();
            CHECK(game.IsRegistered());
            for (const auto& [path, outcome] : game.Save()) {
                CAPTURE(path);
                CHECK(outcome.state == SaveState::Saved);
            }
            CHECK(game.Reads().empty());
            CHECK(game.Drafts().empty());
            CHECK(game.Has(kKit) == (one.name != "instead"));
        }
        CHECK(readAlways == one.readsAlways);
    }
}

TEST_CASE("one that others added to the index meanwhile is there with mine, and its file too") {
    const Game game("all-index");
    KeepInn(game);
    game.example.Write("loot/theirs.json", Replaced(Inn(R"("item": "pack")"), "inn", "theirs"));
    game.example.Write(kLoot, R"({"version": 1, "tables": ["kit.json", "theirs.json", "crate.json"]})");
    const auto outcomes = game.Save();
    CHECK(outcomes.at(kLoot).state == SaveState::Saved);
    CHECK(outcomes.at(kLoot).base == Need(VersionOfFile(game.project->PathOf(kLoot))));
    CHECK(game.Text(kLoot).find(R"(["kit.json", "theirs.json", "inn.json", "crate.json"])") != std::string::npos);
    CHECK(game.Has("loot/theirs.json"));
    CHECK(game.Reads().empty());

    // The other way round: mine goes, and what others put in stays.
    REQUIRE(game.workspace.Keep(KeptKind::Draft, kLoot, {R"({"version": 1, "tables": ["inn.json", "crate.json"]})", {},
                                                         R"({"version": 1, "tables": ["kit.json", "inn.json", "crate.json"]})", game.Gone("crate.json")}).has_value());
    game.Keep(kKit, "of no use to one that goes");
    // While something has it, it stays, and so does its draft.
    CHECK(game.Save().at(kKit).state == SaveState::Draft);
    CHECK(Need(game.workspace.Read(KeptKind::Draft, kKit)).has_value());
    game.Keep(kTown, Replaced(game.Text(kTown), "\"kit\"", "\"inn\""));
    const auto after = game.Save();
    CHECK(after.at(kLoot).state == SaveState::Saved);
    CHECK(after.at(kKit).why.word == "save.removed");
    // Its draft does not come back with the file.
    CHECK_FALSE(Need(game.workspace.Read(KeptKind::Draft, kKit)).has_value());
    CHECK(game.workspace.AllOf(KeptKind::SetAside, kKit).size() == 1);
    CHECK(game.Text(kLoot).find(R"(["theirs.json", "inn.json", "crate.json"])") != std::string::npos);
    CHECK_FALSE(game.Has(kKit));

    // An index's draft that does not say what it was made from is not guessed at.
    REQUIRE(game.workspace.Keep(KeptKind::Draft, kLoot, {R"({"version": 1, "tables": []})", {}}).has_value());
    CHECK(game.Save().at(kLoot).state == SaveState::Draft);
    CHECK(game.Has(kInn));
}

TEST_CASE("an index that went in part goes on from there: what others do to it since is not undone") {
    const Game game("all-index-part");
    game.example.Change(kTown, "\"kit\"", "\"crate\"");
    game.example.Change(kCrate, "\"table\": \"kit\"", "\"item\": \"pack\"");
    const std::string bar = Replaced(Inn(R"("item": "pack")"), "inn", "bar");
    game.KeepTables(R"("crate.json", "bar.json", "inn.json")"); // without the kit
    game.Keep("loot/bar.json", bar);
    game.Keep(kInn, Inn(R"("item": "gone")"));
    const auto outcomes = game.Save();
    CHECK(outcomes.at(kLoot).why == Phrase{"save.draft_waits", {{"file", kInn}}});
    REQUIRE(outcomes.at(kLoot).left.has_value());
    CHECK(outcomes.at(kLoot).left->was == game.Text(kLoot));
    CHECK_FALSE(game.Has(kKit));
    // Others take the bar out and have a kit of their own.
    game.example.Write(kLoot, R"({"version": 1, "tables": ["kit.json", "crate.json"]})");
    fs::remove(game.example.root / "content/loot/bar.json");
    game.example.Write(kKit, Replaced(bar, "bar", "kit"));
    game.Keep(kInn, Inn(R"("item": "pack")"));
    CHECK(game.Save().at(kLoot).state == SaveState::Saved);
    CHECK(game.Text(kLoot).find(R"(["kit.json", "crate.json", "inn.json"])") != std::string::npos);
    CHECK(game.Has(kKit));
    CHECK(game.Drafts().empty());
}

TEST_CASE("what others change in a file that was only read is asked about again") {
    const Game game("all-read");
    game.Keep(kKit, Replaced(game.Text(kKit), "[2, 10]", "[2, 8]"));
    bool changed = false;
    const auto outcomes = Game::End(game.Begin([&](const std::vector<Candidate>& candidates) {
        auto answer = game.Ask()(candidates);
        if (!std::exchange(changed, true)) game.example.Change(kNailer, "\"capacity\": 10", "\"capacity\": 9");
        return answer;
    }));
    CHECK(outcomes.at(kKit).state == SaveState::Saved);
    CHECK(game.Reads().empty());
    changed = false;
    game.Keep(kKit, Replaced(game.Text(kKit), "[2, 8]", "[2, 9]"));
    const auto later = Game::End(game.Begin([&](const std::vector<Candidate>& candidates) {
        auto answer = game.Ask()(candidates);
        if (!std::exchange(changed, true)) game.example.Change(kNailer, "\"capacity\": 9", "\"capacity\": 5");
        return answer;
    }));
    CHECK(later.at(kKit).state == SaveState::Draft);
    // Nor is what others put in a catalog lost.
    const Game fresh("all-read-catalog");
    KeepInn(fresh);
    changed = false;
    Game::End(fresh.Begin([&](const std::vector<Candidate>& candidates) {
        if (!std::exchange(changed, true)) fresh.example.Change("asset_catalog.json", "\"assets\": [", "\"assets\": [{\"id\": \"their.crate\", \"type\": \"text\", \"path\": \"loot/crate.json\"}, ");
        return fresh.Ask()(candidates);
    }));
    CHECK(fresh.Text("asset_catalog.json").find("their.crate") != std::string::npos);
    CHECK(fresh.IsRegistered());
}

TEST_CASE("files that keep changing are told of every draft, also when what is open has nothing to save") {
    const Game game("all-changing");
    game.Keep(kKit, Replaced(game.Text(kKit), "[2, 10]", "[2, 8]"));
    const std::string town = game.Text(kTown);
    const auto outcomes = Game::End(Need(PendingSave::Begin(game.project, game.workspace, {{kTown, {town, VersionOf(town)}, true}}, &PlanSave, [&](const std::vector<Candidate>& candidates) {
        game.example.Write(kNailer, game.Text(kNailer) + " ");
        return game.Ask()(candidates);
    }, {})));
    CHECK(outcomes.at(kKit).why.word == "save.draft_changing");
    CHECK(outcomes.at(kTown).state == SaveState::Saved);
    CHECK(outcomes.at(kTown).why.word == "save.others_no_answer");
    CHECK(game.Text(kKit).find("[2, 10]") != std::string::npos);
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
