// The game's data open for changing: the steps back of each file, chances, copies, saving, and the operations the
// command line and the window share (K-13, K-15).
#include "editor/data/Batch.hpp"
#include "editor/data/Operations.hpp"
#include "editor/data/SaveAll.hpp"

#include "RecordsExample.hpp"
#include "TestSupport.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <sstream>
#include <string>
#include <thread>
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
const std::string kSmith = "merchants/smith/merchant.json";
const std::string kEntries = "pools[0].entries";

// A project, and windows on it with one user's folder.
struct DataGame final {
    explicit DataGame(const std::string& name) : example(name) {
        for (const std::string& path : std::vector<std::string>{kCrate, kKit}) {
            assets += (assets.empty() ? "" : ", ") + (R"({"id": "example.loot.)" + path.substr(5, path.size() - 10) + R"(", "type": "text", "path": ")" + path + "\"}");
        }
        example.Write("asset_catalog.json", R"({"version": 1, "assets": [)" + assets + "]}");
    }

    [[nodiscard]] Session Open() const {
        Session session = Need(OpenSession(Utf8(example.root), Utf8(example.root / "user"), &PlanSave));
        // A game that finds what the editor finds.
        session.ask = [project = std::make_shared<const Project>(Need(OpenProject(Utf8(example.root))))](const std::vector<Candidate>& candidates) {
            Records::Changes changes;
            CheckAnswer answer;
            for (const Candidate& one : candidates) {
                changes.insert_or_assign(one.path, Need(FileContent::Read(one.text, one.path)));
                answer.checked.push_back(one.path);
            }
            answer.problems = Records::Read(project).With(changes).Wrong();
            return Result<CheckAnswer>(std::move(answer));
        };
        return session;
    }
    [[nodiscard]] Workspace Kept() const { return {Utf8(example.root / "user"), "example", Utf8(example.root)}; }
    [[nodiscard]] std::string Text(const std::string& path) const { return ReadFile(example.root / "content" / path); }
    [[nodiscard]] bool Has(const std::string& path) const { return fs::exists(example.root / "content" / path); }
    [[nodiscard]] bool HasDraft(const std::string& path) const { return Need(Kept().Read(KeptKind::Draft, path)).has_value(); }
    // Every file of the content and what it says.
    [[nodiscard]] std::map<std::string, std::string> All() const {
        std::map<std::string, std::string> all;
        for (const auto& one : fs::recursive_directory_iterator(example.root / "content")) {
            if (one.is_regular_file()) all.emplace(Utf8(one.path()), ReadFile(one.path()));
        }
        return all;
    }

    Example example;
    std::string assets;
};

// meanwhile: after it began.
std::map<std::string, SaveOutcome> Save(Session& session, const std::function<void()>& meanwhile = [] {}) {
    REQUIRE(Need(Operations().CallText(session, op::kSave, "{}")).has_value());
    meanwhile();
    while (session.Waiting()) {
        session.Poll({});
        std::this_thread::yield();
    }
    std::map<std::string, SaveOutcome> ended;
    for (const auto& [path, outcome] : *session.saved) ended.emplace(path, Need(outcome));
    return ended;
}

std::string Copied(Session& session, const std::string& kind, const std::string& from, const std::string& id) {
    return Need(session.documents.Copy(Need(session.documents.Find(kind, from)), id));
}

std::vector<double> ChancesIn(const Documents& documents, const std::string& path) { return Need(documents.ChancesOf(path, kEntries)); }

void CheckNear(const std::vector<double>& chances, const std::vector<double>& wanted) {
    REQUIRE(chances.size() == wanted.size());
    for (std::size_t at = 0; at < chances.size(); ++at) CHECK(chances[at] == doctest::Approx(wanted[at]).epsilon(0.005));
}

Said Tables(const Documents& documents) {
    Said ids;
    for (const Entry& entry : *documents.All().Of("loot_tables")) ids.push_back(entry.id);
    return ids;
}

} // namespace

TEST_CASE("a field is set where a problem names it, whatever is written there, and each file has its own steps back") {
    const DataGame project("documents-set");
    Session session = project.Open();
    Documents& open = session.documents;
    const auto damage = [&] { return Need(open.Find("weapons", "nailer/weapon.json")).content->Text().find("\"shot_damage\":20") != std::string::npos; };
    REQUIRE(open.Set(kNailer, "rules.shot_damage", "20").has_value());
    REQUIRE(open.Set(kCrate, kEntries + "[0].count", "[10, 50]").has_value());
    CHECK(damage());
    CHECK(open.Unkept() == Said{kCrate, kNailer});
    CHECK(open.Undo(kNailer));
    CHECK_FALSE(damage());
    CHECK_FALSE(open.Undo(kNailer));
    CHECK(open.CanUndo(kCrate));
    CHECK(open.Redo(kNailer));
    CHECK(damage());

    // What is wrong is kept and said, at its place.
    REQUIRE(open.Set(kCrate, kEntries + "[1].table", "\"gone\"").has_value());
    const Problems wrong = open.Check();
    CHECK(std::ranges::any_of(wrong, [](const Problem& one) { return one.path == kCrate && one.member == kEntries + "[1].table"; }));
    REQUIRE(open.Undo(kCrate));

    for (const auto& [member, value] : std::map<std::string, std::string>{{"viewmodel", "{}"}, {"rules.nothing", "1"}, {"rules.shot_damage", "ten"},
                                                                       {"rules.shot_damage.more", "1"}, {"rules[0]", "1"}, {"", "1"}}) {
        CAPTURE(member);
        CHECK_FALSE(open.Set(kNailer, member, value).has_value());
    }
    CHECK(open.Set(kCrate, "id", "\"box\"").error().code == ErrorCode::Unknown);
    CHECK_FALSE(open.Set("loot/gone.json", "id", "1").has_value());
    // A line's text, one in another case than it is, and one that need not be there.
    CHECK(open.Set(kSmith, "greeting.text", "\"やあ\"").has_value());
    CHECK(open.Set(kCrate, kEntries + "[3].item", "\"nails\"").has_value());
    CHECK(open.Set("items/nails/item.json", "stack", "null").has_value());
}

TEST_CASE("chances are those asked for, also after a step back, and what is taken out gives back what it took") {
    const DataGame project("documents-chances");
    Session session = project.Open();
    Documents& open = session.documents;
    CheckNear(ChancesIn(open, kCrate), {0.6, 0.15, 0.05, 0.2});
    REQUIRE(open.SetChance(kCrate, kEntries + "[2]", 0.003).has_value());
    CHECK(ChancesIn(open, kCrate)[2] == doctest::Approx(0.003).epsilon(1e-3));
    REQUIRE(open.Undo(kCrate));
    REQUIRE(open.SetChance(kCrate, kEntries + "[2]", 0.24, 3).has_value());
    CheckNear(ChancesIn(open, kCrate), {0.6, 0.15, 0.24, 0.01});
    REQUIRE(open.Undo(kCrate));

    const std::string before = Need(open.Find("loot_tables", "crate")).content->Text();
    CHECK(Need(open.AddRow(kCrate, kEntries, R"({"item": "nailer", "rounds": [1, 1]})", 0.07)) == kEntries + "[4]");
    CheckNear(ChancesIn(open, kCrate), {0.558, 0.1395, 0.0465, 0.186, 0.07});
    // Another list, or another field, between them takes nothing from it.
    REQUIRE(open.Set(kCrate, "pools[0].rolls", "[1, 4]").has_value());
    REQUIRE(open.Set(kCrate, "pools[0].rolls", "[1, 3]").has_value());
    REQUIRE(open.RemoveRow(kCrate, kEntries + "[4]").has_value());
    CHECK(Need(open.Find("loot_tables", "crate")).content->Text() == before);
    // Each step has its own: two changes, and one of them back.
    REQUIRE(open.AddRow(kCrate, kEntries, R"({"item": "pack"})", 0.07).has_value());
    REQUIRE(open.SetChance(kCrate, kEntries + "[4]", 0.013).has_value());
    REQUIRE(open.Undo(kCrate));
    REQUIRE(open.RemoveRow(kCrate, kEntries + "[4]").has_value());
    CHECK(Need(open.Find("loot_tables", "crate")).content->Text() == before);
    REQUIRE(open.RemoveRow(kCrate, kEntries + "[0]", 2).has_value());
    CheckNear(ChancesIn(open, kCrate), {0.15, 0.65, 0.2});

    // One alone has all of it; the last of them goes as any row does.
    CheckNear(ChancesIn(open, kKit), {1.0});
    REQUIRE(open.RemoveRow(kKit, kEntries + "[0]").has_value());
    CHECK(ChancesIn(open, kKit).empty());
    REQUIRE(open.AddRow(kKit, kEntries, R"({"item": "pack"})").has_value());
    CheckNear(ChancesIn(open, kKit), {1.0});
    REQUIRE(open.RemoveRow(kKit, kEntries + "[0]").has_value());
    CHECK(open.AddRow(kKit, kEntries).has_value());
    CheckNear(ChancesIn(open, kKit), {1.0});

    CHECK_FALSE(open.SetChance(kKit, kEntries + "[0]", 0.5).has_value()); // alone
    CHECK_FALSE(open.SetChance(kCrate, kEntries + "[0]", 0.5, 0).has_value());
    CHECK_FALSE(open.SetChance(kCrate, kEntries + "[9]", 0.5).has_value());
    CHECK_FALSE(open.RemoveRow(kCrate, kEntries + "[0]", 9).has_value());
    CHECK_FALSE(open.SetChance(kSmith, "offers[0]", 0.5).has_value());
    CHECK_FALSE(open.AddRow(kSmith, "offers", {}, 0.5).has_value());
    for (const std::string& row : Said{"[]", "[99999999999999999999]", "[1", "[-1]", "[1].", ""}) CHECK_FALSE(open.SetChance(kCrate, kEntries + row, 0.5).has_value());
    CHECK_FALSE(open.RemoveRow(kCrate, "pools").has_value());
    REQUIRE(open.Set(kCrate, kEntries + "[0].weight", "0").has_value());
    CHECK_FALSE(open.SetChance(kCrate, kEntries + "[1]", 0.5).has_value());
    CHECK_FALSE(open.ChancesOf(kCrate, kEntries).has_value());
    CHECK(open.RemoveRow(kCrate, kEntries + "[0]").has_value()); // what is wrong can go
}

TEST_CASE("a row is added to a list that is not there, as a new one starts or as it is given") {
    const DataGame project("documents-rows");
    Session session = project.Open();
    Documents& open = session.documents;
    const std::string nails = "items/nails/item.json";
    CHECK(Need(open.AddRow(nails, "container")) == "container[0]");
    CHECK(Need(open.AddRow(nails, "container", R"({"name": "two", "kind": "pack"})")) == "container[1]");
    CHECK(Need(open.Find("items", "nails")).content->Text().find(R"("container":[{"name":"slot_1","kind":"pack"},{"name":"two","kind":"pack"}])") != std::string::npos);
    CHECK(open.Undo(nails));
    CHECK(open.Undo(nails));
    CHECK(Need(open.Find("items", "nails")).content->Text().find("container") == std::string::npos);
    CHECK_FALSE(open.AddRow(nails, "stack").has_value());
    CHECK_FALSE(open.AddRow(nails, "container", "{").has_value());
    REQUIRE(open.Set(nails, "slots", "3").has_value());
    CHECK_FALSE(open.AddRow(nails, "slots").has_value());
}

TEST_CASE("a copy is a step of its index: taken back it is gone from the game to the byte, brought again it is as it was left") {
    const DataGame project("documents-copy");
    Session session = project.Open();
    Documents& open = session.documents;
    // Saved once: the save lays an index out its own way.
    REQUIRE(Copied(session, "loot_tables", "crate", "barn") == "loot/barn.json");
    REQUIRE(Save(session).at("loot/barn.json").state == SaveState::Saved);
    const auto before = project.All();

    CHECK(Copied(session, "loot_tables", "crate", "inn") == kInn);
    CHECK(Tables(open) == Said{"kit", "crate", "barn", "inn"});
    CHECK_FALSE(open.CanUndo(kInn));
    // What the save registers is not said to be missing.
    CHECK(std::ranges::none_of(open.Check(), [](const Problem& one) { return one.path == kInn; }));
    REQUIRE(open.SetChance(kInn, kEntries + "[0]", 0.5).has_value());
    REQUIRE(open.Undo(kLoot));
    CHECK(Tables(open) == Said{"kit", "crate", "barn"});
    CHECK(open.Unkept().empty());
    CHECK(open.Changed().empty());
    CHECK_FALSE(open.Set(kInn, "pools[0].rolls", "[1, 1]").has_value());
    REQUIRE(open.Redo(kLoot));
    CHECK(ChancesIn(open, kInn)[0] == doctest::Approx(0.5));

    auto ended = Save(session);
    CHECK(ended.at(kInn).state == SaveState::Saved);
    CHECK(ended.at(kLoot).state == SaveState::Saved);
    CHECK(project.Has(kInn));
    CHECK(project.Text("asset_catalog.json").find("example.loot.inn") != std::string::npos);
    CHECK(open.Unkept().empty());

    REQUIRE(open.Undo(kLoot));
    CHECK(Save(session).at(kInn).why == Phrase{"save.removed", {}});
    CHECK(project.All() == before);
    // And in again, all of it.
    REQUIRE(open.Redo(kLoot));
    CHECK(open.Unkept() == Said{kInn, kLoot});
    CHECK(Save(session).at(kInn).state == SaveState::Saved);
    CHECK(project.Has(kInn));
    CHECK(project.Text("asset_catalog.json").find("example.loot.inn") != std::string::npos);
}

TEST_CASE("a copy has its own id and lines, and is refused where there is one") {
    const DataGame project("documents-copy-id");
    Session session = project.Open();
    CHECK(Copied(session, "items", "nails", "tape") == "items/tape/item.json");
    const std::string text = Need(session.documents.Find("items", "tape")).content->Text();
    CHECK(text.find("\"id\":\"tape\"") != std::string::npos);
    CHECK(text.find("\"line\":\"item.tape.name\"") != std::string::npos);
    const Entry nails = Need(session.documents.Find("items", "nails"));
    for (const std::string& id : Said{"tape", "nails", "", "Two", "a/b", "../x"}) {
        CAPTURE(id);
        CHECK_FALSE(session.documents.Copy(nails, id).has_value());
    }
    project.example.Write("items/left/item.json", "{}"); // no index names it
    CHECK_FALSE(session.documents.Copy(nails, "left").has_value());
    CHECK_FALSE(session.documents.Copy(Need(session.documents.Find("merchants", "smith")), "baker").has_value());
}

TEST_CASE("what does not go into the game goes on as a draft, also when it is opened again") {
    const DataGame project("documents-draft");
    {
        Session session = project.Open();
        Copied(session, "loot_tables", "crate", "inn");
        REQUIRE(session.documents.Set(kInn, kEntries + "[1].table", "\"gone\"").has_value());
        REQUIRE(session.documents.Set(kNailer, "rules.shot_damage", "20").has_value());
        const auto ended = Save(session);
        CHECK(ended.at(kInn).state == SaveState::Draft);
        CHECK(ended.at(kLoot).state == SaveState::Draft);
        CHECK(ended.at(kNailer).state == SaveState::Saved);
        CHECK(session.documents.Unkept().empty()); // kept, though not in the game
        CHECK_FALSE(project.Has(kInn));
    }
    Session session = project.Open();
    CHECK(session.documents.Unkept().empty());
    CHECK(Tables(session.documents) == Said{"kit", "crate", "inn"});
    REQUIRE(session.documents.Set(kInn, kEntries + "[1].table", "\"kit\"").has_value());
    const auto ended = Save(session);
    CHECK(ended.at(kInn).state == SaveState::Saved);
    CHECK(project.Text(kLoot).find("inn.json") != std::string::npos);
    CHECK_FALSE(project.HasDraft(kInn));
    CHECK_FALSE(project.HasDraft(kLoot));

    // One changed back to what the game has is no draft any more.
    REQUIRE(session.documents.Set(kKit, "pools[0].rolls", "[9, 1]").has_value());
    CHECK(Save(session).at(kKit).state == SaveState::Draft);
    REQUIRE(session.documents.Undo(kKit));
    CHECK(session.documents.Unkept() == Said{kKit});
    Save(session);
    CHECK_FALSE(project.HasDraft(kKit));
    CHECK(session.documents.Unkept().empty());
}

TEST_CASE("a new one that went into its index in part goes on from there, and what others did to the index stays") {
    const DataGame project("documents-part");
    Session session = project.Open();
    Copied(session, "loot_tables", "crate", "inn");
    Copied(session, "loot_tables", "crate", "barn");
    REQUIRE(session.documents.Set(kInn, "pools[0].rolls", "[9, 1]").has_value());
    project.example.Write("loot/theirs.json", R"({"version": 1, "id": "theirs", "pools": [{"rolls": [1, 1], "entries": [{"weight": 1, "item": "pack"}]}]})");
    project.example.Write(kLoot, R"({"version": 1, "tables": ["theirs.json", "kit.json", "crate.json"]})");
    auto ended = Save(session);
    CHECK(ended.at("loot/barn.json").state == SaveState::Saved);
    CHECK(ended.at(kInn).state == SaveState::Draft);
    CHECK(Tables(session.documents).size() == 5);
    CHECK(project.Text(kLoot).find("theirs.json") != std::string::npos);
    CHECK(project.Text(kLoot).find("inn.json") == std::string::npos);
    // Others take theirs out again, and the one that went in: neither comes back.
    project.example.Write(kLoot, R"({"version": 1, "tables": ["kit.json", "crate.json"]})");
    REQUIRE(session.documents.Set(kInn, "pools[0].rolls", "[1, 1]").has_value());
    ended = Save(session);
    CHECK(ended.at(kLoot).state == SaveState::Saved);
    CHECK(project.Text(kLoot).find("inn.json") != std::string::npos);
    CHECK(project.Text(kLoot).find("theirs.json") == std::string::npos);
    CHECK(project.Text(kLoot).find("barn.json") == std::string::npos);
}

TEST_CASE("another window's draft is not written over, and holds back nothing else") {
    const DataGame project("documents-others");
    Session one = project.Open();
    Session two = project.Open();
    REQUIRE(one.documents.Set(kKit, "pools[0].rolls", "[1, 2]").has_value());
    REQUIRE(one.documents.Set(kNailer, "rules.shot_damage", "20").has_value());
    REQUIRE(two.documents.Set(kKit, "pools[0].rolls", "[9, 1]").has_value());
    REQUIRE(two.documents.Set(kCrate, "pools[0].rolls", "[9, 1]").has_value());
    CHECK(Save(two).at(kKit).state == SaveState::Draft);
    const auto ended = Save(one);
    CHECK(ended.at(kKit).state == SaveState::ChangedOutside);
    CHECK(ended.at(kNailer).state == SaveState::Saved);
    CHECK(Need(project.Kept().Read(KeptKind::Draft, kKit))->text.find("[9, 1]") != std::string::npos);
    CHECK(one.documents.Unkept() == Said{kKit});
    // One that was not changed here goes on from the other's.
    CHECK(Need(one.documents.Find("loot_tables", "crate")).content->Text().find("[9,1]") != std::string::npos);

    // One that cannot be read is not written over either.
    WriteFile(project.Kept().PathOf(KeptKind::Draft, kSmith), "of a later editor");
    CHECK_FALSE(one.documents.Set(kSmith, "name", "\"x\"").has_value());
    CHECK(ReadFile(project.Kept().PathOf(KeptKind::Draft, kSmith)) == "of a later editor");
}

TEST_CASE("a place is one in what is shown: what others have changed since is read again first") {
    const DataGame project("documents-shown");
    Session session = project.Open();
    Documents& open = session.documents;
    const auto put = [&](const std::string& row) { project.example.Change(kCrate, "\"entries\": [", "\"entries\": [" + row); };
    put(R"({"weight": 10, "item": "pack"},)");
    CHECK(open.SetChance(kCrate, kEntries + "[1]", 0.5).error().code == ErrorCode::ChangedOutside);
    REQUIRE(ChancesIn(open, kCrate).size() == 5);
    REQUIRE(open.SetChance(kCrate, kEntries + "[1]", 0.5).has_value());
    CHECK(ChancesIn(open, kCrate)[1] == doctest::Approx(0.5));
    // Also of one that was changed here and is as it was.
    REQUIRE(open.Undo(kCrate));
    put(R"({"weight": 10, "nothing": true},)");
    CHECK(open.RemoveRow(kCrate, kEntries + "[1]").error().code == ErrorCode::ChangedOutside);
    CHECK(ChancesIn(open, kCrate).size() == 6);
    CHECK(open.Unkept().empty());
}

TEST_CASE("one taken back that others have changed since stays, however often it is saved, by another window too") {
    const DataGame project("documents-gone");
    Session session = project.Open();
    Copied(session, "loot_tables", "crate", "inn");
    REQUIRE(Save(session).at(kInn).state == SaveState::Saved);
    project.example.Change(kInn, "60", "61");
    REQUIRE(session.documents.Undo(kLoot));
    const auto stays = [&](Session& by) {
        CHECK(Save(by).at(kInn).state == SaveState::ChangedOutside);
        CHECK(project.Text(kInn).find("61") != std::string::npos);
        CHECK(project.Text(kLoot).find("inn.json") != std::string::npos);
    };
    stays(session);
    stays(session);
    Session other = project.Open();
    stays(other);
    // As it was when it was taken out it goes, by the other as well.
    project.example.Change(kInn, "61", "60");
    CHECK(Save(other).at(kInn).why == Phrase{"save.removed", {}});
    CHECK_FALSE(project.Has(kInn));
}

TEST_CASE("only the one that made a copy takes it back: what others do to the index does not") {
    const DataGame project("documents-taken");
    Session session = project.Open();
    Copied(session, "loot_tables", "crate", "inn");
    REQUIRE(Save(session).at(kInn).state == SaveState::Saved);
    project.example.Write(kLoot, R"({"version": 1, "tables": ["kit.json", "crate.json"]})");
    REQUIRE(session.documents.Set(kInn, "pools[0].rolls", "[1, 4]").has_value());
    CHECK(session.documents.Unkept() == Said{kInn});
    for (int again = 0; again < 2; ++again) {
        CHECK(Save(session).at(kInn).state == SaveState::Draft);
        CHECK(project.HasDraft(kInn));
    }

    // One others make under the name of one taken back is theirs.
    Copied(session, "loot_tables", "crate", "barn");
    REQUIRE(session.documents.Undo(kLoot));
    project.example.Write("loot/barn.json", R"({"version": 1, "id": "barn", "pools": [{"rolls": [7, 7], "entries": [{"weight": 1, "item": "pack"}]}]})");
    project.example.Write(kLoot, R"({"version": 1, "tables": ["kit.json", "crate.json", "barn.json"]})");
    Save(session);
    CHECK(Need(session.documents.Find("loot_tables", "barn")).content->Text().find("[7,7]") != std::string::npos);
    CHECK(session.documents.Unkept().empty());
}

TEST_CASE("what is changed while the game is asked is not taken for saved") {
    const DataGame project("documents-meanwhile");
    Session session = project.Open();
    Documents& open = session.documents;
    REQUIRE(open.Set(kNailer, "rules.shot_damage", "20").has_value());
    Copied(session, "loot_tables", "crate", "inn");
    Save(session, [&] {
        CHECK_FALSE(open.Save(&PlanSave, session.ask, {}).has_value());
        REQUIRE(open.Set(kNailer, "rules.shot_damage", "21").has_value());
        REQUIRE(open.Undo(kLoot));
        CHECK_FALSE(open.Copy(Need(open.Find("loot_tables", "kit")), "inn").has_value());
    });
    CHECK(project.Text(kNailer).find("20") != std::string::npos);
    CHECK(project.Has(kInn));
    CHECK(open.Unkept() == Said{kLoot, kNailer});
    Save(session);
    CHECK(project.Text(kNailer).find("21") != std::string::npos);
    CHECK_FALSE(project.Has(kInn));
}

TEST_CASE("a save whose drafts could not all be written is begun again, and a draft another save took along is in the file") {
    const DataGame project("documents-half");
    Session session = project.Open();
    Documents& open = session.documents;
    REQUIRE(open.Set(kCrate, "pools[0].rolls", "[1, 4]").has_value());
    REQUIRE(open.Set(kNailer, "rules.shot_damage", "20").has_value());
    const fs::path inTheWay = project.example.root / fs::path(project.Kept().PathOf(KeptKind::Draft, "weapons"));
    WriteFile(inTheWay, "a file where a folder is to be");
    CHECK_FALSE(open.Save(&PlanSave, session.ask, {}).has_value());
    REQUIRE(project.HasDraft(kCrate));
    fs::remove(inTheWay);
    REQUIRE(open.Set(kCrate, "pools[0].rolls", "[9, 1]").has_value());
    const auto ended = Save(session);
    CHECK(ended.at(kCrate).state == SaveState::Draft);
    CHECK(ended.at(kNailer).state == SaveState::Saved);

    // The one that made it wrong is put right by another window, whose save takes the draft along.
    REQUIRE(open.Set(kCrate, "pools[0].rolls", "[1, 4]").has_value());
    REQUIRE(open.Set(kCrate, kEntries + "[1].table", "\"inn\"").has_value());
    CHECK(Save(session).at(kCrate).state == SaveState::Draft);
    Session other = project.Open();
    Copied(other, "loot_tables", "kit", "inn");
    REQUIRE(Save(other).at(kCrate).state == SaveState::Saved);
    REQUIRE(open.Set(kCrate, "pools[0].rolls", "[1, 5]").has_value());
    CHECK(Save(session).at(kCrate).state == SaveState::Saved);
    CHECK(project.Text(kCrate).find("[1, 5]") != std::string::npos);
}

TEST_CASE("wherever a save stops the next one does the rest, in the same window and in another") {
    static std::size_t stop, all; // a plan has nothing of its own
    // copy: one is put in; otherwise it is taken out again.
    for (const bool copy : {true, false}) {
        for (const bool isSame : {true, false}) {
            for (stop = 0, all = 1; stop <= all; ++stop) {
                CAPTURE(copy);
                CAPTURE(isSame);
                CAPTURE(stop);
                const DataGame project("documents-stop");
                Session session = project.Open();
                Copied(session, "loot_tables", "crate", "inn");
                if (!copy) {
                    Save(session);
                    REQUIRE(session.documents.Undo(kLoot));
                }
                session.plan = [](const auto& open, const auto& workspace, const auto& requests, const auto& ask) {
                    SavePlan plan = PlanSave(open, workspace, requests, ask);
                    all = plan.writes.size();
                    plan.writes.insert(plan.writes.begin() + static_cast<std::ptrdiff_t>(stop), SavePlan::Write{"asset_catalog.json/none", "no folder"});
                    return plan;
                };
                REQUIRE(session.documents.Save(session.plan, session.ask, {}).has_value());
                while (session.Waiting()) session.Poll({});
                REQUIRE(all > 0);
                session.plan = &PlanSave;
                Session other = project.Open();
                for (const auto& [path, outcome] : Save(isSame ? session : other)) {
                    CAPTURE(path);
                    CHECK(outcome.state == SaveState::Saved);
                }
                CHECK(project.Has(kInn) == copy);
                CHECK((project.Text(kLoot).find("inn.json") != std::string::npos) == copy);
                CHECK((project.Text("asset_catalog.json").find("inn.json") != std::string::npos) == copy);
                CHECK_FALSE(project.HasDraft(kInn));
                CHECK_FALSE(project.HasDraft(kLoot));
                CHECK((isSame ? session : other).documents.Unkept().empty());
            }
        }
    }
}

TEST_CASE("one brought again while it goes out is a new one, whoever takes it out") {
    for (const bool isAnother : {false, true}) {
        CAPTURE(isAnother);
        const DataGame project("documents-again");
        Session session = project.Open();
        Copied(session, "loot_tables", "crate", "inn");
        Save(session);
        REQUIRE(session.documents.Undo(kLoot));
        if (isAnother) {
            // Without a build it stays a draft, which another window's save takes along.
            const auto ask = std::exchange(session.ask, [](const std::vector<Candidate>&) { return Result<CheckAnswer>(GYO::Engine::Base::Err(Error::Make(ErrorCode::NotBuilt, "no build"))); });
            CHECK(Save(session).at(kInn).state == SaveState::Draft);
            session.ask = ask;
            REQUIRE(session.documents.Redo(kLoot));
            Session other = project.Open();
            Save(other);
        } else {
            Save(session, [&] { REQUIRE(session.documents.Redo(kLoot)); });
            CHECK(session.documents.Unkept() == Said{kInn, kLoot});
        }
        REQUIRE_FALSE(project.Has(kInn));
        CHECK(Save(session).at(kInn).state == SaveState::Saved);
        CHECK(project.Has(kInn));
        CHECK(Tables(session.documents) == Said{"kit", "crate", "inn"});
        CHECK(project.Text("asset_catalog.json").find("inn.json") != std::string::npos);
    }
}

TEST_CASE("a draft that was only taken up goes as it came, and one that takes a copy out is one") {
    const DataGame project("documents-taken-up");
    const std::string crate = project.Text(kCrate);
    Session one = project.Open();
    Session two = project.Open();
    REQUIRE(two.documents.Set(kCrate, "pools[0].rolls", "[9, 1]").has_value());
    Save(two);
    REQUIRE(one.documents.Set(kNailer, "rules.shot_damage", "20").has_value());
    Save(one);
    CHECK(one.documents.Drafted() == Said{kCrate});
    REQUIRE(two.documents.Undo(kCrate));
    Save(two);
    REQUIRE(one.documents.Set(kNailer, "rules.shot_damage", "21").has_value());
    Save(one);
    CHECK(project.Text(kCrate) == crate);
    CHECK(one.documents.Drafted().empty());

    // The window goes before the game has answered.
    Copied(two, "loot_tables", "crate", "inn");
    Save(two);
    REQUIRE(two.documents.Undo(kLoot));
    REQUIRE(two.documents.Save(two.plan, [](const std::vector<Candidate>&) { return Result<CheckAnswer>(GYO::Engine::Base::Err(Error::Make(ErrorCode::NotBuilt, "no build"))); }, {}).has_value());
    while (two.Waiting()) two.Poll({});
    Session again = project.Open();
    CHECK(Tables(again.documents) == Said{"kit", "crate"});
    Save(again);
    CHECK_FALSE(project.Has(kInn));
}

TEST_CASE("what others changed is seen after a save, and what was changed here of one they took out is not lost") {
    const DataGame project("documents-seen");
    Session session = project.Open();
    REQUIRE(session.documents.Set(kKit, "pools[0].rolls", "[1, 2]").has_value());
    REQUIRE(session.documents.Undo(kKit));
    REQUIRE(session.documents.Set(kCrate, "pools[0].rolls", "[1, 4]").has_value());
    project.example.Change(kKit, "[5, 50]", "[5, 51]");
    project.example.Write(kLoot, R"({"version": 1, "tables": ["kit.json"]})");
    CHECK(session.documents.Unkept() == Said{kCrate});
    CHECK(Save(session).at(kCrate).state == SaveState::Draft);
    CHECK(project.HasDraft(kCrate));
    CHECK(Need(session.documents.Find("loot_tables", "kit")).content->Text().find("[5,51]") != std::string::npos);
    CHECK(Tables(session.documents) == Said{"kit"});
}

TEST_CASE("taken back before it went into the game, its draft is set aside and not taken for the next of that name") {
    const DataGame project("documents-aside");
    Session session = project.Open();
    Copied(session, "loot_tables", "crate", "inn");
    REQUIRE(session.documents.Set(kInn, "pools[0].rolls", "[9, 1]").has_value());
    REQUIRE(Save(session).at(kInn).state == SaveState::Draft);
    REQUIRE(session.documents.Undo(kLoot));
    Save(session);
    CHECK_FALSE(project.HasDraft(kInn));
    CHECK_FALSE(project.HasDraft(kLoot));
    CHECK(project.Kept().AllOf(KeptKind::SetAside, kInn).size() == 1);
    // Without a save between them it is the same.
    Copied(session, "loot_tables", "crate", "inn");
    REQUIRE(session.documents.Set(kInn, "pools[0].rolls", "[9, 1]").has_value());
    REQUIRE(Save(session).at(kInn).state == SaveState::Draft);
    REQUIRE(session.documents.Undo(kLoot));
    CHECK(Copied(session, "loot_tables", "kit", "inn") == kInn);
    CHECK(session.documents.Unkept() == Said{kInn, kLoot});
    CHECK(Save(session).at(kInn).state == SaveState::Saved);
    CHECK(project.Kept().AllOf(KeptKind::SetAside, kInn).size() == 2);
    CHECK(project.Text(kInn).find("nailer") != std::string::npos);
}

TEST_CASE("the command line does what the window does, and says how it ended") {
    const DataGame project("documents-commands");
    std::string said;
    // With no build of the game what is changed stays a draft.
    const auto run = [&](std::vector<std::string> words, const PendingSave::Plan plan = &PlanSave) {
        words.insert(words.begin() + 1, Utf8(project.example.root));
        std::ostringstream out;
        const int status = RunCommand(words, Utf8(project.example.root / "user"), plan, out, out);
        said = out.str();
        return status;
    };
    // The game takes all of it.
    const PendingSave::Plan taken = [](const auto& open, const auto& workspace, const auto& requests, const auto&) {
        return PlanSave(open, workspace, requests, [](const std::vector<Candidate>& asked) {
            CheckAnswer answer;
            for (const Candidate& one : asked) answer.checked.push_back(one.path);
            return Result<CheckAnswer>(answer);
        });
    };
    CHECK(run({"data.list", "loot_tables"}) == 0);
    CHECK(said == "kit loot/kit.json\ncrate loot/crate.json\n");
    CHECK(run({"data.list", "weapons"}) == 0);
    CHECK(said.find("nailer/weapon.json weapons/nailer/weapon.json\n") != std::string::npos);
    CHECK(run({"data.copy", "loot_tables", "crate", "inn"}, taken) == 0);
    CHECK(said.find("copied to loot/inn.json\n") == 0);
    CHECK(run({"data.set_chance", "loot_tables", "inn", kEntries + "[2]", "0.24", "--payer", "3"}, taken) == 0);
    CHECK(run({"data.chances", "loot_tables", "inn", kEntries}) == 0);
    CHECK(said == "0 0.6\n1 0.15\n2 0.24\n3 0.01\n");
    CHECK(run({"data.add_row", "loot_tables", "inn", kEntries, "--value", R"({"item": "pack"})", "--chance", "0.5"}, taken) == 0);
    CHECK(said.find("added loot/inn.json pools[0].entries[4]\n") == 0);
    CHECK(run({"data.remove_row", "loot_tables", "inn", kEntries + "[4]"}, taken) == 0);
    CHECK(run({"data.set", "weapons", "nailer/weapon.json", "rules.shot_damage", "24"}, taken) == 0);
    CHECK(project.Text(kNailer).find("24") != std::string::npos);
    CHECK(run({"data.get", "weapons", "nailer/weapon.json"}) == 0);
    CHECK(said.find("\"shot_damage\":24") != std::string::npos);

    CHECK(run({"data.set", "loot_tables", "inn", kEntries + "[1].table", "\"gone\""}, taken) == 5);
    // A draft that was there before is not the next command's to fail for.
    CHECK(run({"data.set", "weapons", "nailer/weapon.json", "rules.shot_damage", "25"}, taken) == 0);
    CHECK(said.find("loot/inn.json is the draft") == 0);
    CHECK(said.find("error loot/inn.json pools[0].entries[1].table: ") != std::string::npos);
    // What it says already is still not in the game; a save is about everything.
    CHECK(run({"data.set", "loot_tables", "inn", kEntries + "[1].table", "\"gone\""}, taken) == 5);
    CHECK(run({"data.save"}, taken) == 5);
    CHECK(run({"data.check"}) == 5);
    CHECK(run({"data.set", "loot_tables", "gone", "id", "1"}) == 4);
    CHECK(run({"data.set", "loot_tables", "inn"}) == 2);
    CHECK(run({"data.fly"}) == 2);
    CHECK(run({"data.list", "ships"}) == 4);
    std::ostringstream out;
    CHECK(RunCommand(Said{"data.list", Utf8(project.example.root / "nowhere"), "items"}, "user", &PlanSave, out, out) == 3);
    CHECK(CommandsHelp().find("gyo_editor data.set <game folder> <kind> <record> <field> <value>") != std::string::npos);
}
