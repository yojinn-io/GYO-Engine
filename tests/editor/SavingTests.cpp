// Undo, and saving: only what the game has checked and found right goes into its file (K-11, K-12, K-13, K-15).
#include "editor/data/SaveAll.hpp"
#include "editor/foundation/History.hpp"
#include "editor/foundation/Saving.hpp"

#include "RecordsExample.hpp"
#include "TestSupport.hpp"

#include <atomic>
#include <memory>
#include <thread>
#include <vector>

using namespace editor;
using namespace editor_tests;
namespace fs = std::filesystem;

namespace {

const std::string kScene = "scenes/town.json";
const std::string kOld = "{\"version\": 1, \"objects\": []}\n";
const std::string kMine = "{\"version\": 1, \"objects\": [], \"by\": 1}\n";
const std::string kTheirs = "{\"version\": 1, \"objects\": [], \"by\": 2}\n";

CheckAnswer Clean() {
    return {{kScene}, {}};
}

Problem ErrorIn(const std::string& path) {
    return {.path = path, .message = Phrase{"check.game", {}}, .detail = "said"};
}

Result<SaveOutcome> End(PendingSave save) {
    std::optional<PendingSave::Outcomes> outcomes;
    while (!outcomes) outcomes = save.Poll({});
    return outcomes->at(kScene);
}

// A game with that scene and the editor's own folder beside it.
struct Fixture final {
    Example example;
    fs::path root;
    fs::path file;
    std::shared_ptr<const Project> project;
    Workspace workspace;

    explicit Fixture(const std::string& name)
        : example(name), root(example.root), file(root / "content" / kScene), project(std::make_shared<const Project>(Need(OpenProject(Utf8(root))))),
          workspace(Utf8(root / "user"), "sample", Utf8(root), Utf8(root / "content")) {
        WriteFile(file, kOld);
    }
    [[nodiscard]] SaveRequest Request(const FileVersion base = VersionOf(kOld)) const { return {kScene, {kMine, base}}; }
    [[nodiscard]] std::optional<Kept> Draft() const { return Need(workspace.Read(KeptKind::Draft, kScene)); }

    [[nodiscard]] PendingSave Begin(const SaveRequest& request, const PendingSave::Ask& ask, const PendingSave::Plan plan = &data::PlanSave) const {
        return Need(PendingSave::Begin(project, workspace, {request}, plan, ask, {}));
    }
    // The whole of a save, the game answering that.
    [[nodiscard]] Result<SaveOutcome> Save(const SaveRequest& request, const Result<CheckAnswer>& answer) const {
        return End(Begin(request, [answer](const std::vector<Candidate>&) { return answer; }));
    }
};

} // namespace

TEST_CASE("what the game checked and found right goes into its file, and no draft is left") {
    const Fixture fixture("save-clean");
    // Another file's error that was there before, or one of no known file, is told and does not hold this one back.
    CheckAnswer answer = Clean();
    answer.problems = {ErrorIn("loot/loot.json"), ErrorIn("")};
    // A warning does not either.
    Problem warning = ErrorIn(kScene);
    warning.severity = Severity::Warning;
    answer.problems.push_back(warning);
    answer.warnings = {warning};
    // The file is replaced, not written into: another name of the old one still has the old text.
    fs::create_hard_link(fixture.file, fixture.root / "before.json");
    const SaveOutcome outcome = Need(fixture.Save(fixture.Request(), answer));
    CHECK(ReadFile(fixture.root / "before.json") == kOld);
    CHECK(Need(outcome.answer.value()).problems.size() == 3);
    CHECK(outcome.state == SaveState::Saved);
    CHECK(ReadFile(fixture.file) == kMine);
    CHECK_FALSE(fixture.Draft().has_value());
    // The next save starts from the file as it now is.
    CHECK(outcome.base == Need(VersionOfFile(Utf8(fixture.file))));
}

TEST_CASE("a save is a draft before the game is asked, and what the game was asked about is what is written") {
    const Fixture fixture("save-asked");
    const auto open = std::make_shared<std::atomic<bool>>(false);
    const auto asked = std::make_shared<Candidate>();
    PendingSave save = fixture.Begin(fixture.Request(), [open, asked](const std::vector<Candidate>& candidates) {
        while (!*open) std::this_thread::yield();
        *asked = candidates.at(0);
        return Result<CheckAnswer>(Clean());
    });
    CHECK_FALSE(save.Poll({}).has_value());
    REQUIRE(fixture.Draft().has_value());
    CHECK(fixture.Draft()->text == kMine);
    *open = true;
    CHECK(Need(End(std::move(save))).state == SaveState::Saved);
    CHECK(asked->path == kScene);
    CHECK(ReadFile(fixture.file) == asked->text);
}

TEST_CASE("a save that ends well leaves the draft of a later one") {
    const Fixture fixture("save-overlap");
    PendingSave first = fixture.Begin(fixture.Request(), [](const std::vector<Candidate>&) { return Result<CheckAnswer>(Clean()); });
    SaveRequest later = fixture.Request();
    later.document.text = kTheirs;
    PendingSave second = fixture.Begin(later, [](const std::vector<Candidate>&) { return Result<CheckAnswer>(CheckAnswer{{kScene}, {ErrorIn(kScene)}}); });
    CHECK(Need(End(std::move(first))).state == SaveState::Saved);
    CHECK(Need(End(std::move(second))).state == SaveState::ChangedOutside); // made from the file before the first
    REQUIRE(fixture.Draft().has_value());
    CHECK(fixture.Draft()->text == kTheirs);
}

TEST_CASE("with an error, or without the game's check, the game's file is not touched and the draft has the change") {
    const auto unanswered = [](const ErrorCode code) {
        return Result<CheckAnswer>(GYO::Engine::Base::Err(Error::Make(code, "none")));
    };
    struct Case final {
        std::string name;
        std::string text;
        Result<CheckAnswer> answer;
        std::string why;
    };
    const std::vector<Case> cases{
        {"own-error", R"({"version": 1, "objects": [{"id": 1, "set": "chests", "data": {}}]})", Clean(), "save.draft_errors"},
        {"game-error", kMine, CheckAnswer{{kScene}, {ErrorIn(kScene)}}, "save.draft_errors"},
        {"not-reached", kMine, CheckAnswer{{}, {ErrorIn("loot/loot.json")}, {{kScene, {}, "loot/loot.json"}}}, "save.draft_not_reached"},
        {"not-reached-unknown", kMine, CheckAnswer{{}, {ErrorIn("")}}, "save.draft_not_reached_unknown"},
        {"not-built", kMine, unanswered(ErrorCode::NotBuilt), "save.draft_not_built"},
        {"timed-out", kMine, unanswered(ErrorCode::TimedOut), "save.draft_no_answer"},
    };
    for (const Case& one : cases) {
        CAPTURE(one.name);
        const Fixture fixture("save-draft-" + one.name);
        const SaveOutcome outcome = Need(fixture.Save({kScene, {one.text, VersionOf(kOld)}}, one.answer));
        CHECK(outcome.state == SaveState::Draft);
        CHECK(outcome.why.word == one.why);
        CHECK(Words::Foundation().Has(one.why));
        CHECK(ReadFile(fixture.file) == kOld);
        const auto draft = fixture.Draft();
        REQUIRE(draft.has_value());
        CHECK(draft->text == one.text);
        CHECK(draft->base == VersionOf(kOld));
    }
}

TEST_CASE("a file that cannot be written is told by itself; those before it are in, and no draft goes") {
    const Fixture fixture("save-refused");
    // A file where the folder should be. That a failed rename leaves the old file whole is WriteFileAtomically's, and its
    // own tests'.
    static const std::string below = "weapons/weapons.json/below.json";
    PendingSave save = Need(PendingSave::Begin(fixture.project, fixture.workspace, {fixture.Request(), {below, {kMine, {}}}},
                                               [](const auto&, const auto&, const auto&, const auto&) {
        return SavePlan{.writes = {{kScene, kMine}, {below, kMine}, {"asset_catalog.json", kMine}}, .there = {}, .files = {{kScene, {}}, {below, {}}}, .drafts = {}};
    }, {}, {}));
    std::optional<PendingSave::Outcomes> outcomes;
    while (!outcomes) outcomes = save.Poll({});
    CHECK(Need(outcomes->at(kScene)).state == SaveState::Saved);
    CHECK(outcomes->at(below).error().code == ErrorCode::WriteFailed);
    CHECK_FALSE(outcomes->at("asset_catalog.json").has_value()); // nobody asked for it, and it is not done
    CHECK(ReadFile(fixture.file) == kMine);
    CHECK(fixture.Draft().has_value());
    CHECK(Need(fixture.workspace.Read(KeptKind::Draft, below)).has_value());
}

TEST_CASE("a file changed outside is not written over: while open, from a draft, from a backup") {
    for (const auto from : {std::optional<KeptKind>{}, std::optional(KeptKind::Draft), std::optional(KeptKind::Backup)}) {
        const Fixture fixture("save-outside-" + std::to_string(from ? static_cast<int>(*from) : 0));
        SaveRequest request = fixture.Request();
        if (from) { // taken up again in another run
            REQUIRE(fixture.workspace.Keep(*from, kScene, request.document).has_value());
            request.document = *Need(fixture.workspace.Read(*from, kScene));
        }
        WriteFile(fixture.file, kTheirs);
        const SaveOutcome outcome = Need(fixture.Save(request, Clean()));
        CHECK(outcome.state == SaveState::ChangedOutside);
        CHECK(Words::Foundation().Has(outcome.why.word));
        CHECK(ReadFile(fixture.file) == kTheirs);
        CHECK(fixture.Draft()->text == kMine);
        // Choosing one's own version over the other: from the file as it now is.
        request.document.base = Need(VersionOfFile(Utf8(fixture.file)));
        CHECK(Need(fixture.Save(request, Clean())).state == SaveState::Saved);
        CHECK(ReadFile(fixture.file) == kMine);
    }
}

TEST_CASE("a file that changes while the game is asked is not written over either") {
    const Fixture fixture("save-meanwhile");
    const SaveOutcome outcome = Need(End(fixture.Begin(fixture.Request(), [file = fixture.file](const std::vector<Candidate>&) {
        WriteFile(file, kTheirs);
        return Result<CheckAnswer>(Clean());
    })));
    CHECK(outcome.state == SaveState::ChangedOutside);
    CHECK(ReadFile(fixture.file) == kTheirs);
    CHECK(fixture.Draft()->text == kMine);
}

TEST_CASE("a file that was not there is made; one that appeared meanwhile is not written over") {
    const Fixture fixture("save-new");
    CHECK(Need(fixture.Save(fixture.Request(std::nullopt), Clean())).state == SaveState::ChangedOutside);
    CHECK_FALSE(fixture.Draft()->base.has_value());
    fs::remove(fixture.file);
    CHECK(Need(fixture.Save(fixture.Request(std::nullopt), Clean())).state == SaveState::Saved);
    CHECK(ReadFile(fixture.file) == kMine);
}

TEST_CASE("a draft left behind by a save that did reach the file is no change of someone else's") {
    const Fixture fixture("save-already");
    WriteFile(fixture.file, kMine);
    CHECK(Need(fixture.Save(fixture.Request(), Clean())).state == SaveState::Saved);
    CHECK_FALSE(fixture.Draft().has_value());
}

TEST_CASE("two checkouts of a game keep their drafts apart; a kept file that is not one is an error") {
    const Workspace one("/user", "sample", "/a/game", "/a/content");
    const Workspace other("/user", "sample", "/b/game", "/b/content");
    CHECK(one.Folder() != other.Folder());
    CHECK(one.Folder() == Workspace("/user", "sample", "/a/game", "/a/content").Folder());
    CHECK(one.PathOf(KeptKind::Draft, kScene) != other.PathOf(KeptKind::Draft, kScene));
    const Fixture fixture("save-kept-broken");
    // Another way to write the folder leads to the same place.
    CHECK(Workspace(Utf8(fixture.root / "user"), "sample", Utf8(fixture.root / "editor/.."), Utf8(fixture.root / "content")).Folder() == fixture.workspace.Folder());
    WriteFile(fixture.workspace.PathOf(KeptKind::Draft, kScene), "{");
    CHECK_FALSE(fixture.workspace.Read(KeptKind::Draft, kScene).has_value());
}

TEST_CASE("what someone made is kept with the content, what is of use on this computer only is not") {
    const Workspace workspace("/user", "sample", "/a/game", "/a/content");
    CHECK(workspace.PathOf(KeptKind::Draft, kScene) == "/a/content/_editor/drafts/" + kScene);
    CHECK(workspace.PathOf(KeptKind::SetAside, kScene) == "/a/content/_editor/set_aside/" + kScene);
    CHECK(workspace.PathOf(KeptKind::Backup, kScene) == workspace.Folder() + "/backups/" + kScene);
    CHECK(workspace.WorkFolder() == workspace.Folder() + "/work");
    CHECK(workspace.Folder().starts_with("/user/projects/"));
}

TEST_CASE("a draft goes along with the content to another computer, and is saved from there") {
    const Fixture here("save-handed-over");
    const CheckAnswer wrong{{kScene}, {ErrorIn(kScene)}};
    const SaveOutcome first = Need(here.Save(here.Request(), wrong));
    CHECK(first.state == SaveState::Draft);
    // Another game folder, another user, and this content in the place of the one there.
    const Fixture there("save-taken-over");
    fs::remove_all(there.root / "content");
    fs::copy(here.root / "content", there.root / "content", fs::copy_options::recursive);
    CHECK(ReadFile(there.file) == kOld);
    const auto draft = there.Draft();
    REQUIRE(draft.has_value());
    CHECK(draft->text == kMine);
    const SaveOutcome again = Need(there.Save({kScene, *draft}, wrong));
    CHECK(again.state == SaveState::Draft);
    REQUIRE(again.problems.size() == 1);
    REQUIRE(first.problems.size() == 1);
    CHECK(again.problems[0].detail == first.problems[0].detail);
    const std::string putRight = kMine + "\n";
    CHECK(Need(there.Save({kScene, {putRight, draft->base}}, Clean())).state == SaveState::Saved);
    CHECK(ReadFile(there.file) == putRight);
    CHECK_FALSE(there.Draft().has_value());
}

TEST_CASE("any run of steps goes all the way back and all the way forward") {
    using State = std::vector<int>;
    History<State> history(State{});
    std::vector<State> made{State{}};
    for (int step = 1; step <= 300; ++step) {
        State next = history.Current();
        if (step % 3 == 0) next.pop_back(); else next.push_back(step);
        made.push_back(next);
        history.Commit(std::move(next));
    }
    history.Commit(history.Current()); // the same again: no step
    for (std::size_t at = made.size() - 1; at > 0; --at) {
        CHECK(history.Current() == made[at]);
        REQUIRE(history.Undo());
    }
    CHECK(history.Current() == State{});
    CHECK_FALSE(history.Undo());
    CHECK_FALSE(history.Unsaved());
    while (history.Redo()) {}
    CHECK(history.Current() == made.back());
}

TEST_CASE("a drag is one step; the file's state is known by itself, also after another branch of steps") {
    History<int> history(0);
    history.BeginTransaction();
    history.Commit(1);
    history.Commit(2);
    CHECK(history.Current() == 2);
    CHECK(history.Unsaved());
    history.EndTransaction();
    history.MarkSaved(history.Last().number);
    REQUIRE(history.Undo());
    CHECK(history.Current() == 0);
    CHECK(history.Unsaved());
    history.Commit(5); // the saved state is not in the history any more
    CHECK(history.Unsaved());
    CHECK_FALSE(history.Redo());
    history.BeginTransaction();
    history.Commit(9);
    CHECK(history.Last().state == 5); // what a save takes while a drag goes on
    history.CancelTransaction();
    CHECK(history.Current() == 5);
    CHECK(History<int>(0, false).Unsaved());
}

TEST_CASE("a save that ends after other steps marks the one it took") {
    History<int> history(0);
    history.Commit(1);
    const auto taken = history.Last().number;
    history.Commit(2);
    history.MarkSaved(taken);
    CHECK(history.Unsaved());
    REQUIRE(history.Undo());
    CHECK_FALSE(history.Unsaved());
    // Another step in the place of the one taken is not it.
    REQUIRE(history.Undo());
    history.Commit(3);
    history.MarkSaved(taken);
    CHECK(history.Unsaved());
}
