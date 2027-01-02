// The game's data open for changing: the steps back of each file, chances, copies, saving, and the operations the
// command line and the window share (K-13, K-15).
#include "editor/data/Batch.hpp"
#include "editor/data/Operations.hpp"
#include "editor/data/SaveAll.hpp"

#include "RecordsExample.hpp"
#include "SoundsExample.hpp"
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
    [[nodiscard]] Workspace Kept() const { return {Utf8(example.root / "user"), "example", Utf8(example.root), Utf8(example.root / "content")}; }
    [[nodiscard]] std::string Text(const std::string& path) const { return ReadFile(example.root / "content" / path); }
    [[nodiscard]] bool Has(const std::string& path) const { return fs::exists(example.root / "content" / path); }
    [[nodiscard]] bool HasDraft(const std::string& path) const { return Need(Kept().Read(KeptKind::Draft, path)).has_value(); }
    // A save with that plan; not while one goes on.
    [[nodiscard]] bool Begin(Session& session, const PendingSave::Plan plan, const PendingSave::Ask& ask) const {
        if (session.save->Going()) return false;
        session.save.emplace(std::make_shared<const Project>(Need(OpenProject(Utf8(example.root)))), Kept(), plan);
        Savable* const part = &session.documents;
        return session.save->Begin({&part, 1}, ask, {}).has_value();
    }
    // Every file of the content and what it says; the editor's own beside it are not the game's.
    [[nodiscard]] std::map<std::string, std::string> All() const {
        std::map<std::string, std::string> all;
        for (const auto& one : fs::recursive_directory_iterator(example.root / "content")) {
            const std::string path = Utf8(one.path().lexically_relative(example.root / "content"));
            if (one.is_regular_file() && !path.starts_with("_editor/")) all.emplace(path, ReadFile(one.path()));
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
    CHECK(open.CanRedo(kNailer));
    CHECK(open.Redo(kNailer));
    CHECK_FALSE(open.CanRedo(kNailer));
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
    CHECK_FALSE(open.Set(kSmith, "greeting.more", "1").has_value());
    CHECK_FALSE(open.Set(kSmith, "greeting.text.more", "1").has_value());
    CHECK(open.Set(kCrate, kEntries + "[3].item", "\"nails\"").has_value());
    CHECK(open.Set("items/nails/item.json", "stack", "null").has_value());
}

TEST_CASE("what is typed is one step back however often it changed, and none when it is given up") {
    const DataGame project("documents-drag");
    Session session = project.Open();
    Documents& open = session.documents;
    const auto crate = [&] { return Need(open.Find("loot_tables", "crate")).content->Text(); };
    const std::string before = crate();
    CHECK_FALSE(open.BeginDrag("loot/gone.json").has_value());
    CHECK_FALSE(open.IsDragged());
    REQUIRE(open.BeginDrag(kCrate).has_value());
    REQUIRE(open.Set(kCrate, "pools[0].rolls", "[1, 4]").has_value());
    CHECK(open.Unkept() == Said{kCrate});
    REQUIRE(open.Set(kCrate, "pools[0].rolls", "[1, 40]").has_value());
    open.EndDrag();
    CHECK_FALSE(open.IsDragged());
    const std::string after = crate();
    CHECK(open.Undo(kCrate));
    CHECK(crate() == before);
    CHECK_FALSE(open.CanUndo(kCrate));
    CHECK(open.Redo(kCrate));
    CHECK(crate() == after);
    REQUIRE(open.BeginDrag(kCrate).has_value());
    REQUIRE(open.Set(kCrate, "pools[0].rolls", "[1, 5]").has_value());
    open.CancelDrag();
    CHECK(crate() == after);
    CHECK(open.OnDisk().EntryAt(kCrate)->content->Text() == before);
    open.CancelDrag(); // of nothing
    open.EndDrag();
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
    CHECK_FALSE(open.AddRow(kCrate, kEntries, "5").has_value()); // it could have no weight
    REQUIRE(open.AddRow(kCrate, kEntries, R"({"item": "pack"})", 0.07).has_value());
    REQUIRE(open.SetChance(kCrate, kEntries + "[4]", 0.013).has_value());
    REQUIRE(open.Undo(kCrate));
    REQUIRE(open.RemoveRow(kCrate, kEntries + "[4]").has_value());
    CHECK(Need(open.Find("loot_tables", "crate")).content->Text() == before);
    REQUIRE(open.RemoveRow(kCrate, kEntries + "[0]").has_value());
    CheckNear(ChancesIn(open, kCrate), {0.375, 0.125, 0.5});

    // One alone has all of it; the last of them goes as any row does.
    CheckNear(ChancesIn(open, kKit), {1.0});
    REQUIRE(open.RemoveRow(kKit, kEntries + "[0]").has_value());
    CHECK(ChancesIn(open, kKit).empty());
    CHECK_FALSE(open.AddRow(kKit, kEntries, R"({"item": "pack"})", 0.5).has_value()); // alone, it has all
    REQUIRE(open.AddRow(kKit, kEntries, R"({"item": "pack"})", 1.0).has_value());
    CheckNear(ChancesIn(open, kKit), {1.0});
    REQUIRE(open.RemoveRow(kKit, kEntries + "[0]").has_value());
    CHECK(open.AddRow(kKit, kEntries).has_value());
    CheckNear(ChancesIn(open, kKit), {1.0});

    CHECK_FALSE(open.SetChance(kKit, kEntries + "[0]", 0.5).has_value()); // alone
    CHECK_FALSE(open.SetChance(kCrate, kEntries + "[0]", 0.5, 0).has_value());
    for (const std::string& row : Said{"[3]", "[9]"}) { // it has three
        CHECK_FALSE(open.SetChance(kCrate, kEntries + row, 0.5).has_value());
        CHECK_FALSE(open.RemoveRow(kCrate, kEntries + row).has_value());
    }
    CHECK_FALSE(open.SetChance(kCrate, kEntries + "[0]", 0.5, 9).has_value());
    CHECK_FALSE(open.SetChance(kSmith, "offers[0]", 0.5).has_value());
    CHECK_FALSE(open.ChancesOf("loot/gone.json", kEntries).has_value());
    CHECK_FALSE(open.ChancesOf(kCrate, "nothing").has_value());
    CHECK_FALSE(open.AddRow(kSmith, "offers", {}, 0.5).has_value());
    for (const std::string& row : Said{"[]", "[99999999999999999999]", "[1", "[-1]", "[1].", ""}) CHECK_FALSE(open.SetChance(kCrate, kEntries + row, 0.5).has_value());
    CHECK_FALSE(open.RemoveRow(kCrate, "pools").has_value());
    for (const std::string& none : Said{"null", "0"}) {
        REQUIRE(open.Set(kCrate, kEntries + "[0].weight", none).has_value());
        CHECK_FALSE(open.SetChance(kCrate, kEntries + "[1]", 0.5).has_value());
        CHECK_FALSE(open.ChancesOf(kCrate, kEntries).has_value());
    }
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
    REQUIRE(open.AddRow(nails, "container").has_value());
    CHECK(Need(open.Find("items", "nails")).content->Text().find(R"({"name":"two","kind":"pack"},{"name":"slot_2","kind":"pack"}])") != std::string::npos);
    CHECK(open.Undo(nails));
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
    CHECK(open.Drafted().empty());

    REQUIRE(open.Undo(kLoot));
    CHECK(Save(session).at(kInn).why == Phrase{"save.removed", {}});
    CHECK(project.All() == before);
}

TEST_CASE("one that is removed goes with the next save, file and registration; until then and after it Undo brings it back as it was") {
    const DataGame project("documents-remove");
    const auto before = [&] {
        Session session = project.Open();
        REQUIRE(Copied(session, "loot_tables", "crate", "barn") == "loot/barn.json");
        REQUIRE(Save(session).at("loot/barn.json").state == SaveState::Saved);
        REQUIRE(Copied(session, "loot_tables", "crate", "inn") == kInn);
        REQUIRE(Save(session).at(kInn).state == SaveState::Saved);
        return project.All();
    }();
    // The editor was closed since: no step leads back to where they were not.
    Session session = project.Open();
    Documents& open = session.documents;
    REQUIRE(open.Set("loot/barn.json", kEntries + "[0].weight", "7").has_value());
    const std::string mine = Need(open.Find("loot_tables", "barn")).content->Text();
    REQUIRE(open.Remove(Need(open.Find("loot_tables", "barn"))).has_value());
    CHECK(Tables(open) == Said{"kit", "crate", "inn"}); // not the last of them
    CHECK(open.Unkept() == Said{kLoot});
    CHECK(project.All() == before);
    REQUIRE(open.Undo(kLoot));
    CHECK(Tables(open) == Said{"kit", "crate", "barn", "inn"});
    CHECK(Need(open.Find("loot_tables", "barn")).content->Text() == mine);
    REQUIRE(open.Redo(kLoot));

    auto ended = Save(session);
    CHECK(ended.at("loot/barn.json").why == Phrase{"save.removed", {}});
    CHECK(ended.at(kLoot).state == SaveState::Saved);
    CHECK_FALSE(project.Has("loot/barn.json"));
    CHECK(project.Has(kInn));
    CHECK(project.Text("asset_catalog.json").find("example.loot.barn") == std::string::npos);
    CHECK(project.Text("asset_catalog.json").find("example.loot.inn") != std::string::npos);
    CHECK(open.Unkept().empty());
    CHECK(open.Drafted().empty());

    REQUIRE(open.Undo(kLoot));
    CHECK(Save(session).at("loot/barn.json").state == SaveState::Saved);
    CHECK(Need(project.Open().documents.Find("loot_tables", "barn")).content->Text() == mine);
    CHECK(project.Text("asset_catalog.json").find("example.loot.barn") != std::string::npos);
}

TEST_CASE("each step of an index has the record it is about as it was then, also where another has had its id since") {
    const DataGame project("documents-remove-again");
    Session session = project.Open();
    Documents& open = session.documents;
    const auto text = [&] { return Need(open.Find("loot_tables", "inn")).content->Text(); };
    for (const bool isSaved : {false, true}) {
        CAPTURE(isSaved);
        REQUIRE(Copied(session, "loot_tables", "crate", "inn") == kInn);
        REQUIRE(open.Set(kInn, kEntries + "[0].weight", "7").has_value());
        const std::string first = text();
        if (isSaved) REQUIRE(Save(session).at(kInn).state == SaveState::Saved);
        REQUIRE(open.Remove(Need(open.Find("loot_tables", "inn"))).has_value());
        if (isSaved) REQUIRE(Save(session).at(kInn).state == SaveState::Saved);
        REQUIRE(Copied(session, "loot_tables", "kit", "inn") == kInn);
        const std::string second = text();
        if (isSaved) REQUIRE(Save(session).at(kInn).state == SaveState::Saved);
        REQUIRE(open.Undo(kLoot));
        CHECK_FALSE(open.Find("loot_tables", "inn").has_value());
        REQUIRE(open.Undo(kLoot));
        CHECK(text() == first);
        CHECK(open.CanUndo(kInn));
        CHECK(Save(session).at(kInn).state == SaveState::Saved);
        CHECK(Need(project.Open().documents.Find("loot_tables", "inn")).content->Text() == first);
        REQUIRE(open.Redo(kLoot));
        REQUIRE(open.Redo(kLoot));
        CHECK(text() == second);
        CHECK(Save(session).at(kInn).state == SaveState::Saved);
        CHECK(Need(project.Open().documents.Find("loot_tables", "inn")).content->Text() == second);
        REQUIRE(open.Remove(Need(open.Find("loot_tables", "inn"))).has_value());
        Save(session);
    }
    // The draft of the one is none of the other's, changed since it was made or not.
    for (const bool isChanged : {true, false}) {
        CAPTURE(isChanged);
        REQUIRE(Copied(session, "loot_tables", "crate", "inn") == kInn);
        if (isChanged) REQUIRE(open.Set(kInn, kEntries + "[0].weight", "7").has_value());
        REQUIRE(open.Remove(Need(open.Find("loot_tables", "inn"))).has_value());
        REQUIRE(Copied(session, "loot_tables", "crate", "inn") == kInn);
        REQUIRE(open.Set(kInn, kEntries + "[0].item", "\"gone\"").has_value());
        REQUIRE(Save(session).at(kInn).state == SaveState::Draft);
        CHECK(open.Unkept().empty());
        REQUIRE(open.Undo(kLoot));
        REQUIRE(open.Undo(kLoot));
        CHECK(open.Unkept() == Said{kInn, kLoot});
        REQUIRE(open.Remove(Need(open.Find("loot_tables", "inn"))).has_value());
        Save(session);
    }
}

TEST_CASE("the one file of a kind is changed, taken back, brought again and saved; it is not copied or removed") {
    const DataGame project("documents-one-file");
    AddSounds(project.example.root / "editor/description.json", project.example.root / "content");
    const auto others = [&] {
        auto all = project.All();
        std::erase_if(all, [](const auto& one) { return one.first.ends_with(kSounds); });
        return all;
    };
    const auto rest = others();
    Session session = project.Open();
    Documents& open = session.documents;
    const auto holds = [&](const std::string& text) { return Need(open.Find("played", kSounds)).content->Text().find(text) != std::string::npos; };
    REQUIRE(open.Set(kSounds, "door.volume", "3.5").has_value());
    REQUIRE(open.Set(kSounds, "door.clip", "\"sample.step\"").has_value());
    CHECK(open.Unkept() == Said{kSounds});
    CHECK(open.Undo(kSounds));
    CHECK(holds("sample.door"));
    CHECK(open.Undo(kSounds));
    CHECK(open.Unkept() == Said{});
    CHECK(open.Redo(kSounds));
    CHECK(open.Redo(kSounds));
    CHECK((holds("sample.step") && holds("3.5")));
    CHECK_FALSE(open.Copy(Need(open.Find("played", kSounds)), "second").has_value());
    CHECK_FALSE(open.Remove(Need(open.Find("played", kSounds))).has_value());

    const auto saved = Save(session);
    REQUIRE(saved.size() == 1);
    CHECK(saved.at(kSounds).state == SaveState::Saved);
    CHECK(project.Text(kSounds) == PlayedText(R"({"clip": "sample.step", "volume": 3.5, "group": "effects"})"));
    CHECK_FALSE(project.HasDraft(kSounds));
    CHECK(others() == rest);

    // A group that need not be there goes and comes, and one that is wrong waits as a draft for the next time.
    REQUIRE(open.Set(kSounds, "door", "null").has_value());
    CHECK_FALSE(holds("door"));
    REQUIRE(open.Undo(kSounds));
    REQUIRE(open.Set(kSounds, "door.volume", "9").has_value());
    CHECK(Save(session).at(kSounds).state != SaveState::Saved);
    CHECK(project.HasDraft(kSounds));
    CHECK(project.Text(kSounds).find("3.5") != std::string::npos);
    Session again = project.Open();
    CHECK(Need(again.documents.Find("played", kSounds)).content->Text().find("\"volume\":9") != std::string::npos);
}

TEST_CASE("one that is used, or of a kind that takes no new ones, is not removed") {
    const DataGame project("documents-remove-used");
    Session session = project.Open();
    Documents& open = session.documents;
    CHECK_FALSE(open.Remove(Need(open.Find("loot_tables", "kit"))).has_value());
    CHECK_FALSE(open.Remove(Need(open.Find("loot_tables", "crate"))).has_value()); // by a map alone
    project.example.Change("scenes/town.json", R"("table": "crate")", R"("table": "kit")");
    Session again = project.Open();
    CHECK(again.documents.Remove(Need(again.documents.Find("loot_tables", "crate"))).has_value());
    const auto smith = again.documents.Remove(Need(again.documents.Find("merchants", "smith")));
    REQUIRE_FALSE(smith.has_value());
    CHECK(smith.error().detail.find("merchants") != std::string::npos);
    CHECK(open.IsUntouched());
    CHECK(again.documents.Unkept() == Said{kLoot});
}

TEST_CASE("an id that was mistyped and saved is put right: a copy under the right one, and the wrong one removed") {
    const DataGame project("documents-mistyped");
    {
        Session session = project.Open();
        const std::string path = Copied(session, "items", "nails", "scarp");
        REQUIRE(session.documents.Set(path, "name.text", "\"鉄くず\"").has_value());
        REQUIRE(Save(session).at(path).state == SaveState::Saved);
    }
    Session session = project.Open();
    const std::string path = Copied(session, "items", "scarp", "scrap");
    REQUIRE(session.documents.Remove(Need(session.documents.Find("items", "scarp"))).has_value());
    Save(session);
    CHECK_FALSE(project.Has("items/scarp/item.json"));
    CHECK(project.Text("items/items.json").find("scarp") == std::string::npos);
    CHECK(project.Text("asset_catalog.json").find("scarp") == std::string::npos);
    CHECK(project.Text(path).find("鉄くず") != std::string::npos);
    CHECK(project.Text(path).find("scarp") == std::string::npos);
    CHECK(project.Text("asset_catalog.json").find(path) != std::string::npos);
    // Nothing but the removal had it open, and its file is gone.
    REQUIRE(session.documents.Undo("items/items.json"));
    CHECK(Need(session.documents.Find("items", "scarp")).content->Text().find("鉄くず") != std::string::npos);
    // Removed with nothing put in before it.
    Session again = project.Open();
    REQUIRE(again.documents.Remove(Need(again.documents.Find("items", "scrap"))).has_value());
    CHECK(again.documents.LastIn("items/items.json").empty());
    REQUIRE(again.documents.Undo("items/items.json"));
    CHECK(again.documents.LastIn("items/items.json").empty());
}

#ifdef GYO_EDITOR_GAME_DESCRIPTION
TEST_CASE("a monster of the shipped game is copied, changed and removed, and the editor finds nothing wrong on the way") {
    // Nothing is saved, so the game's files stay as they are.
    const auto folder = fs::path(GYO_EDITOR_GAME_DESCRIPTION).parent_path().parent_path();
    Session session = Need(OpenSession(Utf8(folder), Utf8(WorkFolder("documents-monster")), &PlanSave));
    Documents& open = session.documents;
    const auto* const monsters = open.All().Of("monster_spawns");
    REQUIRE((monsters != nullptr && !monsters->empty()));
    const std::string first = monsters->front().id;
    const std::size_t count = monsters->size();
    const std::string path = Copied(session, "monster_spawns", first, "copied_one");
    CHECK(path == "spawns/copied_one.json");
    const std::string table = open.All().Of("loot_tables")->front().id;
    REQUIRE(open.Set(path, "loot", R"({"table": ")" + table + R"(", "to": "ground", "seconds": 5})").has_value());
    REQUIRE(open.Set(path, "loot.seconds", "2.5").has_value());
    REQUIRE(open.Set(path, "brain", "null").has_value());
    const auto wrong = [&] {
        const Problems all = open.Check();
        return std::ranges::count_if(all, [&](const Problem& one) { return one.path == path; });
    };
    CHECK(wrong() == 0);
    // Whose body it is is one of the list of characters, and nobody else's. Which of them no monster may have is the game's to say.
    const auto* const characters = open.All().Of("characters");
    REQUIRE((characters != nullptr && characters->size() > 1));
    Said ids;
    for (const Entry& one : *characters) ids.push_back(one.id);
    for (const std::string& id : ids) {
        CAPTURE(id);
        REQUIRE(open.Set(path, "character", "\"" + id + "\"").has_value());
        CHECK(wrong() == 0);
    }
    for (const auto& [member, value] : {std::pair{"loot.seconds", "0"}, {"loot.table", "\"nobody_s\""}, {"loot.to", "\"sky\""}, {"brain", "\"nobody_s\""}, {"character", "\"nobody_s\""}}) {
        CAPTURE(member);
        REQUIRE(open.Set(path, member, value).has_value());
        CHECK(wrong() == 1);
        REQUIRE(open.Undo(path));
    }
    REQUIRE(open.Remove(Need(open.Find("monster_spawns", "copied_one"))).has_value());
    CHECK(open.All().Of("monster_spawns")->size() == count);
    CHECK_FALSE(open.Find("monster_spawns", "copied_one").has_value());
}

TEST_CASE("a character of the shipped game is copied, changed and removed: its lines are its own, and the players' stays theirs") {
    const auto folder = fs::path(GYO_EDITOR_GAME_DESCRIPTION).parent_path().parent_path();
    Session session = Need(OpenSession(Utf8(folder), Utf8(WorkFolder("documents-character")), &PlanSave));
    Documents& open = session.documents;
    const std::string index = "characters/characters.json";
    const std::string played = R"("player":"player")"; // but for the spaces
    const std::size_t count = open.All().Of("characters")->size();
    const std::string path = Copied(session, "characters", "player", "copied_one");
    CHECK(path == "characters/copied_one/character.json");
    const std::string text = Need(open.Find("characters", "copied_one")).content->Text();
    CHECK(text.find("character.copied_one.corpse_name") != std::string::npos);
    CHECK(text.find("character.player.") == std::string::npos);
    const RecordKind& kind = *Need(open.Find("characters", "copied_one")).kind;
    CHECK(WithId(kind.registerId, "copied_one") == "object_fps_pvp.copied_one.character");
    const auto listed = [&] {
        const std::vector<Candidate> changed = open.Changed();
        const auto its = std::ranges::find(changed, index, &Candidate::path);
        std::string said = its != changed.end() ? its->text : std::string();
        std::erase(said, ' ');
        return said;
    };
    CHECK(listed().find(played) != std::string::npos);
    CHECK(listed().find("copied_one/character.json") != std::string::npos);
    const auto wrong = [&] {
        const Problems all = open.Check();
        return std::ranges::count_if(all, [&](const Problem& one) { return one.path == path; });
    };
    REQUIRE(open.Set(path, "health.maximum_hp", "250").has_value());
    REQUIRE(open.Set(path, "movement.movement_speed", "3.5").has_value());
    CHECK(wrong() == 0);
    REQUIRE(open.Set(path, "health.maximum_hp", "0").has_value());
    CHECK(wrong() == 1);
    REQUIRE(open.Undo(path));
    CHECK_FALSE(open.Set(path, "hitbox", "\"player/hitbox.json\"").has_value()); // only shown
    REQUIRE(open.Remove(Need(open.Find("characters", "copied_one"))).has_value());
    CHECK(open.All().Of("characters")->size() == count);
    CHECK(listed().find("copied_one") == std::string::npos);
}
#endif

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

TEST_CASE("a copy keeps a line that was not made from the id") {
    const DataGame project("documents-copy-lines");
    project.example.Change("items/nails/item.json", "item.nails.name", "item.small.name");
    Session session = project.Open();
    Copied(session, "items", "nails", "tape");
    CHECK(Need(session.documents.Find("items", "tape")).content->Text().find("\"line\":\"item.small.name\"") != std::string::npos);
}

TEST_CASE("an index that gets one new file and not yet the other goes on from there") {
    const DataGame project("documents-part");
    Session session = project.Open();
    Copied(session, "loot_tables", "crate", "inn");
    Copied(session, "loot_tables", "crate", "barn");
    REQUIRE(session.documents.Set(kInn, "pools[0].rolls", "[9, 1]").has_value());
    for (int turn = 0; turn < 2; ++turn) {
        const auto ended = Save(session);
        CHECK(ended.at(kInn).state == SaveState::Draft);
        CHECK(ended.at(kLoot).state == SaveState::Draft);
        CHECK(project.Has("loot/barn.json"));
        CHECK(project.Text(kLoot).find("barn.json") != std::string::npos);
        CHECK(project.Text(kLoot).find("inn.json") == std::string::npos);
        CHECK(Tables(session.documents) == Said{"kit", "crate", "inn", "barn"});
        CHECK(session.documents.Unkept().empty());
        if (turn == 0) session = project.Open(); // the draft says the same
    }
    REQUIRE(session.documents.Set(kInn, "pools[0].rolls", "[1, 1]").has_value());
    CHECK(Save(session).at(kLoot).state == SaveState::Saved);
    CHECK(project.Text(kLoot).find("inn.json") != std::string::npos);
    CHECK(session.documents.Drafted().empty());
}

TEST_CASE("an index that a save puts in another order is still the editor's own") {
    for (const bool isOpen : {true, false}) {
        CAPTURE(isOpen);
        const DataGame project("documents-order");
        Session session = project.Open();
        Copied(session, "loot_tables", "crate", "inn");
        REQUIRE(Save(session).at(kLoot).state == SaveState::Saved);
        if (!isOpen) session = project.Open();
        // Now the crate has the inn's table, which is to be read before it.
        REQUIRE(session.documents.Set(kCrate, kEntries + "[1].table", "\"inn\"").has_value());
        REQUIRE(project.Begin(session, &PlanSave, session.ask));
        if (!isOpen) Copied(session, "loot_tables", "crate", "barn"); // while the game is asked
        while (session.Waiting()) session.Poll({});
        REQUIRE(project.Text(kLoot).find("inn.json") < project.Text(kLoot).find("crate.json"));
        if (isOpen) Copied(session, "loot_tables", "crate", "barn");
        CHECK(Save(session).at(kLoot).state == SaveState::Saved);
        CHECK(project.Text(kLoot).find("barn.json") != std::string::npos);
        CHECK(session.documents.Unkept().empty());
    }
}

TEST_CASE("a file that the editor wrote by another way than a save is read again, and no step leads back") {
    const DataGame project("documents-written");
    Session session = project.Open();
    Documents& open = session.documents;
    REQUIRE(Copied(session, "loot_tables", "crate", "inn") == kInn);
    REQUIRE(open.Undo(kLoot));
    project.example.Write(kLoot, R"({"version": 1, "tables": ["kit.json"]})");
    open.Follow(Need(OpenProject(Utf8(project.example.root))), Said{kLoot});
    CHECK(Tables(open) == Said{"kit"});
    CHECK_FALSE(open.CanRedo(kLoot));
    REQUIRE(Copied(session, "loot_tables", "kit", "shed") == "loot/shed.json");
    CHECK(Save(session).at(kLoot).state == SaveState::Saved);
}

TEST_CASE("when the game is read again the steps stay of what is saved and the same, and of a list") {
    const DataGame project("documents-followed");
    Session session = project.Open();
    Documents& open = session.documents;
    REQUIRE(open.Set(kCrate, "pools[0].rolls", "[1, 5]").has_value());
    REQUIRE(Save(session).at(kCrate).state == SaveState::Saved);
    Copied(session, "loot_tables", "crate", "inn");
    REQUIRE(open.Undo(kLoot));
    project.example.Write(kLoot, R"({"version": 1, "tables": ["kit.json"]})");
    open.Follow(Need(OpenProject(Utf8(project.example.root))), Said{});
    CHECK(open.CanUndo(kCrate));
    CHECK(open.CanRedo(kLoot));
}

TEST_CASE("a file that changed outside is not written over; a draft made from what it was is set aside when it opens again") {
    const DataGame project("documents-outside");
    Session session = project.Open();
    REQUIRE(session.documents.Set(kCrate, "pools[0].rolls", "[1, 5]").has_value());
    Copied(session, "loot_tables", "crate", "inn");
    project.example.Change(kCrate, "[1, 3]", "[7, 7]");
    project.example.Change(kKit, "[1, 1]", "[7, 7]");
    project.example.Write(kLoot, R"({"version": 1, "tables": ["crate.json", "kit.json"], "later": 1})");
    const auto theirs = project.All();
    // What is shown is not what is there: a row by its number may be another.
    CHECK(session.documents.Set(kKit, "pools[0].rolls", "[1, 5]").error().code == ErrorCode::ChangedOutside);
    for (int turn = 0; turn < 2; ++turn) {
        const auto ended = Save(session);
        CHECK(ended.at(kCrate).why.word == "save.open_again");
        CHECK(ended.at(kLoot).why.word == "save.open_again");
        CHECK(ended.at(kInn).state == SaveState::Draft);
        CHECK(project.All() == theirs);
    }
    session = project.Open();
    Said left;
    for (const Problem& one : session.documents.DraftsLeft()) left.push_back(one.path + " " + std::get<Phrase>(one.message).word);
    CHECK(left == Said{kLoot + " save.draft_set_aside", kCrate + " save.draft_set_aside", kInn + " save.draft_set_aside"});
    for (const std::string& path : Said{kCrate, kLoot, kInn}) {
        CAPTURE(path);
        CHECK_FALSE(project.HasDraft(path));
        CHECK(project.Kept().AllOf(KeptKind::SetAside, path).size() == 1);
    }
    REQUIRE(session.documents.Set(kCrate, "pools[0].rolls", "[1, 5]").has_value());
    CHECK(Save(session).at(kCrate).state == SaveState::Saved);
}

TEST_CASE("a draft or an index that cannot be read is not written over") {
    const DataGame project("documents-unread");
    const std::string draft = project.Kept().PathOf(KeptKind::Draft, kSmith);
    WriteFile(draft, "of a later editor");
    REQUIRE(project.Kept().Keep(KeptKind::Draft, "items/items.json", {"{}", {}}).has_value());
    project.example.Write(kLoot, R"({"version": 1, "tables": ["kit.json", "crate.json", 5]})");
    Session session = project.Open();
    CHECK(session.documents.DraftsLeft().size() == 2);
    CHECK_FALSE(session.documents.Set(kSmith, "name", "\"x\"").has_value());
    CHECK(ReadFile(draft) == "of a later editor");
    // The copy would take the 5 out.
    CHECK_FALSE(session.documents.Copy(Need(session.documents.Find("loot_tables", "crate")), "inn").has_value());
    CHECK(session.documents.Unkept().empty());
}

TEST_CASE("a save whose drafts could not all be written is begun again") {
    const DataGame project("documents-half");
    Session session = project.Open();
    Documents& open = session.documents;
    REQUIRE(open.Set(kCrate, "pools[0].rolls", "[1, 4]").has_value());
    REQUIRE(open.Set(kNailer, "rules.shot_damage", "20").has_value());
    const fs::path inTheWay = project.example.root / fs::path(project.Kept().PathOf(KeptKind::Draft, "weapons"));
    WriteFile(inTheWay, "a file where a folder is to be");
    CHECK_FALSE(project.Begin(session, &PlanSave, session.ask));
    REQUIRE(project.HasDraft(kCrate));
    // Taken back here, the draft of it is still to go.
    REQUIRE(open.Undo(kCrate));
    CHECK(open.Unkept() == Said{kCrate, kNailer});
    fs::remove(inTheWay);
    REQUIRE(open.Set(kCrate, "pools[0].rolls", "[9, 1]").has_value());
    const auto ended = Save(session);
    CHECK(ended.at(kCrate).state == SaveState::Draft);
    CHECK(ended.at(kNailer).state == SaveState::Saved);
    // What is typed after that is in no draft yet.
    CHECK(open.Unkept().empty());
    REQUIRE(open.BeginDrag(kCrate).has_value());
    REQUIRE(open.Set(kCrate, "pools[0].rolls", "[9, 2]").has_value());
    CHECK(open.Unkept() == Said{kCrate});
    open.CancelDrag();
    CHECK(open.Unkept().empty());
}

TEST_CASE("an index that was written once of its two times is finished by the next save") {
    const DataGame project("documents-twice");
    Session session = project.Open();
    Copied(session, "loot_tables", "crate", "inn");
    REQUIRE(Save(session).at(kInn).state == SaveState::Saved);
    // One out and another in: first both are there, then the one goes.
    REQUIRE(session.documents.Undo(kLoot));
    Copied(session, "loot_tables", "crate", "barn");
    REQUIRE(project.Begin(session, [](const auto& game, const auto& workspace, const auto& requests, const auto& ask) {
        SavePlan plan = PlanSave(game, workspace, requests, ask);
        const auto once = std::ranges::find(plan.writes, kLoot, &SavePlan::Write::path);
        REQUIRE(once != plan.writes.end());
        plan.writes.insert(std::next(once), SavePlan::Write{"asset_catalog.json/none", "no folder"});
        return plan;
    }, session.ask));
    while (session.Waiting()) session.Poll({});
    CHECK(project.Text(kLoot).find("inn.json") != std::string::npos);
    CHECK(project.Text(kLoot).find("barn.json") != std::string::npos);
    session.save.emplace(std::make_shared<const Project>(Need(OpenProject(Utf8(project.example.root)))), project.Kept(), &PlanSave);
    CHECK(Save(session).at(kLoot).state == SaveState::Saved);
    CHECK(project.Text(kLoot).find("inn.json") == std::string::npos);
    CHECK_FALSE(project.Has(kInn));
}

TEST_CASE("a draft of a map is not the data's to open, and stays") {
    const DataGame project("documents-map");
    const std::string town = "scenes/town.json";
    REQUIRE(project.Kept().Keep(KeptKind::Draft, town, {project.Text(town), {}}).has_value());
    const Session session = project.Open();
    CHECK(session.documents.Drafted().empty());
    CHECK(session.documents.DraftsLeft().empty());
    CHECK(project.HasDraft(town));
}

// What is done to one record, a word each, and what there is of it then.
class Story final {
public:
    explicit Story(const std::string& path) : path_(path), project_("documents-story"), session_(project_.Open()) {}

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
    // is a draft or kept nowhere; how the last save ended for it, or for its index.
    [[nodiscard]] std::string Seen() const {
        const std::string name = path_.substr(5);
        std::string seen = project_.Has(path_) ? Rolls(project_.Text(path_)) : "-";
        seen += project_.Text(kLoot).find(name) != std::string::npos ? "L" : "";
        seen += project_.Text("asset_catalog.json").find(name) != std::string::npos ? "R" : "";
        const auto here = session_.documents.Find("loot_tables", name.substr(0, name.find('.')));
        seen += " here " + (here ? Rolls(here->content->Text()) : "-");
        if (project_.HasDraft(path_) || (path_ == kInn && project_.HasDraft(kLoot))) seen += " draft";
        if (!session_.documents.Unkept().empty()) seen += " unkept";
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
        return project_.Begin(session_, plan, ask);
    }
    bool End() {
        while (session_.Waiting()) session_.Poll({});
        return true;
    }
    bool Does(const std::string& word) {
        Documents& open = session_.documents;
        const std::string& steps = path_ == kInn ? kLoot : path_; // whose undo it is
        if (word == "copy") return open.Copy(Need(open.Find("loot_tables", "crate")), "inn").has_value();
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
        FAIL("no such word: " << word);
        return false;
    }

    std::string path_;
    DataGame project_;
    Session session_;
};

TEST_CASE("a record is where it should be, whatever happens to it in which order") {
    struct Cell final {
        std::string path;
        std::string words;
        std::string seen;
    };
    const std::vector<Cell> cells{
        // Only in the game's file.
        {kCrate, "undo! redo! save", "1,3LR here 1,3"},
        // Changed.
        {kCrate, "set5 save", "1,5LR here 1,5"},
        {kCrate, "set5 save undo save", "1,3LR here 1,3"},
        {kCrate, "set5 begin begin! set6 end", "1,5LR here 1,6 unkept"},
        {kCrate, "set5 unbuilt", "1,3LR here 1,5 draft waits"},
        {kCrate, "set5 stop1 save", "1,5LR here 1,5"},
        {kCrate, "set5 stop1 reopen save", "1,5LR here 1,5"},
        {kCrate, "set5 stop1 reopen set6 save", "1,6LR here 1,6"},
        {kCrate, "set5 reopen", "1,3LR here 1,3"},
        {kCrate, "set5 unbuilt reopen", "1,3LR here 1,5 draft"},
        // New.
        {kInn, "copy copy!", "- here 1,3 unkept"},
        {kInn, "copy set5 undo redo", "- here 1,5 unkept"},
        {kInn, "copy undo copy save", "1,3LR here 1,3"},
        {kInn, "copy begin undo copy set5 end", "1,3LR here 1,5 unkept"},
        {kInn, "copy begin undo end save", "- here -"},
        {kInn, "copy set0 save", "- here 1,0 draft waits"},
        {kInn, "copy set0 save reopen set5 save", "1,5LR here 1,5"},
        {kInn, "copy set0 save undo copy save", "1,3LR here 1,3"},
        {kInn, "copy unbuilt reopen undo! save", "1,3LR here 1,3"},
        // Its save stopped: the file is there, then the catalog has it, then the index. What nothing names stays when it is
        // taken back.
        {kInn, "copy stop1 save", "1,3LR here 1,3"},
        {kInn, "copy stop2 save", "1,3LR here 1,3"},
        {kInn, "copy stop2 reopen save", "1,3LR here 1,3"},
        {kInn, "copy stop1 set5 save", "1,5LR here 1,5"},
        {kInn, "copy stop2 undo save", "1,3R here -"},
        {kInn, "copy stop2 undo save redo save", "1,3LR here 1,3"},
        // Saved.
        {kInn, "copy save set5 save", "1,5LR here 1,5"},
        {kInn, "copy save reopen undo!", "1,3LR here 1,3"},
        // Taken back, and still in the game.
        {kInn, "copy save undo", "1,3LR here - unkept"},
        {kInn, "copy save undo save", "- here -"},
        {kInn, "copy save undo save redo save", "1,3LR here 1,3"},
        {kInn, "copy save undo save copy save", "1,3LR here 1,3"},
        {kInn, "copy save undo begin redo end save", "1,3LR here 1,3"},
        {kInn, "copy save undo unbuilt redo save", "1,3LR here 1,3"},
        {kInn, "copy save undo unbuilt reopen save", "- here -"},
        // Its going stopped: out of the index, then of the catalog.
        {kInn, "copy save undo stop1 save", "1,3R here -"},
        {kInn, "copy save undo stop2 save", "1,3 here -"},
        {kInn, "copy save undo stop2 reopen save", "1,3 here -"},
        {kInn, "copy save undo stop2 redo save", "1,3LR here 1,3"},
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
    CHECK(run({"data.set_chance", "loot_tables", "inn", kEntries + "[1]", "0.2", "--payer", "0"}, taken) == 0);
    CHECK(run({"data.set_chance", "loot_tables", "inn", kEntries + "[1]", "0.2", "--payer", "-1"}, taken) == 2);
    CHECK(run({"data.set", "weapons", "nailer/weapon.json", "rules.shot_damage", "24"}, taken) == 0);
    CHECK(project.Text(kNailer).find("24") != std::string::npos);
    CHECK(run({"data.get", "weapons", "nailer/weapon.json"}) == 0);
    CHECK(said.find("\"shot_damage\":24") != std::string::npos);

    CHECK(run({"data.set", "loot_tables", "inn", kEntries + "[1].table", "\"gone\""}, taken) == 5);
    // A draft that was there before is not the next command's to fail for.
    CHECK(run({"data.set", "weapons", "nailer/weapon.json", "rules.shot_damage", "25"}, taken) == 0);
    CHECK(said.find("loot/inn.json is the draft") == 0);
    CHECK(said.find("error loot/inn.json pools[0].entries[1].table: ") != std::string::npos);
    // Neither is the index that waits for it.
    CHECK(run({"data.copy", "loot_tables", "crate", "barn"}) == 5);
    CHECK(run({"data.set", "loot_tables", "barn", kEntries + "[1].table", "\"gone\""}, taken) == 5);
    CHECK(run({"data.copy", "loot_tables", "kit", "den"}, taken) == 0);
    CHECK(project.Has("loot/den.json"));
    CHECK(run({"data.remove", "loot_tables", "den"}, taken) == 0);
    CHECK(said.find("removed loot/den.json\n") != std::string::npos);
    CHECK_FALSE(project.Has("loot/den.json"));
    CHECK(run({"data.remove", "loot_tables", "kit"}, taken) == 4);
    CHECK_FALSE(project.Has("loot/barn.json"));
    // What it says already is still not in the game; a save is about everything.
    CHECK(run({"data.set", "loot_tables", "inn", kEntries + "[1].table", "\"gone\""}, taken) == 5);
    CHECK(run({"data.save"}, taken) == 5);
    CHECK(run({"data.check"}) == 5);
    CHECK(run({"data.set", "loot_tables", "gone", "id", "1"}) == 4);
    CHECK(run({"data.set", "loot_tables", "inn"}) == 2);
    CHECK(run({"data.fly"}) == 2);
    CHECK(run({"data.list", "ships"}) == 4);
    // What the game warns of is said once, however many files it was asked about.
    const PendingSave::Plan warned = [](const auto& open, const auto& workspace, const auto& requests, const auto&) {
        return PlanSave(open, workspace, requests, [](const std::vector<Candidate>& asked) {
            CheckAnswer answer;
            for (const Candidate& one : asked) answer.checked.push_back(one.path);
            answer.warnings.push_back({.severity = Severity::Warning, .path = kCrate, .message = LocalText{"a", "It cannot walk there"}});
            return Result<CheckAnswer>(answer);
        });
    };
    CHECK(run({"data.copy", "loot_tables", "crate", "shed"}, warned) == 0);
    const std::size_t at = said.find("It cannot walk there");
    CHECK(at != std::string::npos);
    CHECK(said.find("It cannot walk there", at + 1) == std::string::npos);
    std::ostringstream out;
    CHECK(RunCommand(Said{"data.list", Utf8(project.example.root / "nowhere"), "items"}, "user", &PlanSave, out, out) == 3);
    // A kind without a page is the game's, and not to be opened here either.
    const fs::path description = project.example.root / "editor/description.json";
    const std::string weapons = R"("name": "weapons",)";
    std::string text = ReadFile(description);
    REQUIRE(text.find(weapons) != std::string::npos);
    WriteFile(description, text.insert(text.find(weapons) + weapons.size(), R"( "page": false,)"));
    CHECK(run({"data.get", "weapons", "nailer/weapon.json"}) == 4);
    CHECK(run({"data.get", "items", "nailer"}) == 0);
    CHECK(CommandsHelp().find("gyo_editor data.set <game folder> <kind> <record> <field> <value>") != std::string::npos);
}

TEST_CASE("the command line's check is right only when the game read all of what is here and nobody finds an error") {
    const DataGame project("documents-check");
    std::string assets;
    const Records all = project.example.Read();
    for (const RecordKind& kind : all.Kinds().records) {
        for (const Entry& entry : *all.Of(kind.name)) {
            assets += (assets.empty() ? "" : ", ") + (R"({"id": "example.n)" + std::to_string(assets.size()) + R"(", "type": "text", "path": ")" + entry.path + "\"}");
        }
    }
    WriteFile(project.example.root / "build/target/_build/core/content/example/bake.json",
              std::string(R"({"version": 1, "programs": {"inspect": ")") + GYO_EDITOR_INSPECT_PROBE + "\"}}");
    std::string said;
    const auto check = [&](const std::string& checked, const std::string& problems) {
        WriteFile(project.Kept().Folder() + "/given_answer.json",
                  R"({"schema": "gyo.check_answer", "version": 1, "checked": [)" + checked + R"(], "problems": [)" + problems + "]}");
        std::ostringstream out;
        const int status = RunCommand(Said{"data.check", Utf8(project.example.root)}, Utf8(project.example.root / "user"), &PlanSave, out, out);
        said = out.str();
        return status;
    };
    const auto keep = [&](const std::string& written, const std::string& instead) {
        std::string text = project.Text(kCrate);
        REQUIRE(text.find(written) != std::string::npos);
        REQUIRE(project.Kept().Keep(KeptKind::Draft, kCrate, {text.replace(text.find(written), written.size(), instead), VersionOf(project.Text(kCrate))}).has_value());
    };
    const std::string crate = "\"" + kCrate + "\"";
    keep("\"table\": \"kit\"", "\"item\": \"pack\"");
    CHECK(check(crate, "") == 5); // most of them are in no catalog
    CHECK(said.find("error " + kNailer) != std::string::npos);
    project.example.Write("asset_catalog.json", R"({"version": 1, "assets": [)" + assets + "]}");
    CHECK(check(crate, "") == 0);
    CHECK(check("", "") == 5);
    CHECK(said.find("the game did not read " + kCrate + "\n") != std::string::npos);
    CHECK(check(crate, R"({"path": "loot/kit.json", "detail": "too few"})") == 5);
    keep("\"table\": \"kit\"", "\"item\": \"gone\"");
    CHECK(check(crate, "") == 5);
    CHECK(said.find("error " + kCrate) != std::string::npos);
}
