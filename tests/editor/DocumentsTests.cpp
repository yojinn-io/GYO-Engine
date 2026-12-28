// The game's data open for changing: the steps back of each file, chances, copies, saving, and the operations the
// command line and the window share (K-13, K-15).
#include "editor/data/Batch.hpp"
#include "editor/data/Operations.hpp"
#include "editor/data/SaveAll.hpp"

#include "RecordsExample.hpp"
#include "TestSupport.hpp"

#include <algorithm>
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

std::map<std::string, SaveOutcome> Save(Session& session) {
    REQUIRE(Need(Operations().CallText(session, op::kSave, "{}")).has_value());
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

TEST_CASE("a draft that was only taken up goes when its own window takes it back") {
    const DataGame project("documents-taken-up");
    Session one = project.Open();
    Session two = project.Open();
    const auto unbuilt = [](const auto&) { return Result<CheckAnswer>(GYO::Engine::Base::Err(Error::Make(ErrorCode::NotBuilt, "no build"))); };
    const auto ask = std::exchange(one.ask, unbuilt);
    two.ask = unbuilt;
    REQUIRE(two.documents.Set(kCrate, "pools[0].rolls", "[1, 4]").has_value());
    Save(two);
    REQUIRE(one.documents.Set(kNailer, "rules.shot_damage", "20").has_value());
    Save(one);
    CHECK(one.documents.Drafted() == Said{kCrate, kNailer});
    REQUIRE(two.documents.Undo(kCrate));
    Save(two);
    one.ask = ask;
    CHECK(Save(one).at(kNailer).state == SaveState::Saved);
    CHECK(project.Text(kCrate).find("[1, 4]") == std::string::npos);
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

TEST_CASE("a save whose drafts could not all be written is begun again") {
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

}

// What is done to one record, a word each, and what there is of it then.
class Story final {
public:
    explicit Story(const std::string& path) : path_(path), project_("documents-story"), session_(project_.Open()), before_(project_.All()) {}

    // A word with ! is refused.
    void Do(const std::string& words) {
        std::istringstream all(words);
        for (std::string word; all >> word;) {
            CAPTURE(word);
            const bool isRefused = word.ends_with('!');
            if (isRefused) word.pop_back();
            CHECK(Does(word) != isRefused);
        }
    }

    // Its rolls in the game's file, with L where the index has it and R where a catalog has; its rolls here; whether it
    // is a draft or kept nowhere, or was set aside; how the last save ended for it, or for its index.
    [[nodiscard]] std::string Seen() const {
        const std::string name = path_.substr(5);
        std::string seen = project_.Has(path_) ? Rolls(project_.Text(path_)) : "-";
        seen += project_.Text(kLoot).find(name) != std::string::npos ? "L" : "";
        seen += project_.Text("asset_catalog.json").find(name) != std::string::npos ? "R" : "";
        const auto here = session_.documents.Find("loot_tables", name.substr(0, name.find('.')));
        seen += " here " + (here ? Rolls(here->content->Text()) : "-");
        if (project_.HasDraft(path_) || (path_ == kInn && project_.HasDraft(kLoot))) seen += " draft";
        if (!session_.documents.Unkept().empty()) seen += " unkept";
        if (!project_.Kept().AllOf(KeptKind::SetAside, path_).empty()) seen += " aside";
        if (!session_.saved) return seen;
        for (const std::string& of : Said{path_, kLoot}) {
            const auto ended = session_.saved->find(of);
            if (ended == session_.saved->end()) continue;
            if (!ended->second) return seen + " unwritten";
            if (ended->second->state == SaveState::Saved) continue;
            return seen + (ended->second->state == SaveState::Draft ? " waits" : " outside");
        }
        return seen;
    }

private:
    static std::string Rolls(const std::string& text) {
        const std::size_t from = text.find('[', text.find("\"rolls\"")) + 1;
        std::string rolls = text.substr(from, text.find(']', from) - from);
        std::erase(rolls, ' ');
        return rolls;
    }
    bool Begin(const PendingSave::Plan plan, const PendingSave::Ask& ask) {
        session_.saved.reset();
        return session_.documents.Save(plan, ask, {}).has_value();
    }
    bool End() {
        while (session_.Waiting()) session_.Poll({});
        return true;
    }
    void Outside(const std::string& rolls) {
        project_.example.Write(path_, R"({"version": 1, "id": ")" + path_.substr(5, path_.size() - 10) + R"(", "pools": [{"rolls": [)" + rolls +
                                          R"(], "entries": [{"weight": 1, "item": "pack"}]}]})");
    }
    void Restore(const std::string& path) { project_.example.Write(path, before_.at(Utf8(project_.example.root / "content" / path))); }
    bool Does(const std::string& word) {
        Documents& open = session_.documents;
        const std::string& steps = path_ == kInn ? kLoot : path_; // whose undo it is
        if (word == "copy") return open.Copy(Need(open.Find("loot_tables", "crate")), "inn").has_value();
        if (word == "own") { // with a thing nobody else has
            project_.example.Write("items/tape/item.json", project_.Text("items/nails/item.json"));
            project_.example.Change("items/tape/item.json", "\"nails\"", "\"tape\"");
            project_.example.Change("items/tape/item.json", "item.nails.name", "item.tape.name");
            project_.example.Change("items/items.json", "\"nails/item.json\"", "\"nails/item.json\", \"tape/item.json\"");
            session_ = project_.Open();
            return Does("copy") && open.Set(kInn, kEntries + "[0].item", "\"tape\"").has_value();
        }
        if (word.starts_with("set")) return open.Set(path_, "pools[0].rolls", "[1, " + word.substr(3) + "]").has_value();
        if (word == "undo") return open.Undo(steps);
        if (word == "redo") return open.Redo(steps);
        if (word == "begin") return Begin(&PlanSave, session_.ask);
        if (word == "end") return End();
        if (word == "save") return Begin(&PlanSave, session_.ask) && End();
        if (word == "unbuilt") {
            return Begin(&PlanSave, [](const auto&) { return Result<CheckAnswer>(GYO::Engine::Base::Err(Error::Make(ErrorCode::NotBuilt, "no build"))); }) && End();
        }
        if (word.starts_with("stop")) { // after so many files
            static std::size_t stop;    // a plan has nothing of its own
            stop = static_cast<std::size_t>(word.back() - '0');
            return Begin([](const auto& project, const auto& workspace, const auto& requests, const auto& ask) {
                SavePlan plan = PlanSave(project, workspace, requests, ask);
                REQUIRE(plan.writes.size() >= stop);
                plan.writes.insert(plan.writes.begin() + static_cast<std::ptrdiff_t>(stop), SavePlan::Write{"asset_catalog.json/none", "no folder"});
                return plan;
            }, session_.ask) && End();
        }
        if (word == "reopen") return session_ = project_.Open(), true;
        // Others:
        if (word == "other") { // another window saves
            Session other = project_.Open();
            return !Save(other).empty();
        }
        if (word == "outside") return Outside("7, 7"), true;
        if (word == "spoil") return Outside("9, 1"), true;
        if (word == "lose") return Restore("items/items.json"), true;
        if (word == "list") return project_.example.Write(kLoot, R"({"version": 1, "tables": ["kit.json", "crate.json", "inn.json"]})"), true;
        if (word == "unlist") return Restore(kLoot), true;
        if (word == "git") return fs::remove(project_.example.root / "content" / path_), Restore(kLoot), Restore("asset_catalog.json"), true;
        FAIL("no such word: " << word);
        return false;
    }

    std::string path_;
    DataGame project_;
    Session session_;
    std::map<std::string, std::string> before_;
};

// Every state a record can be in, with everything that can happen to it. What cannot happen: a step back of one that has
// none, a change of one that is not shown, and a save that stops with nothing to write.
TEST_CASE("a record is where it should be, whatever happens to it in which order") {
    struct Cell final {
        std::string path;
        std::string words;
        std::string seen;
    };
    const std::vector<Cell> cells{
        // Only in the game's file.
        {kCrate, "undo! redo! save", "1,3LR here 1,3"},
        {kCrate, "outside set5! set5", "7,7LR here 1,5 unkept"},
        {kCrate, "outside save", "7,7LR here 7,7"},
        {kCrate, "outside reopen", "7,7LR here 7,7"},
        // Changed.
        {kCrate, "set5", "1,3LR here 1,5 unkept"},
        {kCrate, "set5 set6 undo", "1,3LR here 1,5 unkept"},
        {kCrate, "set5 undo", "1,3LR here 1,3"},
        {kCrate, "set5 undo redo", "1,3LR here 1,5 unkept"},
        {kCrate, "set5 save", "1,5LR here 1,5"},
        {kCrate, "set5 save undo save", "1,3LR here 1,3"},
        {kCrate, "set5 begin begin! set6 end", "1,5LR here 1,6 unkept"},
        {kCrate, "set0 save undo save", "1,3LR here 1,3"},
        {kCrate, "set5 unbuilt other set6 save", "1,6LR here 1,6"},
        {kCrate, "set5 undo outside save", "7,7LR here 7,7"},
        {kCrate, "set5 unbuilt", "1,3LR here 1,5 draft waits"},
        {kCrate, "set5 stop0 save", "1,5LR here 1,5"},
        {kCrate, "set5 stop1 save", "1,5LR here 1,5"},
        {kCrate, "set5 stop0 reopen save", "1,5LR here 1,5"},
        {kCrate, "set5 stop1 reopen save", "1,5LR here 1,5"},
        {kCrate, "set5 outside save", "7,7LR here 1,5 draft outside"},
        {kCrate, "set5 outside save save", "7,7LR here 1,5 draft outside"},
        {kCrate, "set5 outside save reopen save", "7,7LR here 1,5 draft outside"},
        {kCrate, "set5 outside save undo save", "7,7LR here 7,7"},
        {kCrate, "set5 reopen", "1,3LR here 1,3"},
        {kCrate, "set5 unbuilt reopen", "1,3LR here 1,5 draft"},
        {kCrate, "set5 begin reopen save", "1,5LR here 1,5"},
        // New.
        {kInn, "copy", "- here 1,3 unkept"},
        {kInn, "copy copy!", "- here 1,3 unkept"},
        {kInn, "copy set5", "- here 1,5 unkept"},
        {kInn, "copy undo", "- here -"},
        {kInn, "copy set5 undo redo", "- here 1,5 unkept"},
        {kInn, "copy undo copy save", "1,3LR here 1,3"},
        {kInn, "copy save", "1,3LR here 1,3"},
        {kInn, "copy begin set5 end", "1,3LR here 1,5 unkept"},
        {kInn, "copy begin undo copy! end", "1,3LR here - unkept"},
        {kInn, "copy begin undo end save", "- here -"},
        {kInn, "copy set0 save", "- here 1,0 draft waits"},
        {kInn, "copy set0 save reopen set5 save", "1,5LR here 1,5"},
        {kInn, "copy unbuilt undo save", "- here - aside"},
        {kInn, "copy set0 save undo copy", "- here 1,3 draft unkept waits"},
        {kInn, "copy set0 save undo copy save", "1,3LR here 1,3 aside"},
        {kInn, "copy unbuilt undo save copy save", "1,3LR here 1,3 aside"},
        {kInn, "copy unbuilt reopen", "- here 1,3 draft"},
        {kInn, "copy unbuilt reopen undo! save", "1,3LR here 1,3"},
        {kInn, "copy begin reopen save", "1,3LR here 1,3"},
        {kInn, "copy unbuilt undo other save", "- here -"},
        {kInn, "copy undo outside list save", "7,7L here 7,7"},
        {kInn, "copy outside list save", "7,7L here 1,3 draft outside"},
        {kInn, "copy outside list save undo save", "7,7L here 7,7 aside"},
        // Its save stopped: the file is there, then the catalog has it; the index has not.
        {kInn, "copy stop0 save", "1,3LR here 1,3"},
        {kInn, "copy stop1 save", "1,3LR here 1,3"},
        {kInn, "copy stop2 save", "1,3LR here 1,3"},
        {kInn, "copy stop3 save", "1,3LR here 1,3"},
        {kInn, "copy stop1 reopen save", "1,3LR here 1,3"},
        {kInn, "copy stop2 reopen save", "1,3LR here 1,3"},
        {kInn, "copy stop3 reopen save", "1,3LR here 1,3"},
        {kInn, "copy stop1 set5 save", "1,5LR here 1,5"},
        {kInn, "copy stop1 undo save", "- here - aside"},
        {kInn, "copy stop2 undo save", "- here - aside"},
        {kInn, "copy stop3 undo save", "- here - aside"},
        {kInn, "copy stop1 undo redo save", "1,3LR here 1,3"},
        {kInn, "copy stop2 undo save redo save", "1,3LR here 1,3 aside"},
        {kInn, "copy stop1 outside save", "7,7LR here 7,7"},
        {kInn, "copy stop1 set5 outside save", "7,7 here 1,5 draft outside"},
        {kInn, "copy stop1 outside undo save", "7,7 here - draft aside outside"},
        {kInn, "copy stop1 spoil save", "9,1 here 9,1 draft waits"},
        {kInn, "copy stop1 spoil reopen save", "9,1 here 1,3 draft outside"},
        {kInn, "own stop1 lose save", "1,3 here 1,3 draft waits"},
        {kInn, "own stop1 lose reopen save", "1,3 here 1,3 draft waits"},
        {kInn, "copy stop1 git save", "1,3LR here 1,3"},
        // Saved.
        {kInn, "copy save set5", "1,3LR here 1,5 unkept"},
        {kInn, "copy save set5 save", "1,5LR here 1,5"},
        {kInn, "copy save copy!", "1,3LR here 1,3"},
        {kInn, "copy save outside save", "7,7LR here 7,7"},
        {kInn, "copy save set5 outside save", "7,7LR here 1,5 draft outside"},
        {kInn, "copy save reopen undo!", "1,3LR here 1,3"},
        // Taken back, and still in the game.
        {kInn, "copy save undo", "1,3LR here - unkept"},
        {kInn, "copy save undo copy!", "1,3LR here - unkept"},
        {kInn, "copy save undo redo", "1,3LR here 1,3"},
        {kInn, "copy save set5 undo save", "- here -"},
        {kInn, "copy save undo save", "- here -"},
        {kInn, "copy save undo save redo", "- here 1,3 unkept"},
        {kInn, "copy save undo save redo save", "1,3LR here 1,3"},
        {kInn, "copy save undo save copy save", "1,3LR here 1,3"},
        {kInn, "copy save undo begin redo end", "- here 1,3 unkept"},
        {kInn, "copy save undo begin redo end save", "1,3LR here 1,3"},
        {kInn, "copy save undo unbuilt redo save", "1,3LR here 1,3"},
        {kInn, "copy save undo unbuilt redo other save", "1,3LR here 1,3"},
        {kInn, "copy save undo unbuilt reopen save", "- here -"},
        {kInn, "copy save undo begin reopen", "1,3LR here - draft"},
        {kInn, "copy save undo begin reopen save", "- here -"},
        {kInn, "copy save undo reopen", "1,3LR here 1,3"},
        {kInn, "copy save undo outside save", "7,7LR here - draft outside"},
        {kInn, "copy save undo outside save save", "7,7LR here - draft outside"},
        {kInn, "copy save undo outside save reopen save", "7,7LR here - draft outside"},
        {kInn, "copy save undo outside save redo save", "7,7LR here 7,7"},
        // Its going stopped: out of the index, then of the catalog.
        {kInn, "copy save undo stop0 save", "- here -"},
        {kInn, "copy save undo stop1 save", "- here -"},
        {kInn, "copy save undo stop2 save", "- here -"},
        {kInn, "copy save undo stop3 save", "- here -"},
        {kInn, "copy save undo stop1 reopen save", "- here -"},
        {kInn, "copy save undo stop2 reopen save", "- here -"},
        {kInn, "copy save undo stop3 reopen save", "- here -"},
        {kInn, "copy save undo stop1 redo save", "1,3LR here 1,3"},
        {kInn, "copy save undo stop2 redo save", "1,3LR here 1,3"},
        {kInn, "copy save undo stop3 redo save", "1,3LR here 1,3"},
        {kInn, "copy save undo stop1 outside save", "7,7R here - draft outside"},
        {kInn, "copy save undo stop2 outside save", "7,7 here - draft outside"},
        // Others took it out.
        {kInn, "copy save git save", "- here -"},
        {kInn, "copy save git save copy", "- here 1,3 unkept"},
        {kInn, "copy save git save copy save", "1,3LR here 1,3"},
        {kInn, "copy save git save copy save undo save", "- here -"},
        {kInn, "copy save git copy!", "- here 1,3"},
        {kInn, "copy save undo git copy save", "1,3LR here 1,3"},
        {kInn, "copy save git undo save", "- here -"},
        {kInn, "copy save git reopen save", "- here -"},
        {kInn, "copy save set5 git save", "- here - draft outside"},
        {kInn, "copy save unlist save", "1,3R here -"},
        {kInn, "copy save set5 unlist save save", "1,3R here - draft waits"},
        {kInn, "copy save unlist save undo save", "1,3R here -"},
    };
    for (const Cell& cell : cells) {
        CAPTURE(cell.words);
        Story story(cell.path);
        story.Do(cell.words);
        CHECK(story.Seen() == cell.seen);
    }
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
