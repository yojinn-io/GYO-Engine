// Undo, and saving: only what the game has checked and found right goes into its file (K-11, K-12, K-13, K-15).
#include "editor/foundation/History.hpp"
#include "editor/foundation/Saving.hpp"

#include "TestSupport.hpp"

#include <vector>

using namespace editor;
using namespace editor_tests;
namespace fs = std::filesystem;

namespace {

const std::string kScene = "scenes/town.json";
const std::string kOld = "{\"objects\": []}\n";
const std::string kMine = "{\"objects\": [1]}\n";
const std::string kTheirs = "{\"objects\": [2, 3]}\n";

CheckAnswer Clean() {
    return {{kScene}, {}};
}

Problem ErrorIn(const std::string& path) {
    return {.path = path, .message = Phrase{"check.game", {}}, .detail = "said"};
}

// A game's scene file and the editor's own folder beside it.
struct Fixture final {
    fs::path root;
    fs::path file;
    Workspace workspace;

    explicit Fixture(const std::string& name)
        : root(WorkFolder(name)), file(root / "game" / kScene), workspace(Utf8(root / "user"), "sample", Utf8(root / "game")) {
        WriteFile(file, kOld);
    }
    [[nodiscard]] SaveRequest Request(const FileVersion base = VersionOf(kOld)) const {
        return {kScene, Utf8(file), {kMine, base}};
    }
    [[nodiscard]] std::optional<Kept> Draft() const { return Need(workspace.Read(KeptKind::Draft, kScene)); }
};

} // namespace

TEST_CASE("what the game checked and found right goes into its file, and no draft is left") {
    const Fixture fixture("save-clean");
    // Another file's error, or one of no known file, is told and does not hold this one back.
    CheckAnswer answer = Clean();
    answer.problems = {ErrorIn("loot/loot.json"), ErrorIn("")};
    // A warning does not either.
    Problem warning = ErrorIn(kScene);
    warning.severity = Severity::Warning;
    const SaveOutcome outcome = Need(FinishSave(fixture.workspace, fixture.Request(), {warning}, answer));
    CHECK(outcome.state == SaveState::Saved);
    CHECK(ReadFile(fixture.file) == kMine);
    CHECK_FALSE(fixture.Draft().has_value());
    // The next save starts from the file as it now is.
    CHECK(outcome.base == Need(VersionOfFile(Utf8(fixture.file))));
}

TEST_CASE("with an error, or without the game's check, the game's file is not touched and the draft has the change") {
    const auto unanswered = [](const ErrorCode code) {
        return Result<CheckAnswer>(GYO::Engine::Base::Err(Error::Make(code, "none")));
    };
    struct Case final {
        const char* name;
        Problems own;
        Result<CheckAnswer> answer;
        const char* why;
    };
    const std::vector<Case> cases{
        {"own-error", {ErrorIn(kScene)}, Clean(), "save.draft_errors"},
        {"game-error", {}, CheckAnswer{{kScene}, {ErrorIn(kScene)}}, "save.draft_errors"},
        {"not-reached", {}, CheckAnswer{{}, {ErrorIn("loot/loot.json")}}, "save.draft_not_reached"},
        {"not-reached-unknown", {}, CheckAnswer{{}, {ErrorIn("")}}, "save.draft_not_reached_unknown"},
        {"not-built", {}, unanswered(ErrorCode::NotBuilt), "save.draft_not_built"},
        {"timed-out", {}, unanswered(ErrorCode::TimedOut), "save.draft_no_answer"},
    };
    for (const Case& one : cases) {
        CAPTURE(one.name);
        const Fixture fixture(std::string("save-draft-") + one.name);
        const SaveOutcome outcome = Need(FinishSave(fixture.workspace, fixture.Request(), one.own, one.answer));
        CHECK(outcome.state == SaveState::Draft);
        CHECK(outcome.why.word == one.why);
        CHECK(Words::Foundation().Has(one.why));
        CHECK(ReadFile(fixture.file) == kOld);
        const auto draft = fixture.Draft();
        REQUIRE(draft.has_value());
        CHECK(draft->text == kMine);
        CHECK(draft->base == VersionOf(kOld));
    }
}

TEST_CASE("when the file cannot be written the save fails and the draft is there") {
    const Fixture fixture("save-refused");
    // A file where the folder should be: nothing is there to compare with, and writing fails. That a failed rename
    // leaves the old file whole is WriteFileAtomically's, and its own tests'.
    SaveRequest request = fixture.Request(std::nullopt);
    request.file = Utf8(fixture.file / "below.json");
    const auto outcome = FinishSave(fixture.workspace, request, {}, Clean());
    REQUIRE_FALSE(outcome.has_value());
    CHECK(outcome.error().code == ErrorCode::WriteFailed);
    CHECK(ReadFile(fixture.file) == kOld);
    REQUIRE(fixture.Draft().has_value());
    CHECK(fixture.Draft()->text == kMine);
}

TEST_CASE("a file changed outside is not written over: while open, from a draft, from a backup") {
    for (const KeptKind from : {KeptKind::SetAside, KeptKind::Draft, KeptKind::Backup}) {
        const Fixture fixture("save-outside-" + std::to_string(static_cast<int>(from)));
        SaveRequest request = fixture.Request();
        if (from != KeptKind::SetAside) { // taken up again in another run
            REQUIRE(fixture.workspace.Keep(from, kScene, request.document).has_value());
            request.document = *Need(fixture.workspace.Read(from, kScene));
        }
        WriteFile(fixture.file, kTheirs);
        const SaveOutcome outcome = Need(FinishSave(fixture.workspace, request, {}, Clean()));
        CHECK(outcome.state == SaveState::ChangedOutside);
        CHECK(ReadFile(fixture.file) == kTheirs);
        CHECK(fixture.Draft()->text == kMine);
        // Choosing one's own version over the other: from the file as it now is.
        request.document.base = Need(VersionOfFile(request.file));
        CHECK(Need(FinishSave(fixture.workspace, request, {}, Clean())).state == SaveState::Saved);
        CHECK(ReadFile(fixture.file) == kMine);
    }
}

TEST_CASE("a file that was not there is made; one that appeared meanwhile is not written over") {
    const Fixture fixture("save-new");
    CHECK(Need(FinishSave(fixture.workspace, fixture.Request(std::nullopt), {}, Clean())).state == SaveState::ChangedOutside);
    fs::remove(fixture.file);
    CHECK(Need(FinishSave(fixture.workspace, fixture.Request(std::nullopt), {}, Clean())).state == SaveState::Saved);
    CHECK(ReadFile(fixture.file) == kMine);
}

TEST_CASE("two checkouts of a game keep their drafts apart; a kept file that is not one is an error") {
    const Workspace one("/user", "sample", "/a/game");
    const Workspace other("/user", "sample", "/b/game");
    CHECK(one.Folder() != other.Folder());
    CHECK(one.Folder() == Workspace("/user", "sample", "/a/game").Folder());
    const Fixture fixture("save-kept-broken");
    WriteFile(fixture.workspace.PathOf(KeptKind::Draft, kScene), "{");
    CHECK_FALSE(fixture.workspace.Read(KeptKind::Draft, kScene).has_value());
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
    history.MarkSaved();
    REQUIRE(history.Undo());
    CHECK(history.Current() == 0);
    CHECK(history.Unsaved());
    history.Commit(5); // the saved state is not in the history any more
    CHECK(history.Unsaved());
    CHECK_FALSE(history.Redo());
    history.BeginTransaction();
    history.Commit(9);
    history.CancelTransaction();
    CHECK(history.Current() == 5);
    CHECK(History<int>(0, false).Unsaved());
}
