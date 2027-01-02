// The objects of a map: the scene file kept as it was written, ids, where things fit, the steps back, and the
// operations the command line and the window share (K-9, K-10, K-14, K-15, K-16).
#include "editor/data/SaveAll.hpp"
#include "editor/foundation/JsonRead.hpp"
#include "editor/level/Operations.hpp"
#include "editor/level/Spawns.hpp"

#include "TownMap.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <memory>
#include <numbers>
#include <sstream>
#include <thread>
#include <vector>

using namespace editor;
using namespace editor::level;
using namespace editor_tests;
namespace fs = std::filesystem;
namespace Math = GYO::Engine::Math;

namespace {

constexpr double kQuarter = std::numbers::pi / 2;
Session Open(const fs::path& root) {
    Session session = Need(OpenSession(ProjectFolder(root), "town", Utf8(root / "user"), &data::PlanSave));
    session.ask = [](const std::vector<Candidate>& asked) {
        CheckAnswer answer;
        for (const Candidate& one : asked) answer.checked.push_back(one.path);
        return Result<CheckAnswer>(answer);
    };
    return session;
}

SaveState Save(Session& session) {
    REQUIRE(Need(Operations().CallText(session, op::kSave, "{}")).has_value());
    while (session.Waiting()) {
        session.Poll({});
        std::this_thread::yield();
    }
    return Need(*session.saved).state;
}

std::string FileText(const fs::path& root) { return ReadFile(ContentFolder(root) / kPath); }

std::vector<std::string> LinesNotIn(const std::string& text, const std::string& other) {
    std::vector<std::string> lines;
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);) {
        if (other.find(line) == std::string::npos) lines.push_back(line);
    }
    return lines;
}

std::string Data(const Level& level, const std::uint64_t id) {
    const auto object = level.Objects().Find(id);
    REQUIRE(object != nullptr);
    return object->Text();
}

const Kind& KindOf(const Level& level, const std::string_view name) {
    const Kind* kind = level.Game().description.FindKind(name);
    REQUIRE(kind != nullptr);
    return *kind;
}

} // namespace

TEST_CASE("saved without a change the file is the same; a moved thing changes its own line and nothing else") {
    const auto root = MakeTown("level-lines");
    Session session = Open(root);
    CHECK(Save(session) == SaveState::Saved);
    CHECK(FileText(root) == kScene);
    REQUIRE(session.level.Move(801, {{2.5, 1, 3}, {}}).has_value());
    CHECK(Save(session) == SaveState::Saved);
    // Numbers that did not change, and members the editor does not know, are as they were.
    const std::string moved = FileText(root);
    CHECK(LinesNotIn(moved, kScene) == std::vector<std::string>{
        R"(    {"id": 801, "set": "chests", "data": {"at": [2.5, 1.0, 3.0], "yaw": 0.0, "size": [1.0, 0.6, 0.6], "color": [0.45, 0.32, 0.18], "slots": 12, "later": 1e2, "table": "crate"}, "on": ["open"]},)"});
    CHECK(LinesNotIn(kScene, moved).size() == 1);
    // Back where it was, by its value: not a change of how it was written before.
    REQUIRE(session.level.Move(803, {{2, 1, 5}, 0.0}).has_value());
    CHECK(Need(session.level.Written()).text == moved);
    CHECK(session.level.WhereKept() == KeptIn::File);
}

TEST_CASE("a file laid out in another way is not touched until something changes") {
    const auto root = MakeTown("level-layout");
    const std::string other = R"({"version":1, "objects":[ {"id":801,"set":"portals","data":{}} ]})";
    WriteFile(ContentFolder(root) / kPath, other);
    Session session = Open(root);
    CHECK(Save(session) == SaveState::Saved);
    CHECK(FileText(root) == other);
    REQUIRE(session.level.Remove(801).has_value());
    CHECK(Need(session.level.Written()).text == "{\n  \"version\": 1,\n  \"last_ids\": {\n    \"portals\": 801\n  },\n  \"objects\": []\n}\n");
}

TEST_CASE("a scene the game would not read either does not open") {
    for (const std::string objects : {R"({"id": 0, "set": "a", "data": {}})", R"({"id": 100000, "set": "a", "data": {}})",
                                      R"({"id": 1, "set": "a", "data": {}}, {"id": 1, "set": "b", "data": {}})",
                                      R"({"id": 1, "set": "a", "data": []})", R"({"id": 1, "data": {}})"}) {
        CAPTURE(objects);
        CHECK_FALSE(SceneFile::Read(R"({"version": 1, "objects": [)" + objects + "]}").has_value());
    }
    CHECK_FALSE(SceneFile::Read(R"({"version": 2, "objects": []})").has_value());
    CHECK(SceneFile::Read(R"({"version": 1, "objects": []})").has_value());
}

TEST_CASE("an id once in the game's file is not given again: the largest removed, another kind's, one saved and undone") {
    const auto root = MakeTown("level-ids");
    Session session = Open(root);
    Level& level = session.level;
    const Placement free{{2, 1, 12}, 0.0};
    // One never saved gives its id back.
    CHECK(Need(level.Add("chests", free)) == 805); // 804 is an extract
    REQUIRE(level.Undo());
    // Removed below the largest of its kind: nothing to remember.
    REQUIRE(level.Remove(801).has_value());
    CHECK(Need(level.Written()).text.find("last_ids") == std::string::npos);
    REQUIRE(level.Remove(804).has_value());
    REQUIRE(level.Remove(803).has_value());
    CHECK(Save(session) == SaveState::Saved);
    CHECK(FileText(root).find("\"last_ids\": {\n    \"chests\": 803,\n    \"extracts\": 804\n  },\n  \"objects\"") != std::string::npos);

    Session again = Open(root);
    CHECK(Need(again.level.Add("chests", free)) == 805);
    CHECK(Save(again) == SaveState::Saved);
    REQUIRE(again.level.Undo());
    CHECK(Save(again) == SaveState::Saved);
    CHECK(Need(Open(root).level.Add("chests", free)) == 806);
}

TEST_CASE("an id on its way to the game's file is not given to another thing meanwhile") {
    Session session = Open(MakeTown("level-id-on-its-way"));
    CHECK(Need(session.level.Add("chests", {{2, 1, 12}, 0.0})) == 805);
    REQUIRE(Need(Operations().CallText(session, op::kSave, "{}")).has_value());
    REQUIRE(session.level.Undo());
    CHECK(Need(session.level.Add("chests", {{2, 1, 12}, 0.0})) == 806);
}

TEST_CASE("there is an end to the ids") {
    const auto root = MakeTown("level-last-id");
    WriteFile(ContentFolder(root) / kPath, R"({"version": 1, "last_ids": {"chests": 99998}, "objects": []})");
    Session session = Open(root);
    CHECK(Need(session.level.Add("chests", {{2, 1, 3}, 0.0})) == 99999);
    const auto none = session.level.Add("chests", {{2, 1, 5}, 0.0});
    REQUIRE_FALSE(none.has_value());
    CHECK(none.error().code == ErrorCode::CannotPlace);
}

TEST_CASE("a draft is taken up again, and the ids it gave were never the game's") {
    const auto root = MakeTown("level-draft");
    Session session = Open(root);
    CHECK(Need(session.level.Add("chests", {{2, 1, 12}, 0.0})) == 805);
    REQUIRE(session.level.Set(805, "slots", "99").has_value());
    CHECK(Save(session) == SaveState::Draft); // the game had nothing against it; the description does
    CHECK(session.level.WhereKept() == KeptIn::Draft);
    CHECK(FileText(root) == kScene);

    Session again = Open(root);
    CHECK(again.level.WhereKept() == KeptIn::Draft);
    CHECK_FALSE(again.level.ChangedOutside());
    REQUIRE(again.level.Remove(805).has_value());
    CHECK(Need(again.level.Written()).text.find("last_ids") == std::string::npos);
    CHECK(Need(again.level.Add("chests", {{2, 1, 12}, 0.0})) == 805);
    CHECK(Save(again) == SaveState::Saved);
    CHECK(Open(root).level.WhereKept() == KeptIn::File);
}

TEST_CASE("a draft taken back is gone once saved, and one that says nothing new is not taken up") {
    const auto root = MakeTown("level-draft-back");
    Session session = Open(root);
    const PendingSave::Ask notBuilt = [](const std::vector<Candidate>&) -> Result<CheckAnswer> {
        return GYO::Engine::Base::Err(Error::Make(ErrorCode::NotBuilt, "no build"));
    };
    session.ask = notBuilt;
    REQUIRE(session.level.Remove(804).has_value());
    CHECK(Save(session) == SaveState::Draft);
    REQUIRE(session.level.Undo());
    CHECK(session.level.WhereKept() == KeptIn::Nowhere); // the draft would come back
    CHECK(Save(session) == SaveState::Saved);            // nothing to ask the game about
    CHECK(session.checked != session.level.StepNumber()); // and it was not asked
    CHECK(session.level.WhereKept() == KeptIn::File);
    CHECK(Open(root).level.Objects().Find(804) != nullptr);

    // A save that wrote the file and did not get to drop its draft; and a draft that never said anything of its own.
    const Workspace workspace(Utf8(root / "user"), "object_fps_pvp", session.level.Game().folder, Utf8(ContentFolder(root)));
    const std::string old = R"({"version": 1, "objects": []})";
    REQUIRE(workspace.Keep(KeptKind::Draft, kPath, {kScene, VersionOf(old)}).has_value());
    Session clean = Open(root);
    CHECK(clean.level.WhereKept() == KeptIn::File);
    WriteFile(ContentFolder(root) / kPath, old);
    CHECK(Open(root).level.WhereKept() == KeptIn::File); // it is not a draft again once the file is taken back
    WriteFile(ContentFolder(root) / kPath, kScene);
    REQUIRE(workspace.Keep(KeptKind::Draft, kPath, {old, VersionOf(old)}).has_value());
    CHECK(Open(root).level.WhereKept() == KeptIn::File);

    // One made elsewhere since is not this one's to drop.
    REQUIRE(workspace.Keep(KeptKind::Draft, kPath, {old, VersionOf(kScene)}).has_value());
    CHECK(Save(clean) == SaveState::Saved);
    CHECK(Need(workspace.Read(KeptKind::Draft, kPath)).has_value());
}

TEST_CASE("a draft taken up again does not go over what others changed in the file since") {
    const auto root = MakeTown("level-draft-outside");
    Session session = Open(root);
    REQUIRE(session.level.Set(801, "slots", "99").has_value());
    CHECK(Save(session) == SaveState::Draft);
    std::string theirs = kScene;
    theirs.replace(theirs.find("\"hand\""), 6, "\"pull\"");
    WriteFile(ContentFolder(root) / kPath, theirs);
    Session again = Open(root);
    REQUIRE(again.level.Set(801, "slots", "6").has_value());
    CHECK(Save(again) == SaveState::ChangedOutside);
    CHECK(FileText(root) == theirs);
    // Nor does one that was open meanwhile say it is in the file, once it has gone over the draft kept since.
    REQUIRE(session.level.Undo());
    REQUIRE(session.level.KeepMine().has_value());
    CHECK(Save(session) == SaveState::ChangedOutside);

    // A file that is not there to be read: what was typed is in the draft.
    REQUIRE(session.level.Set(801, "slots", "7").has_value());
    fs::remove(ContentFolder(root) / kPath);
    fs::create_directory(ContentFolder(root) / kPath);
    REQUIRE(Need(Operations().CallText(session, op::kSave, "{}")).has_value());
    CHECK(ReadFile(session.level.DraftPath()).find("slots") != std::string::npos);
    CHECK(session.level.WhereKept() == KeptIn::Draft);
}

std::string AsideText(const Level& level) {
    const auto kept = GYO::Engine::Json::Parse(ReadFile(level.AsidePath()));
    REQUIRE(kept.has_value());
    return std::string(*kept->Root().AsObject()->Find("text")->AsString());
}

using Texts = std::vector<std::string>;

// Of the map, in the order they were begun in.
Texts Backups(const Workspace& workspace) {
    Texts texts;
    for (const std::string& name : workspace.AllOf(KeptKind::Backup, kPath)) texts.push_back(Need(workspace.Read(KeptKind::Backup, name))->text);
    return texts;
}

TEST_CASE("another's version is found while a map is open, and how it differs") {
    const auto root = MakeTown("level-outside");
    const auto file = ContentFolder(root) / kPath;
    const Workspace workspace(Utf8(root / "user"), "object_fps_pvp", Need(OpenProject(ProjectFolder(root))).folder, Utf8(ContentFolder(root)));
    Session session = Open(root);
    const auto look = [&] { return session.level.LookOutside(); };
    CHECK_FALSE(Need(look()).has_value());
    REQUIRE(session.level.Remove(804).has_value());
    REQUIRE(session.level.Set(803, "slots", "9").has_value());
    CHECK_FALSE(Need(look()).has_value()); // what is mine is not another's
    std::string theirs = kScene;
    theirs.replace(theirs.find("\"id\": 801"), 9, "\"id\": 811");
    WriteFile(file, theirs);
    const auto found = Need(look());
    REQUIRE(found.has_value());
    CHECK_FALSE(found->isDraft);
    using Is = Difference::Is;
    std::vector<std::pair<std::uint64_t, Is>> all;
    for (const Difference& one : DifferencesOf(session.level.Objects(), found->things)) all.emplace_back(one.thing->Id(), one.is);
    CHECK(all == std::vector<std::pair<std::uint64_t, Is>>{{801, Is::OnlyMine}, {803, Is::Other}, {811, Is::OnlyTheirs}, {804, Is::OnlyTheirs}});
    // A draft of another's comes before the file, as in a save.
    REQUIRE(workspace.Keep(KeptKind::Draft, kPath, {R"({"version": 1, "objects": []})", VersionOf(kScene)}).has_value());
    const auto draft = Need(look());
    REQUIRE(draft.has_value());
    CHECK(draft->isDraft);
    CHECK(draft->things.objects.empty());
    REQUIRE(workspace.Drop(KeptKind::Draft, kPath).has_value());
    WriteFile(file, "<<<<<<<");
    CHECK(look().error().code == ErrorCode::InvalidFormat);
    fs::remove(file);
    CHECK(look().error().code == ErrorCode::ReadFailed);
}

TEST_CASE("a draft that is not there any more keeps nothing") {
    const auto root = MakeTown("level-draft-gone");
    const Workspace workspace(Utf8(root / "user"), "object_fps_pvp", Need(OpenProject(ProjectFolder(root))).folder, Utf8(ContentFolder(root)));
    for (const bool isGone : {true, false}) {
        Session session = Open(root);
        REQUIRE(session.level.Set(801, "slots", "99").has_value());
        REQUIRE(Save(session) == SaveState::Draft);
        CHECK_FALSE(Need(session.level.LookOutside()).has_value()); // it is there
        CHECK(session.level.WhereKept() == KeptIn::Draft);
        if (isGone) REQUIRE(workspace.Drop(KeptKind::Draft, kPath).has_value());
        else REQUIRE(workspace.Keep(KeptKind::Draft, kPath, {R"({"version": 1, "objects": []})", VersionOf(kScene)}).has_value());
        CHECK(Need(session.level.LookOutside()).has_value() != isGone);
        CHECK(session.level.WhereKept() == KeptIn::Nowhere); // to close now asks
    }
}

TEST_CASE("a file that says what is here is no other version, and what is here is saved") {
    const auto root = MakeTown("level-same");
    const Workspace workspace(Utf8(root / "user"), "object_fps_pvp", Need(OpenProject(ProjectFolder(root))).folder, Utf8(ContentFolder(root)));
    Session session = Open(root);
    REQUIRE(session.level.Set(801, "slots", "99").has_value());
    REQUIRE(Save(session) == SaveState::Draft);
    // As the command line saves the draft.
    WriteFile(ContentFolder(root) / kPath, Need(workspace.Read(KeptKind::Draft, kPath))->text);
    REQUIRE(workspace.Drop(KeptKind::Draft, kPath).has_value());
    CHECK_FALSE(Need(session.level.LookOutside()).has_value());
    CHECK(session.level.WhereKept() == KeptIn::File);
    CHECK_FALSE(session.level.ChangedOutside());
    REQUIRE(session.level.Undo());
    CHECK(session.level.WhereKept() == KeptIn::Nowhere);
}

TEST_CASE("another's version is not written over: one is chosen, and the other is set aside") {
    const auto root = MakeTown("level-two-versions");
    const Workspace workspace(Utf8(root / "user"), "object_fps_pvp", Need(OpenProject(ProjectFolder(root))).folder, Utf8(ContentFolder(root)));
    std::string theirs = kScene;
    theirs.replace(theirs.find("\"slots\": 6"), 10, "\"slots\": 7");
    const auto refused = [](Session& session) {
        const auto saved = Need(Operations().CallText(session, op::kSave, "{}"));
        return !saved && saved.error().code == ErrorCode::ChangedOutside;
    };
    // A draft, as the command line leaves one.
    Session session = Open(root);
    REQUIRE(session.level.Set(801, "slots", "5").has_value());
    REQUIRE(workspace.Keep(KeptKind::Draft, kPath, {theirs, VersionOf(kScene)}).has_value());
    CHECK(refused(session));
    CHECK(Need(workspace.Read(KeptKind::Draft, kPath))->text == theirs);
    CHECK(session.level.WhereKept() == KeptIn::Nowhere);
    const std::string mine = Need(session.level.Written()).text;
    const Level taken = Need(session.level.TakeTheirs());
    CHECK(AsideText(taken) == mine);
    CHECK(taken.WhereKept() == KeptIn::Draft);
    CHECK(Need(taken.Written()).text == theirs);
    REQUIRE(session.level.KeepMine().has_value());
    CHECK(AsideText(session.level) == theirs);
    const std::string first = session.level.AsidePath();
    CHECK(session.level.WhereKept() == KeptIn::Nowhere);
    CHECK(Save(session) == SaveState::Saved);
    CHECK(FileText(root) == mine);

    // The game's file, where they used an id that is gone since.
    theirs = mine;
    theirs.replace(theirs.rfind("\n}"), 2, ",\n  \"last_ids\": {\"chests\": 809}\n}");
    REQUIRE(session.level.Remove(804).has_value());
    WriteFile(ContentFolder(root) / kPath, theirs);
    CHECK(Save(session) == SaveState::ChangedOutside);
    CHECK(session.level.WhereKept() == KeptIn::Draft);
    const Level again = Need(session.level.TakeTheirs());
    CHECK(Need(again.Written()).text == theirs);
    CHECK(again.WhereKept() == KeptIn::File);
    CHECK(Open(root).level.WhereKept() == KeptIn::File); // the draft is gone
    REQUIRE(session.level.KeepMine().has_value());
    CHECK(AsideText(session.level) == theirs);
    CHECK(session.level.AsidePath() != first); // which is still there
    CHECK_FALSE(ReadFile(first).empty());
    CHECK(Need(session.level.Add("chests", {{2, 1, 12}, 0.0})) == 810);
    // Also when the file has gone back to one of before.
    REQUIRE(session.level.Undo());
    WriteFile(ContentFolder(root) / kPath, kScene);
    REQUIRE(session.level.KeepMine().has_value());
    CHECK(Need(session.level.Add("chests", {{2, 1, 12}, 0.0})) == 810);
    CHECK(Save(session) == SaveState::Saved);
    CHECK(FileText(root).find("\"id\": 804") == std::string::npos);
    // A draft that nothing is changed in names those that were used since it was made.
    REQUIRE(workspace.Keep(KeptKind::Draft, kPath, {mine, VersionOf(kScene)}).has_value());
    WriteFile(ContentFolder(root) / kPath, theirs);
    CHECK(Need(Open(root).level.Written()).text.find("\"chests\": 809") != std::string::npos);
}

TEST_CASE("when theirs cannot be read, mine is still the draft") {
    const auto root = MakeTown("level-theirs-broken");
    Session session = Open(root);
    REQUIRE(session.level.Remove(804).has_value());
    WriteFile(ContentFolder(root) / kPath, "<<<<<<<");
    CHECK(Save(session) == SaveState::ChangedOutside);
    CHECK_FALSE(session.level.TakeTheirs().has_value());
    CHECK(session.level.WhereKept() == KeptIn::Draft);
    WriteFile(ContentFolder(root) / kPath, kScene);
    CHECK(Open(root).level.Objects().Find(804) == nullptr);
}

TEST_CASE("what is kept nowhere has a backup every two minutes, and none once it is kept or given up") {
    using namespace std::chrono_literals;
    const auto root = MakeTown("level-backup");
    const Workspace workspace(Utf8(root / "user"), "object_fps_pvp", Need(OpenProject(ProjectFolder(root))).folder, Utf8(ContentFolder(root)));
    const auto backup = [&] {
        const auto names = workspace.AllOf(KeptKind::Backup, kPath);
        REQUIRE(names.size() < 2);
        return names.empty() ? std::nullopt : Need(workspace.Read(KeptKind::Backup, names.front()));
    };
    Session session = Open(root);
    Level& level = session.level;
    const auto at = [&](const std::chrono::seconds time) { REQUIRE(level.BackUp(Session::Clock::time_point(time)).has_value()); };
    at(0s);
    at(500s);
    CHECK_FALSE(backup().has_value());
    REQUIRE(level.Set(801, "slots", "5").has_value());
    at(501s);
    at(620s);
    CHECK_FALSE(backup().has_value());
    at(621s);
    CHECK(backup()->text == Need(level.Written()).text);
    CHECK(backup()->base == VersionOf(kScene));
    const std::string first = backup()->text;
    REQUIRE(level.Set(801, "slots", "6").has_value());
    at(740s);
    CHECK(backup()->text == first);
    at(741s);
    CHECK(backup()->text == Need(level.Written()).text);
    // Taken back to what the file has, saved, or given up.
    REQUIRE(level.Undo());
    REQUIRE(level.Undo());
    at(742s);
    CHECK_FALSE(backup().has_value());
    REQUIRE(level.Redo());
    at(743s);
    at(862s);
    CHECK_FALSE(backup().has_value()); // two minutes of its own
    at(863s);
    CHECK(backup().has_value());
    level.DropBackup();
    CHECK_FALSE(backup().has_value());
    at(983s);
    REQUIRE(backup().has_value());
    CHECK(Save(session) == SaveState::Saved);
    at(984s);
    CHECK_FALSE(backup().has_value());
}

TEST_CASE("a backup that was left takes the place of what is open, or is set aside, and nothing is lost by either") {
    const auto root = MakeTown("level-left");
    const Workspace workspace(Utf8(root / "user"), "object_fps_pvp", Need(OpenProject(ProjectFolder(root))).folder, Utf8(ContentFolder(root)));
    const auto with = [](const std::string& slots) {
        std::string text = kScene;
        return text.replace(text.find("\"slots\": 6"), 10, "\"slots\": " + slots);
    };
    const std::string left = with("7");
    const auto leave = [&](const std::string& text) {
        REQUIRE(workspace.Keep(KeptKind::Backup, Workspace::OneMoreOf(kPath), {text, VersionOf(kScene)}).has_value());
    };
    const auto wait = [](Level& level) {
        for (const int minute : {0, 2, 4}) REQUIRE(level.BackUp(Session::Clock::time_point(std::chrono::minutes(minute))).has_value());
    };
    leave(left);
    {
        Session session = Open(root);
        Level& level = session.level;
        REQUIRE(level.HasLeft());
        CHECK(level.WhereKept() == KeptIn::File);
        // What is done before one has answered has a backup of its own, and is not lost by the answer.
        REQUIRE(level.Remove(804).has_value());
        const std::string mine = Need(level.Written()).text;
        wait(level);
        CHECK(Backups(workspace).size() == 2);
        // Not while a save goes on.
        REQUIRE(Need(Operations().CallText(session, op::kSave, "{}")).has_value());
        CHECK(level.TakeUpLeft().error().code == ErrorCode::Busy);
        while (level.Saving()) session.Poll({});
        REQUIRE(level.Undo());
        REQUIRE(level.Remove(801).has_value());
        const std::string later = Need(level.Written()).text;
        REQUIRE(level.TakeUpLeft().has_value());
        CHECK_FALSE(level.HasLeft());
        CHECK(Need(level.Written()).text == left);
        CHECK_FALSE(level.CanUndo());
        CHECK(level.WhereKept() == KeptIn::Nowhere);
        CHECK(AsideText(level) == later);
        CHECK(Backups(workspace) == Texts{left}); // for another crash
        CHECK(level.IsBackedUp());
        // The game's file is another by now: it has mine.
        CHECK(Save(session) == SaveState::ChangedOutside);
        CHECK(FileText(root) == mine);
        REQUIRE(level.KeepMine().has_value());
        CHECK(Save(session) == SaveState::Saved);
        CHECK(FileText(root) == left);
        wait(level);
        CHECK(Backups(workspace).empty());
    }
    // From a draft: it is set aside, and the next save goes over it.
    WriteFile(ContentFolder(root) / kPath, kScene);
    REQUIRE(workspace.Keep(KeptKind::Draft, kPath, {with("8"), VersionOf(kScene)}).has_value());
    leave(left);
    {
        Session session = Open(root);
        REQUIRE(session.level.WhereKept() == KeptIn::Draft);
        REQUIRE(session.level.TakeUpLeft().has_value());
        CHECK(session.level.WhereKept() == KeptIn::Nowhere);
        CHECK(AsideText(session.level) == with("8"));
        CHECK(Need(session.level.Written()).text == left);
        CHECK(Save(session) == SaveState::Saved);
        CHECK(FileText(root) == left);
        session.level.DropBackup();
    }
    // One after the other; what the file has needs no copy.
    WriteFile(ContentFolder(root) / kPath, kScene);
    leave(left);
    leave(with("9"));
    {
        Session session = Open(root);
        REQUIRE(session.level.TakeUpLeft().has_value());
        CHECK(session.level.AsidePath().empty());
        REQUIRE(session.level.HasLeft());
        REQUIRE(session.level.SetLeftAside().has_value());
        CHECK_FALSE(session.level.HasLeft());
        CHECK(AsideText(session.level) == with("9"));
        CHECK(Need(session.level.Written()).text == left);
        CHECK(Backups(workspace) == Texts{left});
        // Mine is given up for theirs: its backup is none that was left.
        CHECK_FALSE(Need(session.level.TakeTheirs()).HasLeft());
        CHECK(Backups(workspace).empty());
    }
    // The window it is of went on until one answered: what goes is the last of it, and nothing it had is lost.
    for (const bool takes : {true, false}) {
        WriteFile(ContentFolder(root) / kPath, kScene);
        leave(left);
        Session session = Open(root);
        const auto names = workspace.AllOf(KeptKind::Backup, kPath);
        REQUIRE(names.size() == 1);
        REQUIRE(workspace.Keep(KeptKind::Backup, names.front(), {with("10"), VersionOf(kScene)}).has_value());
        REQUIRE((takes ? session.level.TakeUpLeft() : session.level.SetLeftAside()).has_value());
        CHECK((takes ? Need(session.level.Written()).text : AsideText(session.level)) == with("10"));
        CHECK_FALSE(session.level.HasLeft());
        session.level.DropBackup();
        CHECK(Backups(workspace).empty());
        // What cannot be read by now stays as it is.
        leave(left);
        Session other = Open(root);
        const std::string path = workspace.PathOf(KeptKind::Backup, workspace.AllOf(KeptKind::Backup, kPath).front());
        WriteFile(path, "<<<<<<<");
        CHECK_FALSE((takes ? other.level.TakeUpLeft() : other.level.SetLeftAside()).has_value());
        CHECK(ReadFile(path) == "<<<<<<<");
        CHECK(other.level.HasLeft());
        fs::remove(path);
    }
    // One that has what is open, or no change of its own, says nothing and goes; one that cannot be read stays.
    WriteFile(ContentFolder(root) / kPath, left);
    leave(left);
    leave(kScene);
    const std::string broken = workspace.PathOf(KeptKind::Backup, kPath + ".0.json");
    WriteFile(broken, "<<<<<<<");
    WriteFile(broken + ".tmp.1.2", "<<<<<<<"); // while it is written
    const Session session = Open(root);
    CHECK_FALSE(session.level.HasLeft());
    CHECK(session.level.UnreadBackups() == Texts{broken});
    CHECK(workspace.AllOf(KeptKind::Backup, kPath) == Texts{kPath + ".0.json"});
}

TEST_CASE("two editors of one map do not lose each other's backup") {
    const auto root = MakeTown("level-two-backups");
    const Workspace workspace(Utf8(root / "user"), "object_fps_pvp", Need(OpenProject(ProjectFolder(root))).folder, Utf8(ContentFolder(root)));
    const auto after = [](Level& level, const int minutes) {
        REQUIRE(level.BackUp(Session::Clock::time_point(std::chrono::minutes(minutes))).has_value());
    };
    const auto textOf = [](const Level& level) { return Need(level.Written()).text; };
    Session one = Open(root);
    Session other = Open(root);
    REQUIRE(one.level.Set(801, "slots", "5").has_value());
    REQUIRE(other.level.Set(803, "slots", "9").has_value());
    for (const int minutes : {0, 2}) {
        after(one.level, minutes);
        after(other.level, minutes);
    }
    CHECK(Backups(workspace) == Texts{textOf(one.level), textOf(other.level)});
    // One that is given up, saved or left for theirs takes its own away and no other.
    one.level.DropBackup();
    CHECK(Backups(workspace) == Texts{textOf(other.level)});

    // Opened while the other has one, and taken up: the other, which is still there, writes its own again.
    Session late = Open(root);
    REQUIRE(late.level.TakeUpLeft().has_value());
    CHECK(Backups(workspace).size() == 1);
    after(other.level, 4);
    CHECK(Backups(workspace).size() == 2);
    late.level.DropBackup();
    CHECK(Backups(workspace) == Texts{textOf(other.level)});
}

TEST_CASE("a backup that cannot be written is said until one can") {
    const auto root = MakeTown("level-no-backup");
    const Workspace workspace(Utf8(root / "user"), "object_fps_pvp", Need(OpenProject(ProjectFolder(root))).folder, Utf8(ContentFolder(root)));
    WriteFile(workspace.Folder() + "/backups", "no folder");
    Level level = Open(root).level;
    CHECK(level.IsBackedUp());
    REQUIRE(level.Remove(804).has_value());
    const auto after = [&](const int minutes) { return level.BackUp(Session::Clock::time_point(std::chrono::minutes(minutes))).has_value(); };
    CHECK(after(0));
    CHECK_FALSE(after(2));
    CHECK_FALSE(level.IsBackedUp());
    fs::remove(workspace.Folder() + "/backups");
    CHECK(after(3)); // it is not tried at every frame
    CHECK_FALSE(level.IsBackedUp());
    CHECK(after(4));
    CHECK(level.IsBackedUp());
}

TEST_CASE("copies of several things have an id each, and a place that is given back is not written anew") {
    const auto root = MakeTown("level-copies");
    const Level level = Open(root).level;
    const auto copies = Need(level.CopiesOf(std::array<std::uint64_t, 3>{801, 804, 803}));
    REQUIRE(copies.size() == 3);
    CHECK(copies[0]->Id() == 805);
    CHECK(copies[1]->Id() == 806);
    CHECK(copies[2]->Id() == 807);
    CHECK(copies[2]->Text().find("rare") != std::string::npos);
    CHECK_FALSE(level.CopiesOf(std::array<std::uint64_t, 2>{801, 5}).has_value());
    const auto object = Need(SceneObject::Read(R"({"id": 801, "set": "chests", "data": {"at": [2.000049, 1, 3], "yaw": 3.14159265, "size": [1, 1, 1]}})", ""));
    auto place = *PlaceOf(KindOf(level, "chests"), object->Data());
    CHECK(Need(level.PutAt(*object, place))->Text() == object->Text());
    *place.yaw += 1;
    CHECK(Need(level.PutAt(*object, place))->Text().find("[2.000049,1,3],\"yaw\":4.1415927") != std::string::npos);
}

TEST_CASE("a check that ends after a later save has nothing to say") {
    const auto root = MakeTown("level-late-check");
    Session session = Open(root);
    const auto answering = [](const std::string& detail) { return CheckAnswer{{kPath}, {{.path = kPath, .detail = detail}}}; };
    const auto end = std::make_shared<std::atomic<bool>>(false);
    session.ask = [=](const std::vector<Candidate>&) -> Result<CheckAnswer> {
        while (!*end) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        return answering("before");
    };
    REQUIRE(Need(Operations().CallText(session, op::kCheck, "{}")).has_value());
    REQUIRE(session.level.Remove(804).has_value());
    session.ask = [=](const std::vector<Candidate>&) -> Result<CheckAnswer> { return answering("after"); };
    REQUIRE(Need(Operations().CallText(session, op::kSave, "{}")).has_value());
    while (session.level.Saving()) session.Poll(Session::Clock::now());
    *end = true;
    while (session.Waiting()) session.Poll(Session::Clock::now());
    CHECK_FALSE(session.answer.has_value());
    CHECK(session.checked == session.level.StepNumber());
}

TEST_CASE("any run of changes goes all the way back, and forward again") {
    const auto root = MakeTown("level-undo");
    Session session = Open(root);
    Level& level = session.level;
    for (int round = 0; round < 6; ++round) {
        const double z = 11 + round * 0.5;
        const auto id = Need(level.Add("chests", {{1, 1, z}, 0.0}));
        REQUIRE(level.Move(id, {{3, 1, z}, 1.0}).has_value());
        REQUIRE(level.Set(id, "slots", std::to_string(round + 1)).has_value());
        REQUIRE(Need(level.Copy(id, {{5, 1, z}, {}})) == id + 1);
        REQUIRE(level.Remove(id).has_value());
    }
    const std::string end = Need(level.Written()).text;
    while (level.Undo()) {}
    CHECK(Need(level.Written()).text == kScene);
    CHECK(level.WhereKept() == KeptIn::File);
    while (level.Redo()) {}
    CHECK(Need(level.Written()).text == end);
    // Several at once, or a drag: one step. A save meanwhile takes what was before it.
    level.BeginDrag();
    REQUIRE(level.Move(801, {{3, 1, 3}, {}}).has_value());
    REQUIRE(level.Move(803, {{3, 1, 5}, {}}).has_value());
    CHECK(Save(session) == SaveState::Saved);
    CHECK(FileText(root) == end);
    level.EndDrag();
    CHECK(level.WhereKept() == KeptIn::Nowhere);
    REQUIRE(level.Undo());
    CHECK(Need(level.Written()).text == end);
    // A quarter turn and back is no change, and a place is written to a tenth of a millimetre.
    REQUIRE(level.Move(801, {{2.00004, 1, 3}, kQuarter}).has_value());
    CHECK(Data(level, 801).find(R"("at":[2.0,1,3.0],"yaw":1.5707963,)") != std::string::npos);
    REQUIRE(level.Move(801, {{2, 1, 3}, -1e-9}).has_value()); // 0.0, not -0.0
    CHECK(Need(level.Written()).text == end);
}

TEST_CASE("half in a wall or in the ground a thing is not placed; flush with a wall and on the ground it is") {
    const auto root = MakeTown("level-fits");
    Session session = Open(root);
    Level& level = session.level;
    const auto refused = [&](const Placement& place) {
        const std::size_t before = level.Objects().objects.size();
        const auto added = level.Add("chests", place);
        const auto moved = level.Move(801, place);
        const auto copied = level.Copy(801, place);
        CHECK(level.Objects().objects.size() == before);
        return !added && added.error().code == ErrorCode::CannotPlace && !moved && !copied;
    };
    CHECK(refused({{6, 1, 9}, -kQuarter}));    // half of it in the wall
    CHECK(refused({{5.71, 1, 9}, -kQuarter})); // a centimetre
    CHECK(refused({{5.5, 1, 9}, 0.7}));        // turned, a corner of it
    CHECK(refused({{2, 0.9, 9}, 0.0}));        // in the ground
    CHECK(refused({{1e305, 1, 9}, 0.0}));      // no number a file can have
    CHECK(refused({{2, 1, 9}, 1e302}));
    CHECK(level.Objects().Find(801)->Text().find("[2.0,1,3.0]") != std::string::npos);
    CHECK(Need(level.Add("chests", {{5.7, 1, 9}, -kQuarter})) == 805);
    CHECK(Data(level, 805).find(R"("at":[5.7,1.0,9.0],"yaw":-1.5707963,)") != std::string::npos);
    CHECK(level.Check().empty());
    // A value that puts it there is a warning: the game can read it.
    REQUIRE(level.Set(805, "size", "[1.0, 0.6, 1.0]").has_value());
    const Problems problems = level.Check();
    REQUIRE(problems.size() == 1);
    CHECK(problems[0].severity == Severity::Warning);
    CHECK(problems[0].object == 805);
    CHECK(AllWords().Has(std::get<Phrase>(problems[0].message).word));
    CHECK(Save(session) == SaveState::Saved);

    const auto said = [&](const Three& at) {
        REQUIRE(level.Move(805, {at, 0.0}).has_value());
        const Problems found = level.Check();
        return found.size() == 1 ? std::get<Phrase>(found[0].message).word : "";
    };
    CHECK(said({2, 1.05, 12}) == "");
    CHECK(said({2, 1.5, 12}) == "level.in_air");
    CHECK(said({-0.1, 1, 12}) == "level.off_map");
    CHECK(said({2, 1, 16.1}) == "level.off_map");
    CHECK(said({16.1, 1, 12}) == "level.off_map");
}

TEST_CASE("a box is turned as the game turns it, about its pivot, and only what it touches is in its way") {
    // A long thin box beside a corner, slanting past it: along the axes of the map the two overlap.
    const Solid corner({{{0, 0, 0}, {1, 1, 1}}}, std::nullopt);
    CHECK(corner.Fits({{1.3F, 0.5F, 1.3F}, {1, 0.5F, 0.1F}, static_cast<float>(kQuarter / 2)}));
    CHECK_FALSE(corner.Fits({{1.3F, 0.5F, 1.3F}, {1, 0.5F, 0.1F}, static_cast<float>(-kQuarter / 2)}));
    CHECK_FALSE(Solid({}, 0.0F).Fits({{0, 0.4F, 0}, {0.5F, 0.5F, 0.5F}, 0}));

    const auto root = MakeTown("level-box");
    const Session session = Open(root);
    // A door hangs on its edge: turned a quarter, its width goes to -Z.
    const auto data = Need(NewValues(KindOf(session.level, "doors"), {{2, 1, 3}, kQuarter}, session.level.Game().lists));
    const auto document = GYO::Engine::Json::Parse(data);
    REQUIRE(document.has_value());
    const auto box = BoxOf(KindOf(session.level, "doors"), *document->Root().AsObject());
    REQUIRE(box.has_value());
    CHECK(box->center.x == doctest::Approx(2));
    CHECK(box->center.y == doctest::Approx(1 + 2.1 / 2));
    CHECK(box->center.z == doctest::Approx(3 - 0.5));
    const auto unturned = GYO::Engine::Json::Parse(Need(editor::detail::WithMember(data, "yaw", std::nullopt)));
    REQUIRE(unturned.has_value());
    CHECK_FALSE(BoxOf(KindOf(session.level, "doors"), *unturned->Root().AsObject()).has_value());
}

TEST_CASE("the ground under the mouse is the first thing seen, from above; a map without one has its floor") {
    const auto root = MakeTown("level-ground");
    const Session session = Open(root);
    const Solid& walls = session.level.Walls();
    const auto ground = walls.GroundAt({{2, 3, 3}, {1, -1, 0}});
    REQUIRE(ground.has_value());
    CHECK(ground->x == doctest::Approx(4));
    CHECK(ground->y == doctest::Approx(1));
    CHECK_FALSE(walls.GroundAt({{2, 3, 3}, {5, -1, 0}}).has_value()); // the wall is before it
    CHECK_FALSE(walls.GroundAt({{2, 3, 3}, {0, 1, 0}}).has_value());
    CHECK_FALSE(walls.GroundAt({{2, -3, 3}, {0, 1, 0}}).has_value()); // from below
    const auto floor = Solid({}, 0.5F).GroundAt({{0, 2, 0}, {0, -1, 0}});
    REQUIRE(floor.has_value());
    CHECK(floor->y == doctest::Approx(0.5));
    WriteFile(ContentFolder(root) / "maps/town.json", R"({"id": "town", "map": "sample.map.town", "scene": "scenes/town.json", "floor": 1.5})");
    const auto own = Open(root).level.Walls().GroundAt({{2, 3, 3}, {0, -1, 0}});
    REQUIRE(own.has_value());
    CHECK(own->y == doctest::Approx(1.5));
    CHECK_FALSE(Solid({}, std::nullopt).GroundAt({{0, 2, 0}, {0, -1, 0}}).has_value());
}

TEST_CASE("along the ground things keep to the grid; those that stand against walls turn their back to one near enough") {
    const auto root = MakeTown("level-settle");
    const Session session = Open(root);
    const Level& level = session.level;
    const auto settle = [&](const std::string_view name, const Three& point, const double step) {
        const Kind& kind = KindOf(level, name);
        const auto data = GYO::Engine::Json::Parse(Need(NewValues(kind, {}, level.Game().lists)));
        REQUIRE(data.has_value());
        return level.Walls().Settle(kind, *data->Root().AsObject(), point, step);
    };
    const Placement open = settle("chests", {2.2, 1, 3.3}, 0.5);
    CHECK(open.at == Three{2, 1, 3.5});
    CHECK_FALSE(open.yaw.has_value());
    CHECK(settle("chests", {2.2, 1, 3.3}, 0).at == Three{2.2, 1, 3.3});
    const Placement before = settle("chests", {5.5, 1, 3.3}, 0.5);
    CHECK(before.at[0] == doctest::Approx(5.7));
    CHECK(before.at[2] == 3.5);
    CHECK(before.yaw == doctest::Approx(-kQuarter));
    const Placement behind = settle("chests", {7.4, 1, 3.3}, 0.5);
    CHECK(behind.at[0] == doctest::Approx(7.3));
    CHECK(behind.yaw == doctest::Approx(kQuarter));
    CHECK_FALSE(settle("chests", {5.3, 1, 3.3}, 0.5).yaw.has_value()); // more than 0.3 m from its back
    CHECK_FALSE(settle("chests", {5.5, 4, 3.3}, 0.5).yaw.has_value()); // above the wall
    CHECK_FALSE(settle("extracts", {5.5, 1, 3.3}, 0.5).yaw.has_value());
    // One whose position is in the middle of its box stands on the ground with its foot.
    Kind middle = KindOf(level, "extracts");
    middle.box.pivot[1] = 0.5;
    const auto of = GYO::Engine::Json::Parse(Need(NewValues(middle, {}, level.Game().lists)));
    REQUIRE(of.has_value());
    const float half = BoxOf(middle, *of->Root().AsObject())->half.y;
    CHECK(level.Walls().Settle(middle, *of->Root().AsObject(), {3, 1, 3}, 0.5).at[1] == doctest::Approx(1 + half));
    // The walls along the other axis.
    const Kind& chests = KindOf(level, "chests");
    const auto data = GYO::Engine::Json::Parse(Need(NewValues(chests, {}, level.Game().lists)));
    REQUIRE(data.has_value());
    const Solid along({{{0, 0, 6}, {10, 4, 7}}}, std::nullopt);
    const Placement south = along.Settle(chests, *data->Root().AsObject(), {3, 1, 5.5}, 0.5);
    CHECK(south.at[0] == 3);
    CHECK(south.at[2] == doctest::Approx(5.7));
    CHECK(south.yaw == doctest::Approx(std::numbers::pi));
    const Placement north = along.Settle(chests, *data->Root().AsObject(), {3, 1, 7.5}, 0.5);
    CHECK(north.at[2] == doctest::Approx(7.3));
    CHECK(north.yaw == doctest::Approx(0));
    CHECK_FALSE(along.Settle(chests, *data->Root().AsObject(), {12, 1, 5.5}, 0.5).yaw.has_value()); // past its end
    CHECK(level.Walls().Fits({{5.7F, 1.3F, 3.5F}, {0.5F, 0.3F, 0.3F}, static_cast<float>(*before.yaw)}));
}

TEST_CASE("beside a thing against a wall the nearer wall is its corner") {
    // Its back to the wall along X, one across at x = 0 and one at x = 10.
    const Solid room({{{0, 0, 6}, {10, 4, 7}}, {{-1, 0, 0}, {0, 4, 6}}, {{10, 0, 0}, {11, 4, 6}}}, std::nullopt);
    const auto beside = [&](const float x) { return room.ToCorner({{x, 0.5F, 5.7F}, {0.5F, 0.5F, 0.3F}, static_cast<float>(std::numbers::pi)}); };
    CHECK(beside(3) == doctest::Approx(2.5));
    CHECK(beside(8) == doctest::Approx(1.5));
    CHECK(beside(0.5F) == doctest::Approx(0));
    CHECK_FALSE(Solid({{{0, 0, 6}, {10, 4, 7}}}, std::nullopt).ToCorner({{3, 0.5F, 5.7F}, {0.5F, 0.5F, 0.3F}, 0}).has_value());
}

TEST_CASE("a value is set, put into a group and taken out; a kind the description does not have can only be removed") {
    const auto root = MakeTown("level-set");
    WriteFile(ContentFolder(root) / kPath, R"({"version": 1, "objects": [
        {"id": 201, "set": "pickups", "data": {"at": [2, 1, 3], "yaw": 0, "content": {"item": "x"}}}, {"id": 990, "set": "portals", "data": {}}]})");
    Session session = Open(root);
    Level& level = session.level;
    REQUIRE(level.Set(201, "respawn.seconds", "5").has_value());
    CHECK(Data(level, 201).find(R"("respawn":{"seconds":5})") != std::string::npos);
    REQUIRE(level.Set(201, "respawn", "null").has_value());
    CHECK(Data(level, 201).find("respawn") == std::string::npos);
    REQUIRE(level.Set(201, "respawn.seconds", "null").has_value()); // nothing there to take out
    CHECK(Data(level, 201).find("respawn") == std::string::npos);
    CHECK_FALSE(level.Set(201, "yaw", "").has_value()); // a script's empty variable takes nothing out
    CHECK_FALSE(level.Set(201, "content", "{}").has_value());
    // What a new one cannot be made of, a copy has.
    CHECK(Data(level, Need(level.Copy(201, {{4, 1, 3}, {}}))).find(R"("content":{"item":"x"})") != std::string::npos);
    REQUIRE(level.Undo());
    REQUIRE(level.Set(201, "yaw", " null").has_value());
    REQUIRE(level.Check().size() == 1);
    CHECK(level.Check()[0].member == "yaw");
    CHECK(level.Check()[0].path == kPath);
    CHECK_FALSE(level.Set(201, "respawn.later", "5").has_value());
    CHECK_FALSE(level.Set(201, "yaw", "{").has_value());
    CHECK_FALSE(editor::detail::WithMember("[]", "yaw", "0").has_value());
    CHECK_FALSE(level.Set(990, "at", "5").has_value());
    CHECK_FALSE(level.Move(990, {}).has_value());
    CHECK_FALSE(level.Copy(990, {}).has_value());
    CHECK(level.Remove(990).has_value());
}

TEST_CASE("a value in one of the cases of a thing is set, and none that the case does not have") {
    const auto root = MakeTown("level-set-case");
    std::string description = ReadFile(kContract / "description.json");
    const std::string raw = R"({"name": "content", "type": "raw", "label": {"ja": "中身", "en": "Contents"}})";
    REQUIRE(description.find(raw) != std::string::npos);
    description.replace(description.find(raw), raw.size(), R"({"name": "content", "type": "one_of", "label": {"ja": "中身", "en": "Contents"}, "fields": [], "cases": [
          {"by": "table", "label": {"ja": "表", "en": "A table"}, "fields": [{"name": "table", "type": "reference", "label": {"ja": "表", "en": "Table"}, "list": "loot_tables"}]},
          {"by": "rounds", "label": {"ja": "弾", "en": "Rounds"}, "fields": [{"name": "rounds", "type": "integer", "label": {"ja": "弾", "en": "Rounds"}, "min": 0}]}]})");
    WriteFile(root / "games/object_fps_pvp/editor/description.json", description);
    WriteFile(ContentFolder(root) / kPath, R"({"version": 1, "objects": [{"id": 201, "set": "pickups", "data": {"at": [2, 1, 3], "yaw": 0, "content": {"table": "rare"}}}]})");
    Session session = Open(root);
    REQUIRE(session.level.Set(201, "content.table", "\"crate\"").has_value());
    CHECK(Data(session.level, 201).find(R"("content":{"table":"crate"})") != std::string::npos);
    CHECK_FALSE(session.level.Set(201, "content.slots", "5").has_value());
    REQUIRE(session.level.Set(201, "content", R"({"rounds": 5})").has_value());
    CHECK(session.level.Set(201, "content.rounds", "6").has_value());
}

TEST_CASE("a new thing has what its record says it needs, once the records are known") {
    const auto root = MakeTown("level-new-by-record");
    std::string description = ReadFile(kContract / "description.json");
    const std::string raw = R"({"name": "content", "type": "raw", "label": {"ja": "中身", "en": "Contents"}})";
    REQUIRE(description.find(raw) != std::string::npos);
    const std::string kinds = ReadFile(kContract / "data/description.json");
    const std::string end = "\n        ]}";
    const std::size_t from = kinds.find(R"({"name": "content", "type": "one_of")");
    description.replace(description.find(raw), raw.size(), kinds.substr(from, kinds.find(end, from) + end.size() - from));
    description.erase(description.rfind('}'));
    description += ", " + kinds.substr(kinds.find("\"records\""));
    WriteFile(root / "games/object_fps_pvp/editor/description.json", description);
    Session session = Open(root);
    Level& level = session.level;
    Project project = level.Game();
    project.lists["items"] = {"nails"};
    level.Use(std::make_shared<const Project>(project));
    const auto made = [&] {
        const auto id = Need(level.Add("pickups", {{2, 1, 12}, 0.0}));
        return std::pair(Data(level, id), level.Check().size());
    };
    const auto [bare, unsaid] = made();
    CHECK(bare.find("count") == std::string::npos);
    CHECK(unsaid == 0);
    const auto record = std::make_shared<const GYO::Engine::Json::Document>(Need(GYO::Engine::Json::Parse(R"({"stack": 50})")));
    project.recordAt = [record](const std::string&, bool, std::string_view) { return std::optional(*record->Root().AsObject()); };
    level.Use(std::make_shared<const Project>(std::move(project)));
    CHECK(level.Check().size() == 1); // the one from before
    const auto [whole, said] = made();
    CHECK(whole.find(R"({"item":"nails","count":1})") != std::string::npos);
    CHECK(said == 1);
}

TEST_CASE("the command line does one thing to a map, saves it through the game's check and says how it went") {
    const auto root = MakeTown("level-commands");
    WriteFile(root / "build/target/_build/core/content/object_fps_pvp/bake.json",
              std::string(R"({"version": 1, "programs": {"inspect": ")") + GYO_EDITOR_INSPECT_PROBE + "\"}}");
    const std::string user = Utf8(root / "user");
    const std::string game = ProjectFolder(root);
    const Workspace workspace(user, "object_fps_pvp", Need(OpenProject(game)).folder, Utf8(ContentFolder(root)));
    WriteFile(workspace.Folder() + "/given_answer.json",
              R"({"schema": "gyo.check_answer", "version": 1, "checked": ["scenes/town.json"], "problems": []})");
    std::string said;
    const auto run = [&](const std::string& operation, std::vector<std::string> more, const std::string& map = "town") {
        std::vector<std::string> words{operation, game, map};
        words.insert(words.end(), more.begin(), more.end());
        std::ostringstream out;
        const int status = RunCommand(words, user, &data::PlanSave, out, out);
        said = out.str();
        return status;
    };
    CHECK(run("level.list", {}) == 0);
    CHECK(said.find("801 chests 2.0 1.0 3.0\n990 portals (not in the game's description)\n") == 0);
    CHECK(run("level.add", {"chests", "2", "1", "12", "--yaw", "-1.5707963"}) == 0);
    CHECK(said == "added 805\nSaved\n");
    CHECK(FileText(root).find("\"id\": 805") != std::string::npos);
    CHECK(run("level.get", {"805"}) == 0);
    CHECK(said.find(R"({"id":805,"set":"chests")") == 0);

    CHECK(run("level.set", {"805", "slots", "99"}) == 5);
    CHECK(said.find("error scenes/town.json 805 slots: Must be 24 or less\n") != std::string::npos);
    CHECK(FileText(root).find("\"slots\": 99") == std::string::npos);
    CHECK(run("project.check", {}) == 5);
    CHECK(said.find("this is the draft") == 0);
    CHECK(run("level.set", {"805", "slots", "6"}) == 0); // from the draft
    CHECK(run("project.check", {}) == 0);

    WriteFile(workspace.Folder() + "/given_answer.json", ReadFile(kContract / "check_answer_problems.json"));
    CHECK(run("project.check", {}) == 5); // the game got to another file only
    CHECK(said.find("the game did not get to scenes/town.json\n") != std::string::npos);
    WriteFile(workspace.Folder() + "/given_answer.json", R"({"schema": "gyo.check_answer", "version": 1, "checked": ["scenes/town.json"],
        "problems": [{"path": "scenes/town.json", "object": 805, "detail": "too few"}]})");
    CHECK(run("project.check", {}) == 5);
    CHECK(run("level.set", {"805", "slots", "7"}) == 5);
    CHECK(said.find("the draft is " + workspace.PathOf(KeptKind::Draft, kPath)) != std::string::npos);
    fs::remove(workspace.Folder() + "/given_answer.json");
    CHECK(run("level.set", {"805", "slots", "8"}) == 5);
    CHECK(said.find("Saved as a draft. The game's check did not finish\nthe draft is ") != std::string::npos);
    // Another file of the same save that could not be written is not passed over.
    std::ostringstream out;
    CHECK(RunCommand(std::vector<std::string>{"level.set", game, "town", "805", "slots", "8"}, user, [](const auto&, const auto&, const auto& requests, const auto&) {
        const SaveRequest& town = requests.front();
        return SavePlan{.writes = {{kPath, town.document.text}, {kPath + "/below.json", "{}"}}, .there = {}, .files = {{kPath, {}}}, .drafts = {}};
    }, out, out) == 4);
    CHECK(out.str().find("scenes/town.json/below.json: ") != std::string::npos);
    CHECK(run("level.remove", {"42"}) == 4);
    CHECK(run("level.remove", {"many"}) == 2);
    CHECK(run("level.remove", {"0"}) == 2);
    CHECK(run("level.fly", {}) == 2);
    CHECK(run("level.list", {}, "bare") == 3); // it has no map file either, and that is not what is said
    CHECK(said.find("names no scene file") != std::string::npos);
    CHECK(run("level.list", {}, "nowhere") == 3);
    CHECK(CommandsHelp().find("gyo_editor level.remove <game folder> <map> ") != std::string::npos);
}

TEST_CASE("one stands on the ground nearest to a point, in no wall and in no thing, up to two metres off") {
    const auto root = MakeTown("level-standing");
    const Session session = Open(root);
    const Level& level = session.level;
    const auto at = [&](const Math::Vec3 point) { return level.StandingBy(point); };
    const auto isAt = [](const std::optional<Math::Vec3>& foot, const Math::Vec3 expected) {
        return foot && Math::Length(*foot - expected) < 1e-3F;
    };
    CHECK(isAt(at({12, 1, 12}), {12, 1, 12}));
    CHECK(isAt(at({12, 3, 12}), {12, 1, 12})); // over the ground: on it
    // The wall is from x = 6 to 7, up to y = 4, and a person 0.35 m to each side.
    CHECK(isAt(at({6, 2, 12}), {5.5F, 1, 12}));
    CHECK(isAt(at({6.5F, 4, 12}), {6.5F, 4, 12})); // on it
    CHECK(isAt(at({5.651F, 1, 12}), {5.401F, 1, 12})); // a millimetre in it: the game has no room there
    // At the edge of the wall's top: rather up there than nearer to the side and three metres down.
    CHECK(isAt(at({7.36F, 4, 12}), {6.86F, 4, 12}));
    // On the chest, which is 0.6 m to each side, 0.3 m the other way.
    const auto beside = at({2, 1.6F, 3});
    REQUIRE(beside.has_value());
    CHECK(beside->y == doctest::Approx(1));
    CHECK((std::abs(beside->x - 2) >= 0.5F + 0.35F || std::abs(beside->z - 3) >= 0.3F + 0.35F));
    CHECK(Math::Length(*beside - Math::Vec3{2, 1, 3}) <= 0.8F);
    // The map ends at 16; a little off it there is still ground to stand on beside, far off it none.
    CHECK(isAt(at({15.8F, 1, 12}), {15.55F, 1, 12}));
    CHECK(isAt(at({0.2F, 1, 12}), {0.45F, 1, 12})); // it begins at 0
    CHECK_FALSE(at({18.5F, 1, 12}).has_value());
    CHECK_FALSE(at({17.3F, 1, 17.3F}).has_value()); // two metres in all, not to each side
    CHECK_FALSE(at({-3, 1, 12}).has_value());
}

TEST_CASE("where one starts is put elsewhere with the rest of its row as it was, and is as large as the game's player is now") {
    const std::string row = R"({"position": [2, 1, 12.00], "yaw": 1.50, "by": "hand"})";
    CHECK(Need(WithPlace(row, {{2, 1, 12}, 1.5})) == row);
    CHECK(Need(WithPlace(row, {{2, 1, 13}, 1.5})).find(R"("yaw":1.50,"by":"hand")") != std::string::npos);
    const std::string turned = Need(WithPlace(row, {{2, 1, 12}, 0.5}));
    CHECK(turned.find("[2,1,12.00]") != std::string::npos);
    CHECK(turned.find(R"("by":"hand")") != std::string::npos);

    const auto root = MakeTown("start-size");
    Session session = Open(root);
    MapEntry map = session.level.Map();
    map.spawns = {{{2, 0, 12}, 0.0}, {{4, 0, 12}, 0.0}};
    session.level.UseMap(std::move(map), true);
    Project taller = session.level.Game();
    taller.player = PlayerSize{.height = 3, .radius = 0.5};
    session.level.Use(std::make_shared<const Project>(std::move(taller)));
    const auto box = session.level.BoxOf(*session.level.Starts().front());
    REQUIRE(box.has_value());
    CHECK(box->half.y == doctest::Approx(1.5));
    CHECK(box->center.y == doctest::Approx(1.5)); // from its feet

    const std::uint64_t start = session.level.Starts().front()->Id();
    CHECK(session.level.Thing(start) == session.level.Starts().front());
    CHECK(session.level.Thing(start + 2) == nullptr);
    CHECK(Need(session.level.CopiesOf(std::array{start, start + 1})).back()->Id() == start + 3);
    REQUIRE(session.level.Thing(801) != nullptr);
    CHECK(session.level.Thing(801) == session.level.Objects().Find(801));
}
